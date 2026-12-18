// ============================================================
//  cfg_builder.cpp  —  Phase 5: AST → CFG lowering
// ============================================================

#include "cfg_builder.hpp"

#include <cassert>
#include <cmath>

namespace aura {

CfgBuilder::CfgBuilder(const SourceManager& sm, const SymbolTable* sym)
    : m_sm(sm), m_sym(sym) {}

// ── build ────────────────────────────────────────────────────
CFG CfgBuilder::build(const ProgramNode& prog) {
    CFG cfg;
    m_cfg = &cfg;
    cfg.new_block("entry"); // block 0 is always entry
    lower_stmts(prog.stmts);
    // Ensure current block is terminated
    if (std::holds_alternative<TermExit>(cfg.current().term)) {
        cfg.current().term = TermExit{};
    }
    m_cfg = nullptr;
    return cfg;
}

// ── Helpers ──────────────────────────────────────────────────
void CfgBuilder::emit(Instr instr) {
    m_cfg->current().instrs.push_back(std::move(instr));
}

std::string CfgBuilder::fresh() {
    return m_cfg->fresh_tmp();
}

// ── lower_stmts ──────────────────────────────────────────────
void CfgBuilder::lower_stmts(const std::vector<Stmt>& stmts) {
    for (const auto& s : stmts) lower_stmt(s);
}

// ── lower_stmt ───────────────────────────────────────────────
void CfgBuilder::lower_stmt(const Stmt& s) {
    std::visit([this](const auto& p) {
        using T = std::decay_t<decltype(*p)>;
        if constexpr (std::is_same_v<T, UnitDeclNode>)   { /* no code generated */ }
        else if constexpr (std::is_same_v<T, AssignNode>) lower_assign(*p);
        else if constexpr (std::is_same_v<T, IfNode>)     lower_if(*p);
        else if constexpr (std::is_same_v<T, WhileNode>)  lower_while(*p);
        else if constexpr (std::is_same_v<T, PrintNode>)  lower_print(*p);
        else if constexpr (std::is_same_v<T, ExprStmtNode>) lower_expr(p->expr);
        // Phase 7
        else if constexpr (std::is_same_v<T, FnDeclNode>)      lower_fn_decl(*p);
        else if constexpr (std::is_same_v<T, ReturnNode>)       lower_return(*p);
        else if constexpr (std::is_same_v<T, ArrayDeclNode>)    lower_array_decl(*p);
        else if constexpr (std::is_same_v<T, ArrayAssignNode>)  lower_array_assign(*p);
        // Structs
        else if constexpr (std::is_same_v<T, StructDeclNode>)   { /* no code, type info only */ }
        else if constexpr (std::is_same_v<T, StructAssignNode>) lower_struct_assign(*p);
    }, s);
}

// ── lower_assign ─────────────────────────────────────────────
void CfgBuilder::lower_assign(const AssignNode& node) {
    // Special case: RHS is a struct literal — desugar to flat field assignments.
    if (const auto* si = std::get_if<std::unique_ptr<StructInstanceExpr>>(&node.rhs)) {
        const StructInstanceExpr& sie = **si;
        for (const auto& fi : sie.inits) {
            Operand fval = lower_expr(fi.value);
            std::string flat = node.lhs + "." + fi.field;
            emit(InstrAssign{flat, fval});
        }
        return;
    }

    // Phase 8: if the RHS is input() and the LHS has a quantity annotation,
    // emit InstrInput with the quantity so the interval engine can apply
    // Mode-B seeding directly (no extra temp + assign round-trip).
    if (const auto* ip = std::get_if<std::unique_ptr<InputExpr>>(&node.rhs)) {
        std::optional<TokenKind> qty;
        if (m_sym) {
            const Symbol* sym = m_sym->lookup(node.lhs);
            if (sym && sym->quantity.has_value())
                qty = sym->quantity;
        }
        emit(InstrInput{node.lhs, (*ip)->min_val, (*ip)->max_val, qty, (*ip)->loc});
        return;
    }
    Operand rhs = lower_expr(node.rhs);
    emit(InstrAssign{node.lhs, rhs});
}

// ── lower_if ─────────────────────────────────────────────────
void CfgBuilder::lower_if(const IfNode& node) {
    Operand cond = lower_expr(node.cond);

    std::uint32_t cond_bb  = m_cfg->current().id;
    std::uint32_t then_bb  = m_cfg->new_block("then");
    std::uint32_t merge_bb = 0; // filled in after else

    // then block
    m_cfg->current().id; // already on then_bb after new_block
    lower_block(node.then_block);
    std::uint32_t then_end = m_cfg->current().id;

    std::uint32_t else_bb = 0;
    if (node.else_block.has_value()) {
        else_bb = m_cfg->new_block("else");
        lower_block(*node.else_block);
        merge_bb = m_cfg->new_block("merge");
        // then_end → merge
        m_cfg->blocks[then_end].term = TermJump{merge_bb};
        // else_end → merge
        m_cfg->blocks[m_cfg->current().id].term = TermJump{merge_bb};
    } else {
        merge_bb = m_cfg->new_block("merge");
        // then_end → merge
        m_cfg->blocks[then_end].term = TermJump{merge_bb};
        else_bb = merge_bb; // false branch goes straight to merge
    }

    // cond_bb → then / else (or merge)
    m_cfg->blocks[cond_bb].term = TermCondBranch{cond, then_bb, else_bb};
}

// ── lower_while ──────────────────────────────────────────────
void CfgBuilder::lower_while(const WhileNode& node) {
    std::uint32_t pre_bb   = m_cfg->current().id;
    std::uint32_t header_bb = m_cfg->new_block("loop_header");
    std::uint32_t body_bb   = m_cfg->new_block("loop_body");

    // pre → header
    m_cfg->blocks[pre_bb].term = TermJump{header_bb};

    // evaluate condition in header block
    // (we re-evaluate each iteration — no phi needed)
    Operand cond = lower_expr(node.cond);
    std::uint32_t header_end = m_cfg->current().id;

    // body
    lower_block(node.body);
    std::uint32_t body_end = m_cfg->current().id;

    // exit block
    std::uint32_t exit_bb = m_cfg->new_block("loop_exit");

    // header_end → body / exit
    m_cfg->blocks[header_end].term = TermCondBranch{cond, body_bb, exit_bb};

    // body_end → header (back-edge)
    m_cfg->blocks[body_end].term = TermJump{header_bb};
}

// ── lower_print ──────────────────────────────────────────────
void CfgBuilder::lower_print(const PrintNode& node) {
    Operand src = lower_expr(node.expr);
    emit(InstrPrint{src});
}

// ── lower_block ──────────────────────────────────────────────
void CfgBuilder::lower_block(const BlockNode& block) {
    lower_stmts(block.stmts);
}

// ── lower_expr ───────────────────────────────────────────────
Operand CfgBuilder::lower_expr(const Expr& e) {
    return std::visit([this](const auto& p) -> Operand {
        using T = std::decay_t<decltype(*p)>;

        if constexpr (std::is_same_v<T, IntLitExpr>)
            return Operand::iconst(p->value);

        else if constexpr (std::is_same_v<T, BoolLitExpr>)
            return Operand::iconst(p->value ? 1LL : 0LL);

        else if constexpr (std::is_same_v<T, FloatLitExpr>)
            return Operand::fconst(p->value);

        else if constexpr (std::is_same_v<T, PiExpr>)
            return Operand::fconst(3.14159265358979323846);

        else if constexpr (std::is_same_v<T, IdentExpr>)
            return Operand::var(p->name);

        else if constexpr (std::is_same_v<T, BinaryExpr>) {
            Operand lhs = lower_expr(p->lhs);
            Operand rhs = lower_expr(p->rhs);
            std::string dest = fresh();
            // Mark as int if both operands resolve to int-typed values.
            bool is_int = false;
            auto operand_is_int = [&](const Operand& op) -> bool {
                if (op.kind == Operand::Kind::IntConst) return true;
                if (op.kind == Operand::Kind::Var && m_sym) {
                    const Symbol* s = m_sym->lookup(op.name);
                    if (s && s->type == ValueType::Int) return true;
                }
                return false;
            };
            if (operand_is_int(lhs) && operand_is_int(rhs)) is_int = true;
            emit(InstrBinOp{dest, p->op, lhs, rhs, is_int, p->loc});
            return Operand::var(dest);
        }

        else if constexpr (std::is_same_v<T, UnaryExpr>) {
            Operand src = lower_expr(p->operand);
            std::string dest = fresh();
            emit(InstrUnaryOp{dest, p->op, src});
            return Operand::var(dest);
        }

        else if constexpr (std::is_same_v<T, CallExpr>) {
            Operand arg = lower_expr(p->arg);
            std::string dest = fresh();
            emit(InstrCall{dest, p->fn, arg, p->loc});
            return Operand::var(dest);
        }

        else if constexpr (std::is_same_v<T, ConvertExpr>) {
            Operand src = lower_expr(p->expr);
            std::string dest = fresh();
            emit(InstrConvert{dest, src, p->target_unit});
            return Operand::var(dest);
        }

        else if constexpr (std::is_same_v<T, InputExpr>) {
            // When reached here, the InputExpr is NOT the direct RHS of an
            // AssignNode (lower_assign handles that case with quantity lookup).
            // Emit a plain InstrInput with no quantity annotation.
            std::string dest = fresh();
            emit(InstrInput{dest, p->min_val, p->max_val, std::nullopt, p->loc});
            return Operand::var(dest);
        }

        // Phase 7
        else if constexpr (std::is_same_v<T, UserCallExpr>) {
            return lower_user_call(*p);
        }
        else if constexpr (std::is_same_v<T, ArrayIndexExpr>) {
            return lower_array_index(*p);
        }
        // Structs
        else if constexpr (std::is_same_v<T, StructInstanceExpr>) {
            // Desugar: assign each flat field and return 0.0 as placeholder
            for (const auto& fi : p->inits) {
                Operand fval = lower_expr(fi.value);
                // The semantic pass has already registered flat symbols;
                // here we emit assignments into the CFG.
                // The instance variable name comes from the AssignNode which
                // wraps this expression — we can't know it here, so the semantic
                // pass handles field registration, and the AssignNode lowering
                // path (lower_assign) will not reach here because visit_assign
                // returns early for StructInstanceExpr.
                // Emit a no-op assignment to a fresh temp to consume the value.
                std::string dest = fresh();
                emit(InstrAssign{dest, fval});
            }
            return Operand::fconst(0.0);
        }
        else if constexpr (std::is_same_v<T, FieldAccessExpr>) {
            // Desugar: read flat variable instance.field
            std::string flat = p->instance + "." + p->field;
            return Operand::var(flat);
        }

        return Operand::iconst(0); // unreachable
    }, e);
}

// ── lower_fn_decl (Phase 7) ──────────────────────────────────
// Register the function body and param names for inline expansion.
// No CFG instructions are emitted at the declaration site.
void CfgBuilder::lower_fn_decl(const FnDeclNode& node) {
    m_fn_bodies[node.name] = &node.body;
    m_fn_params[node.name] = node.params;
}

// ── lower_return (Phase 7) ───────────────────────────────────
// Emit: return_dest = src; jump continuation_bb
void CfgBuilder::lower_return(const ReturnNode& node) {
    if (m_return_dest.empty()) return; // top-level (no-op; semantic pass blocks this)

    auto [ret_var, cont_bb] = m_return_dest.back();

    if (node.value.has_value()) {
        Operand src = lower_expr(*node.value);
        emit(InstrAssign{ret_var, src});
    } else {
        emit(InstrAssign{ret_var, Operand::fconst(0.0)}); // void → 0
    }
    m_cfg->current().term = TermJump{cont_bb};

    // Start an unreachable block so the builder stays valid
    m_cfg->new_block("after_return");
}

// ── lower_array_decl (Phase 7) ───────────────────────────────
void CfgBuilder::lower_array_decl(const ArrayDeclNode& node) {
    emit(InstrArrayDecl{node.name, node.size});
}

// ── lower_array_assign (Phase 7) ─────────────────────────────
void CfgBuilder::lower_array_assign(const ArrayAssignNode& node) {
    Operand idx = lower_expr(node.index);
    Operand val = lower_expr(node.value);
    emit(InstrArrayWrite{node.name, idx, val, node.loc});
}

// ── lower_struct_assign (structs) ────────────────────────────
// p.x = expr ; → emit: p.x = lower_expr(value)
void CfgBuilder::lower_struct_assign(const StructAssignNode& node) {
    Operand val = lower_expr(node.value);
    std::string flat = node.instance + "." + node.field;
    emit(InstrAssign{flat, val});
}

// ── lower_user_call (Phase 7) ────────────────────────────────
// Inline the callee body at the call site using a placeholder-patch strategy:
//   1. Evaluate each argument operand.
//   2. Emit param = arg assignments.
//   3. Emit ret_var = 0.0 (default void/unset return).
//   4. Push {ret_var, placeholder_id=0xFFFFFFFF} onto m_return_dest.
//   5. lower_stmts(body) — lower_return will emit TermJump{placeholder}.
//   6. new_block("fn_cont") — allocate the real continuation block.
//   7. Patch all TermJump{placeholder} → real_cont.
//   8. If the fall-through block has no term, add TermJump{real_cont}.
//   9. Return Operand::var(ret_var).
Operand CfgBuilder::lower_user_call(const UserCallExpr& node) {
    auto it = m_fn_bodies.find(node.fn_name);
    if (it == m_fn_bodies.end()) {
        return Operand::fconst(0.0); // semantic pass already reported
    }

    const BlockNode* body = it->second;

    // 1. Evaluate argument operands (before creating new scope, so they
    //    resolve in the caller's context).
    std::vector<Operand> arg_ops;
    arg_ops.reserve(node.args.size());
    for (const auto& arg : node.args) {
        arg_ops.push_back(lower_expr(arg));
    }

    // 2. Emit param = arg assignments using the param names from m_fn_params
    auto pit = m_fn_params.find(node.fn_name);
    if (pit != m_fn_params.end()) {
        const auto& params = pit->second;
        for (std::size_t i = 0; i < params.size() && i < arg_ops.size(); ++i) {
            emit(InstrAssign{params[i], arg_ops[i]});
        }
    }

    // 2. Allocate return variable and default to 0.0
    std::string ret_var = fresh();
    emit(InstrAssign{ret_var, Operand::fconst(0.0)});

    // 3. Push placeholder return destination
    static constexpr std::uint32_t PLACEHOLDER = 0xFFFFFFFFu;
    m_return_dest.push_back({ret_var, PLACEHOLDER});

    // 4. Inline the body
    lower_stmts(body->stmts);

    // 5. Allocate the real continuation block
    std::uint32_t real_cont = m_cfg->new_block("fn_cont_" + node.fn_name);

    // 6. Patch all TermJump{PLACEHOLDER} → real_cont
    for (auto& bb : m_cfg->blocks) {
        if (auto* jmp = std::get_if<TermJump>(&bb.term)) {
            if (jmp->target == PLACEHOLDER) jmp->target = real_cont;
        }
    }

    // 7. If the fall-through (current) block still has TermExit, jump to cont
    if (std::holds_alternative<TermExit>(m_cfg->current().term) &&
        m_cfg->current().id != real_cont) {
        m_cfg->current().term = TermJump{real_cont};
    }

    m_return_dest.pop_back();
    return Operand::var(ret_var);
}

// ── lower_array_index (Phase 7) ──────────────────────────────
Operand CfgBuilder::lower_array_index(const ArrayIndexExpr& node) {
    Operand idx  = lower_expr(node.index);
    std::string dest = fresh();
    emit(InstrArrayRead{dest, node.name, idx, node.loc});
    return Operand::var(dest);
}

} // namespace aura
