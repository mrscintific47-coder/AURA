// ============================================================
//  dim_checker.cpp  —  Phase 4: Dimensional type checker
// ============================================================

#include "dim_checker.hpp"

#include <cassert>
#include <sstream>

namespace aura {

// ── Hardcoded SI DimVecs for all built-in units ──────────────
// Keys match the names registered in SymbolTable::register_builtin_units()
static const std::unordered_map<std::string, DimVec> s_builtin_unit_dims = {
    // 7 SI base units
    {"kilogram", DIM_MASS},
    {"metre",    DIM_LENGTH},
    {"second",   DIM_TIME},
    {"ampere",   DIM_CURRENT},
    {"kelvin",   DIM_TEMPERATURE},
    {"mole",     DIM_AMOUNT},
    {"candela",  DIM_LUMINOSITY},
    // Common derived units (§3.1 derived vectors)
    // volt:    V  = kg⋅m²⋅s⁻³⋅A⁻¹  → M^1 L^2 T^-3 I^-1
    {"volt",    { 1, 2,-3,-1, 0, 0, 0}},
    // ohm:     Ω  = kg⋅m²⋅s⁻³⋅A⁻²  → M^1 L^2 T^-3 I^-2
    {"ohm",     DIM_RESISTANCE},
    // newton:  N  = kg⋅m⋅s⁻²        → M^1 L^1 T^-2
    {"newton",  { 1, 1,-2, 0, 0, 0, 0}},
    // joule:   J  = kg⋅m²⋅s⁻²       → M^1 L^2 T^-2
    {"joule",   { 1, 2,-2, 0, 0, 0, 0}},
    // watt:    W  = kg⋅m²⋅s⁻³       → M^1 L^2 T^-3
    {"watt",    { 1, 2,-3, 0, 0, 0, 0}},
    // hertz:   Hz = s⁻¹              → T^-1
    {"hertz",   { 0, 0,-1, 0, 0, 0, 0}},
    // pascal:  Pa = kg⋅m⁻¹⋅s⁻²      → M^1 L^-1 T^-2
    {"pascal",  { 1,-1,-2, 0, 0, 0, 0}},
    // coulomb: C  = A⋅s              → T^1 I^1
    {"coulomb", { 0, 0, 1, 1, 0, 0, 0}},
    // farad:   F  = kg⁻¹⋅m⁻²⋅s⁴⋅A² → M^-1 L^-2 T^4 I^2
    {"farad",   {-1,-2, 4, 2, 0, 0, 0}},
    // henry:   H  = kg⋅m²⋅s⁻²⋅A⁻²  → M^1 L^2 T^-2 I^-2
    {"henry",   { 1, 2,-2,-2, 0, 0, 0}},
    // radian:  rad = dimensionless
    {"radian",  DIM_DIMENSIONLESS},
    // gram:    g  = 0.001 kg          → same dimension as mass
    {"gram",    DIM_MASS},
};

// ── Quantity → expected DimVec mapping ───────────────────────
static DimVec quantity_expected_dim(TokenKind qty) {
    switch (qty) {
    case TokenKind::KwMass:         return DIM_MASS;
    case TokenKind::KwResistance:   return DIM_RESISTANCE;
    case TokenKind::KwKelvinTemp:   return DIM_TEMPERATURE;
    case TokenKind::KwSpeedOfLight: return DIM_SPEED;
    case TokenKind::KwElapsedTime:  return DIM_TIME;
    default:                        return DIM_DIMENSIONLESS;
    }
}

// ── Constructor ─────────────────────────────────────────────
DimChecker::DimChecker(const SourceManager& sm, SymbolTable& sym)
    : m_sm(sm), m_sym(sym) {
    build_unit_dim_table();
}

// ── build_unit_dim_table ─────────────────────────────────────
// Populate m_unit_dims for every unit known to the SymbolTable.
// Built-ins: look up in s_builtin_unit_dims.
// User-declared (unit foo = scale base;): inherit base's DimVec.
void DimChecker::build_unit_dim_table() {
    // First pass: seed all built-ins
    for (auto& [name, dv] : s_builtin_unit_dims) {
        m_unit_dims[name] = dv;
    }

    // Second pass: resolve user-declared units.
    // Units are declared in order, so a user unit's base is
    // always a built-in or a previously declared unit.
    for (auto& [name, entry] : m_sym.units()) {
        if (entry.is_builtin) continue; // already seeded
        if (m_unit_dims.count(name)) continue; // already resolved

        // Walk the base chain
        std::string base = entry.base_unit;
        DimVec dv = DIM_DIMENSIONLESS;
        int depth = 0;
        while (!base.empty() && depth < 32) {
            auto it = m_unit_dims.find(base);
            if (it != m_unit_dims.end()) {
                dv = it->second;
                break;
            }
            // Try to find base in the SymbolTable unit registry
            const UnitEntry* base_entry = m_sym.lookup_unit(base);
            if (!base_entry) break;
            base = base_entry->base_unit;
            ++depth;
        }
        m_unit_dims[name] = dv;
    }
}

// ── dim_error ────────────────────────────────────────────────
void DimChecker::dim_error(SourceLocation loc, const std::string& msg) {
    m_errors.push_back({loc, "AURA-E-DIM-MISMATCH", msg});
}

// ── unit_dim ─────────────────────────────────────────────────
DimVec DimChecker::unit_dim(const std::string& unit_name, SourceLocation loc) {
    auto it = m_unit_dims.find(unit_name);
    if (it != m_unit_dims.end()) return it->second;
    // Unknown unit — semantic pass would have caught this, but be safe
    dim_error(loc, "unknown unit '" + unit_name + "'");
    return DIM_DIMENSIONLESS;
}

// ── check ────────────────────────────────────────────────────
void DimChecker::check(const ProgramNode& prog) {
    check_stmts(prog.stmts);
}

// ── check_stmts ──────────────────────────────────────────────
void DimChecker::check_stmts(const std::vector<Stmt>& stmts) {
    for (const auto& s : stmts) check_stmt(s);
}

// ── check_stmt ───────────────────────────────────────────────
void DimChecker::check_stmt(const Stmt& s) {
    std::visit([this](const auto& p) {
        using T = std::decay_t<decltype(*p)>;
        if constexpr (std::is_same_v<T, UnitDeclNode>)      { /* handled in build_unit_dim_table */ }
        else if constexpr (std::is_same_v<T, AssignNode>)   check_assign(*p);
        else if constexpr (std::is_same_v<T, IfNode>)       check_if(*p);
        else if constexpr (std::is_same_v<T, WhileNode>)    check_while(*p);
        else if constexpr (std::is_same_v<T, PrintNode>)    check_print(*p);
        else if constexpr (std::is_same_v<T, ExprStmtNode>) check_expr(p->expr);
        // Phase 7
        else if constexpr (std::is_same_v<T, FnDeclNode>) {
            // Visit function body so dimensional errors inside functions are caught
            check_block(p->body.stmts);
        }
        else if constexpr (std::is_same_v<T, ReturnNode>) {
            if (p->value.has_value()) check_expr(*p->value);
        }
        else if constexpr (std::is_same_v<T, ArrayDeclNode>)   { /* no dimension on allocation */ }
        else if constexpr (std::is_same_v<T, ArrayAssignNode>) {
            check_expr(p->index);
            check_expr(p->value); // elements are dimensionless
        }
        // Structs: fields are dimensionless scalars; just recurse on values
        else if constexpr (std::is_same_v<T, StructDeclNode>)  { /* type declaration only */ }
        else if constexpr (std::is_same_v<T, StructAssignNode>) {
            check_expr(p->value);
        }
    }, s);
}

// ── check_assign ─────────────────────────────────────────────
void DimChecker::check_assign(const AssignNode& node) {
    DimVec rhs_dim = check_expr(node.rhs);

    // Apply unit annotation: the annotation gives the dimension of the value
    if (node.unit_annotation.has_value()) {
        DimVec ann_dim = unit_dim(*node.unit_annotation, node.loc);
        // The rhs_dim must be dimensionless (bare number) OR
        // already the same dimension (expression already has units).
        // Rule: a unit annotation on a bare number assigns its dimension;
        //       if the rhs already has a dimension it must match.
        if (rhs_dim == DIM_DIMENSIONLESS) {
            rhs_dim = ann_dim; // assign the annotation's dimension
        } else if (rhs_dim != ann_dim) {
            dim_error(node.loc,
                "unit annotation '" + *node.unit_annotation +
                "' (" + dim_to_string(ann_dim) + ") is incompatible with "
                "expression dimension (" + dim_to_string(rhs_dim) + ")");
        }
    }

    if (node.is_decl) {
        // ── First declaration ──────────────────────────────
        // If a quantity annotation exists, check the dimension matches
        if (node.quantity.has_value()) {
            DimVec expected = quantity_expected_dim(*node.quantity);
            if (rhs_dim != DIM_DIMENSIONLESS && rhs_dim != expected) {
                dim_error(node.loc,
                    "quantity '" + std::string(token_kind_name(*node.quantity)) +
                    "' expects dimension " + dim_to_string(expected) +
                    " but got " + dim_to_string(rhs_dim));
            }
            // Quantity annotation wins if rhs was dimensionless
            if (rhs_dim == DIM_DIMENSIONLESS) rhs_dim = expected;
        }
        m_var_dims[node.lhs] = rhs_dim;
    } else {
        // ── Re-assignment ─────────────────────────────────
        // Dimension must not change (§5.1)
        auto it = m_var_dims.find(node.lhs);
        if (it != m_var_dims.end()) {
            if (it->second != rhs_dim && rhs_dim != DIM_DIMENSIONLESS) {
                dim_error(node.loc,
                    "re-assignment changes dimension of '" + node.lhs +
                    "' from " + dim_to_string(it->second) +
                    " to " + dim_to_string(rhs_dim));
            }
        }
    }
}

// ── check_if / check_while / check_print ─────────────────────
void DimChecker::check_if(const IfNode& node) {
    check_expr(node.cond);
    check_block(node.then_block.stmts);
    if (node.else_block.has_value()) check_block(node.else_block->stmts);
}

void DimChecker::check_while(const WhileNode& node) {
    check_expr(node.cond);
    check_block(node.body.stmts);
}

void DimChecker::check_print(const PrintNode& node) {
    check_expr(node.expr);
}

void DimChecker::check_block(const std::vector<Stmt>& stmts) {
    check_stmts(stmts);
}

// ── check_expr ───────────────────────────────────────────────
DimVec DimChecker::check_expr(const Expr& e) {
    return std::visit([this](const auto& p) -> DimVec {
        using T = std::decay_t<decltype(*p)>;

        // ── Literals ──────────────────────────────────────
        if constexpr (std::is_same_v<T, IntLitExpr>  ||
                      std::is_same_v<T, FloatLitExpr> ||
                      std::is_same_v<T, BoolLitExpr>) {
            return DIM_DIMENSIONLESS; // bare numbers/booleans have no dimension
        }
        else if constexpr (std::is_same_v<T, PiExpr>) {
            return DIM_DIMENSIONLESS; // pi is dimensionless
        }

        // ── Identifier ────────────────────────────────────
        else if constexpr (std::is_same_v<T, IdentExpr>) {
            auto it = m_var_dims.find(p->name);
            if (it != m_var_dims.end()) return it->second;
            return DIM_DIMENSIONLESS; // undefined — semantic pass already reported
        }

        // ── BinaryExpr ────────────────────────────────────
        else if constexpr (std::is_same_v<T, BinaryExpr>) {
            DimVec ld = check_expr(p->lhs);
            DimVec rd = check_expr(p->rhs);

            switch (p->op) {
            case BinOp::Add:
            case BinOp::Sub:
                if (ld != rd) {
                    dim_error(p->loc,
                        "cannot " + std::string(p->op == BinOp::Add ? "add" : "subtract") +
                        " '" + dim_to_string(ld) + "' and '" + dim_to_string(rd) + "'");
                }
                return ld;

            case BinOp::Mul:
                return dim_add(ld, rd);

            case BinOp::Div:
                return dim_sub(ld, rd);

            case BinOp::Pow: {
                // Exponent must be a dimensionless integer literal
                if (rd != DIM_DIMENSIONLESS) {
                    dim_error(p->loc,
                        "exponent must be dimensionless, got " + dim_to_string(rd));
                }
                // Extract integer exponent value
                if (const auto* ilit = std::get_if<std::unique_ptr<IntLitExpr>>(&p->rhs)) {
                    int n = static_cast<int>((*ilit)->value);
                    return dim_scale(ld, n);
                }
                // Non-literal exponent: can't determine dimension statically
                return DIM_DIMENSIONLESS;
            }

            // Comparisons: operands must share dimension
            case BinOp::Eq: case BinOp::NEq:
            case BinOp::Lt: case BinOp::LtEq:
            case BinOp::Gt: case BinOp::GtEq:
                if (ld != rd) {
                    dim_error(p->loc,
                        "comparison between incompatible dimensions '"
                        + dim_to_string(ld) + "' and '" + dim_to_string(rd) + "'");
                }
                return DIM_DIMENSIONLESS; // boolean result is dimensionless

            // Logical: both operands must be dimensionless
            case BinOp::And: case BinOp::Or:
                return DIM_DIMENSIONLESS;
            }
            return DIM_DIMENSIONLESS;
        }

        // ── UnaryExpr ─────────────────────────────────────
        else if constexpr (std::is_same_v<T, UnaryExpr>) {
            return check_expr(p->operand); // unary - preserves dimension
        }

        // ── CallExpr (sqrt / sin / cos) ───────────────────
        else if constexpr (std::is_same_v<T, CallExpr>) {
            DimVec arg_dim = check_expr(p->arg);

            if (p->fn == BuiltinFn::Sin || p->fn == BuiltinFn::Cos) {
                // Argument must be dimensionless (§3.2)
                if (arg_dim != DIM_DIMENSIONLESS) {
                    dim_error(p->loc,
                        std::string(builtin_fn_name(p->fn)) +
                        "() argument must be dimensionless, got " +
                        dim_to_string(arg_dim));
                }
                return DIM_DIMENSIONLESS;
            }

            if (p->fn == BuiltinFn::Sqrt) {
                // All exponents must be even (§3.2)
                if (!dim_all_even(arg_dim)) {
                    dim_error(p->loc,
                        "sqrt() argument has non-even exponents: " +
                        dim_to_string(arg_dim));
                    return DIM_DIMENSIONLESS;
                }
                return dim_sqrt(arg_dim);
            }
            return DIM_DIMENSIONLESS;
        }

        // ── ConvertExpr ───────────────────────────────────
        else if constexpr (std::is_same_v<T, ConvertExpr>) {
            check_expr(p->expr);
            return unit_dim(p->target_unit, p->loc);
        }

        // ── InputExpr ─────────────────────────────────────
        else if constexpr (std::is_same_v<T, InputExpr>) {
            return DIM_DIMENSIONLESS;
        }

        // ── Phase 7 ───────────────────────────────────────
        else if constexpr (std::is_same_v<T, UserCallExpr>) {
            // Visit each argument for dimension checks
            for (const auto& arg : p->args) check_expr(arg);
            return DIM_DIMENSIONLESS; // all user functions return dimensionless
        }
        else if constexpr (std::is_same_v<T, ArrayIndexExpr>) {
            check_expr(p->index);
            return DIM_DIMENSIONLESS; // array elements are dimensionless
        }
        // Structs: fields are plain floats (dimensionless); check init exprs
        else if constexpr (std::is_same_v<T, StructInstanceExpr>) {
            for (const auto& fi : p->inits) check_expr(fi.value);
            return DIM_DIMENSIONLESS;
        }
        else if constexpr (std::is_same_v<T, FieldAccessExpr>) {
            return DIM_DIMENSIONLESS; // flat fields are dimensionless scalars
        }

        return DIM_DIMENSIONLESS;
    }, e);
}

} // namespace aura
