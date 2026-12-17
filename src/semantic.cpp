// ============================================================
//  semantic.cpp  —  Phase 3: Semantic analysis pass
// ============================================================

#include "semantic.hpp"

#include <sstream>

namespace aura {

// ── Constructor ─────────────────────────────────────────────
SemanticPass::SemanticPass(const SourceManager& sm)
    : m_sm(sm) {}

// ── error helper ────────────────────────────────────────────
void SemanticPass::error(SourceLocation loc, const std::string& msg) {
    m_errors.push_back({loc, msg});
}

// ── analyse ─────────────────────────────────────────────────
void SemanticPass::analyse(ProgramNode& prog) {
    visit_stmts(prog.stmts);
}

// ============================================================
//  Statement visitors
// ============================================================

void SemanticPass::visit_stmts(std::vector<Stmt>& stmts) {
    for (auto& s : stmts) visit_stmt(s);
}

void SemanticPass::visit_stmt(Stmt& s) {
    std::visit([this](auto& p) {
        using T = std::decay_t<decltype(*p)>;
        if constexpr (std::is_same_v<T, UnitDeclNode>)     visit_unit_decl(*p);
        else if constexpr (std::is_same_v<T, AssignNode>)  visit_assign(*p);
        else if constexpr (std::is_same_v<T, IfNode>)      visit_if(*p);
        else if constexpr (std::is_same_v<T, WhileNode>)   visit_while(*p);
        else if constexpr (std::is_same_v<T, PrintNode>)   visit_print(*p);
        else if constexpr (std::is_same_v<T, ExprStmtNode>) visit_expr_stmt(*p);
        // Phase 7
        else if constexpr (std::is_same_v<T, FnDeclNode>)      visit_fn_decl(*p);
        else if constexpr (std::is_same_v<T, ReturnNode>)       visit_return(*p);
        else if constexpr (std::is_same_v<T, ArrayDeclNode>)    visit_array_decl(*p);
        else if constexpr (std::is_same_v<T, ArrayAssignNode>)  visit_array_assign(*p);
    }, s);
}

// ── visit_unit_decl ─────────────────────────────────────────
void SemanticPass::visit_unit_decl(UnitDeclNode& node) {
    // base_unit must be a known unit
    if (!m_sym.lookup_unit(node.base_unit)) {
        error(node.loc,
              "unit declaration '" + node.name +
              "': unknown base unit '" + node.base_unit + "'");
        return;
    }
    // scale must be positive (grammar guarantees it's a literal;
    // we double-check the value here)
    if (node.scale <= 0.0) {
        error(node.loc,
              "unit declaration '" + node.name +
              "': scale must be positive, got " + std::to_string(node.scale));
        return;
    }

    UnitEntry u;
    u.name       = node.name;
    u.scale      = node.scale;
    u.base_unit  = node.base_unit;
    u.is_builtin = false;
    u.decl_loc   = node.loc;

    if (!m_sym.register_unit(u)) {
        error(node.loc, "unit '" + node.name + "' already declared");
    }
}

// ── visit_assign ─────────────────────────────────────────────
void SemanticPass::visit_assign(AssignNode& node) {
    // Determine the ValueType from the RHS before looking up the symbol,
    // so we can store it in the new symbol entry.
    ValueType rhs_type = visit_expr(node.rhs);

    const Symbol* existing = m_sym.lookup(node.lhs);

    if (!existing) {
        // ── First occurrence → declaration ────────────────
        node.is_decl = true;

        // Validate unit annotation if present
        if (node.unit_annotation.has_value()) {
            const std::string& unit_name = *node.unit_annotation;
            if (!m_sym.lookup_unit(unit_name)) {
                error(node.loc,
                      "unknown unit '" + unit_name +
                      "' in declaration of '" + node.lhs + "'");
            }
        }

        Symbol sym;
        sym.name     = node.lhs;
        sym.type     = rhs_type;
        sym.quantity = node.quantity;
        sym.unit     = node.unit_annotation;
        sym.decl_loc = node.loc;
        m_sym.declare(sym);

    } else {
        // ── Re-assignment ─────────────────────────────────
        node.is_decl = false;

        // Quantity annotation is not allowed on re-assignment (§5.1)
        if (node.quantity.has_value()) {
            error(node.loc,
                  "quantity annotation not allowed on re-assignment of '" +
                  node.lhs + "'");
        }

        // Unit annotation on re-assignment: validate it exists
        if (node.unit_annotation.has_value()) {
            const std::string& unit_name = *node.unit_annotation;
            if (!m_sym.lookup_unit(unit_name)) {
                error(node.loc,
                      "unknown unit '" + unit_name +
                      "' in re-assignment of '" + node.lhs + "'");
            }
        }
    }
}

// ── visit_if ─────────────────────────────────────────────────
void SemanticPass::visit_if(IfNode& node) {
    visit_expr(node.cond);
    visit_block(node.then_block);
    if (node.else_block.has_value()) visit_block(*node.else_block);
}

// ── visit_while ──────────────────────────────────────────────
void SemanticPass::visit_while(WhileNode& node) {
    visit_expr(node.cond);
    visit_block(node.body);
}

// ── visit_print ──────────────────────────────────────────────
void SemanticPass::visit_print(PrintNode& node) {
    visit_expr(node.expr);
}

// ── visit_expr_stmt ──────────────────────────────────────────
void SemanticPass::visit_expr_stmt(ExprStmtNode& node) {
    visit_expr(node.expr);
}

// ── visit_block ──────────────────────────────────────────────
void SemanticPass::visit_block(BlockNode& block) {
    m_sym.push_scope();
    visit_stmts(block.stmts);
    m_sym.pop_scope();
}

// ============================================================
//  Expression visitor — returns inferred ValueType
// ============================================================

ValueType SemanticPass::visit_expr(const Expr& e) {
    return std::visit([this](const auto& p) -> ValueType {
        using T = std::decay_t<decltype(*p)>;

        if constexpr (std::is_same_v<T, IntLitExpr>) {
            return ValueType::Int;
        }
        else if constexpr (std::is_same_v<T, FloatLitExpr>) {
            return ValueType::Float;
        }
        else if constexpr (std::is_same_v<T, PiExpr>) {
            return ValueType::Float; // pi is always float
        }
        else if constexpr (std::is_same_v<T, IdentExpr>) {
            const Symbol* sym = m_sym.lookup(p->name);
            if (!sym) {
                error(p->loc, "undefined variable '" + p->name + "'");
                return ValueType::Unknown;
            }
            return sym->type;
        }
        else if constexpr (std::is_same_v<T, BinaryExpr>) {
            ValueType lt = visit_expr(p->lhs);
            ValueType rt = visit_expr(p->rhs);
            // If either operand is float, result is float
            if (lt == ValueType::Float || rt == ValueType::Float)
                return ValueType::Float;
            if (lt == ValueType::Int && rt == ValueType::Int)
                return ValueType::Int;
            return ValueType::Unknown;
        }
        else if constexpr (std::is_same_v<T, UnaryExpr>) {
            return visit_expr(p->operand);
        }
        else if constexpr (std::is_same_v<T, CallExpr>) {
            visit_expr(p->arg);
            return ValueType::Float; // sqrt/sin/cos always return float
        }
        else if constexpr (std::is_same_v<T, ConvertExpr>) {
            visit_expr(p->expr);
            // Validate target unit
            if (!m_sym.lookup_unit(p->target_unit)) {
                error(p->loc,
                      "unknown unit '" + p->target_unit + "' in convert()");
            }
            return ValueType::Float;
        }
        else if constexpr (std::is_same_v<T, InputExpr>) {
            if (p->min_val > p->max_val) {
                error(p->loc,
                      "input() min (" + std::to_string(p->min_val) +
                      ") must be <= max (" + std::to_string(p->max_val) + ")");
            }
            return ValueType::Float;
        }
        // Phase 7
        else if constexpr (std::is_same_v<T, UserCallExpr>) {
            return visit_user_call(*p);
        }
        else if constexpr (std::is_same_v<T, ArrayIndexExpr>) {
            return visit_array_index(*p);
        }
        return ValueType::Unknown;
    }, e);
}

// ── visit_fn_decl (Phase 7) ──────────────────────────────────
void SemanticPass::visit_fn_decl(FnDeclNode& node) {
    // Name must not shadow an existing variable or function
    if (m_sym.lookup(node.name)) {
        error(node.loc,
              "function name '" + node.name +
              "' shadows an existing variable");
        return;
    }
    if (m_sym.lookup_fn(node.name)) {
        error(node.loc,
              "function '" + node.name + "' already declared");
        return;
    }

    // Register before visiting body (so forward references produce a
    // cleaner error rather than "undefined variable")
    FunctionEntry fe;
    fe.name     = node.name;
    fe.params   = node.params;
    fe.body_ptr = &node.body;
    fe.decl_loc = node.loc;
    m_sym.register_fn(fe);

    // Visit body in a new function scope
    bool saved_in_fn = m_in_function;
    std::string saved_fn = m_current_fn;
    m_in_function = true;
    m_current_fn  = node.name;

    m_sym.push_scope();
    // Bind each parameter as a Float symbol
    for (const auto& pname : node.params) {
        Symbol psym;
        psym.name     = pname;
        psym.type     = ValueType::Float;
        psym.decl_loc = node.loc;
        if (!m_sym.declare(psym)) {
            error(node.loc,
                  "duplicate parameter name '" + pname +
                  "' in function '" + node.name + "'");
        }
    }
    visit_stmts(node.body.stmts);
    m_sym.pop_scope();

    m_in_function = saved_in_fn;
    m_current_fn  = saved_fn;
}

// ── visit_return (Phase 7) ───────────────────────────────────
void SemanticPass::visit_return(ReturnNode& node) {
    if (!m_in_function) {
        error(node.loc,
              "'return' statement outside of a function body");
        return;
    }
    if (node.value.has_value()) {
        visit_expr(*node.value);
    }
}

// ── visit_array_decl (Phase 7) ───────────────────────────────
void SemanticPass::visit_array_decl(ArrayDeclNode& node) {
    if (node.size < 1) {
        error(node.loc,
              "array '" + node.name +
              "': size must be >= 1, got " + std::to_string(node.size));
        return;
    }
    if (m_sym.lookup(node.name)) {
        error(node.loc,
              "array name '" + node.name + "' shadows an existing variable");
        return;
    }
    Symbol sym;
    sym.name       = node.name;
    sym.type       = ValueType::Float;
    sym.decl_loc   = node.loc;
    sym.is_array   = true;
    sym.array_size = node.size;
    m_sym.declare(sym);
}

// ── visit_array_assign (Phase 7) ─────────────────────────────
void SemanticPass::visit_array_assign(ArrayAssignNode& node) {
    const Symbol* sym = m_sym.lookup(node.name);
    if (!sym) {
        error(node.loc,
              "undefined array '" + node.name + "'");
        return;
    }
    if (!sym->is_array) {
        error(node.loc,
              "'" + node.name + "' is not an array");
        return;
    }
    visit_expr(node.index);
    visit_expr(node.value);
}

// ── visit_user_call (Phase 7) ────────────────────────────────
ValueType SemanticPass::visit_user_call(const UserCallExpr& node) {
    const FunctionEntry* fe = m_sym.lookup_fn(node.fn_name);
    if (!fe) {
        error(node.loc,
              "undefined function '" + node.fn_name + "'");
        return ValueType::Unknown;
    }
    // No recursion
    if (node.fn_name == m_current_fn) {
        error(node.loc,
              "recursive call to '" + node.fn_name +
              "' is not allowed in Phase 7");
        return ValueType::Unknown;
    }
    // Arity check
    if (node.args.size() != fe->params.size()) {
        error(node.loc,
              "function '" + node.fn_name + "' expects " +
              std::to_string(fe->params.size()) +
              " argument(s), got " +
              std::to_string(node.args.size()));
        return ValueType::Unknown;
    }
    for (const auto& arg : node.args) {
        visit_expr(arg);
    }
    return ValueType::Float; // all user functions return Float
}

// ── visit_array_index (Phase 7) ──────────────────────────────
ValueType SemanticPass::visit_array_index(const ArrayIndexExpr& node) {
    const Symbol* sym = m_sym.lookup(node.name);
    if (!sym) {
        error(node.loc,
              "undefined array '" + node.name + "'");
        return ValueType::Unknown;
    }
    if (!sym->is_array) {
        error(node.loc,
              "'" + node.name + "' is not an array");
        return ValueType::Unknown;
    }
    visit_expr(node.index);
    return ValueType::Float;
}

} // namespace aura
