// ============================================================
//  cfg_builder.cpp  —  Phase 5: AST → CFG lowering
// ============================================================

#include "cfg_builder.hpp"

#include <cassert>
#include <cmath>

namespace aura {

CfgBuilder::CfgBuilder(const SourceManager& sm) : m_sm(sm) {}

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
    }, s);
}

// ── lower_assign ─────────────────────────────────────────────
void CfgBuilder::lower_assign(const AssignNode& node) {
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
            emit(InstrBinOp{dest, p->op, lhs, rhs});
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
            emit(InstrCall{dest, p->fn, arg});
            return Operand::var(dest);
        }

        else if constexpr (std::is_same_v<T, ConvertExpr>) {
            Operand src = lower_expr(p->expr);
            std::string dest = fresh();
            emit(InstrConvert{dest, src, p->target_unit});
            return Operand::var(dest);
        }

        else if constexpr (std::is_same_v<T, InputExpr>) {
            std::string dest = fresh();
            emit(InstrInput{dest, p->min_val, p->max_val});
            return Operand::var(dest);
        }

        return Operand::iconst(0); // unreachable
    }, e);
}

} // namespace aura
