// ============================================================
//  ast_printer.cpp  —  Phase 2: S-expression AST printer
// ============================================================

#include "ast_printer.hpp"
#include <sstream>

namespace aura {

// ── print_program ────────────────────────────────────────────
std::string AstPrinter::print_program(const ProgramNode& prog) {
    std::ostringstream os;
    os << "(program";
    for (const auto& s : prog.stmts) {
        os << ' ' << print_stmt(s);
    }
    os << ')';
    return os.str();
}

// ── print_stmt ───────────────────────────────────────────────
std::string AstPrinter::print_stmt(const Stmt& s) {
    return std::visit([this](const auto& p) -> std::string {
        using T = std::decay_t<decltype(*p)>;

        if constexpr (std::is_same_v<T, UnitDeclNode>) {
            return "(unit " + p->name + " " +
                   std::to_string(p->scale) + " " +
                   p->base_unit + ")";
        }
        else if constexpr (std::is_same_v<T, AssignNode>) {
            std::string r = "(assign " + p->lhs;
            if (p->quantity.has_value()) {
                r += " :" + std::string(token_kind_name(*p->quantity));
            }
            r += " " + print_expr(p->rhs);
            if (p->unit_annotation.has_value()) {
                r += " :unit " + *p->unit_annotation;
            }
            r += ")";
            return r;
        }
        else if constexpr (std::is_same_v<T, IfNode>) {
            std::string r = "(if " + print_expr(p->cond) +
                            " " + do_block(p->then_block);
            if (p->else_block.has_value()) {
                r += " " + do_block(*p->else_block);
            }
            r += ")";
            return r;
        }
        else if constexpr (std::is_same_v<T, WhileNode>) {
            return "(while " + print_expr(p->cond) +
                   " " + do_block(p->body) + ")";
        }
        else if constexpr (std::is_same_v<T, PrintNode>) {
            return "(print " + print_expr(p->expr) + ")";
        }
        else if constexpr (std::is_same_v<T, ExprStmtNode>) {
            return "(expr-stmt " + print_expr(p->expr) + ")";
        }
        // ── Phase 7 ─────────────────────────────────────────
        else if constexpr (std::is_same_v<T, FnDeclNode>) {
            std::string r = "(fn " + p->name + " (";
            for (std::size_t i = 0; i < p->params.size(); ++i) {
                if (i) r += " ";
                r += p->params[i];
            }
            r += ") " + do_block(p->body) + ")";
            return r;
        }
        else if constexpr (std::is_same_v<T, ReturnNode>) {
            if (p->value.has_value())
                return "(return " + print_expr(*p->value) + ")";
            return "(return)";
        }
        else if constexpr (std::is_same_v<T, ArrayDeclNode>) {
            return "(array-decl " + p->name + " " +
                   std::to_string(p->size) + ")";
        }
        else if constexpr (std::is_same_v<T, ArrayAssignNode>) {
            return "(array-assign " + p->name +
                   " " + print_expr(p->index) +
                   " " + print_expr(p->value) + ")";
        }
        // Structs
        else if constexpr (std::is_same_v<T, StructDeclNode>) {
            std::string r = "(struct-decl " + p->name + " {";
            for (std::size_t i = 0; i < p->fields.size(); ++i) {
                if (i) r += ", ";
                r += p->fields[i];
            }
            r += "})";
            return r;
        }
        else if constexpr (std::is_same_v<T, StructAssignNode>) {
            return "(struct-assign " + p->instance + "." + p->field +
                   " " + print_expr(p->value) + ")";
        }
        return "?stmt";
    }, s);
}

// ── do_block ─────────────────────────────────────────────────
std::string AstPrinter::do_block(const BlockNode& b) {
    std::string r = "(block";
    for (const auto& s : b.stmts) r += " " + print_stmt(s);
    r += ")";
    return r;
}

// ── print_expr ───────────────────────────────────────────────
std::string AstPrinter::print_expr(const Expr& e) {
    return std::visit([this](const auto& p) -> std::string {
        using T = std::decay_t<decltype(*p)>;

        if constexpr (std::is_same_v<T, IntLitExpr>) {
            return "(int " + std::to_string(p->value) + ")";
        }
        else if constexpr (std::is_same_v<T, BoolLitExpr>) {
            return std::string(p->value ? "(bool true)" : "(bool false)");
        }
        else if constexpr (std::is_same_v<T, FloatLitExpr>) {
            std::ostringstream os;
            os << "(float " << p->value << ")";
            return os.str();
        }
        else if constexpr (std::is_same_v<T, PiExpr>) {
            return "pi";
        }
        else if constexpr (std::is_same_v<T, IdentExpr>) {
            return p->name;
        }
        else if constexpr (std::is_same_v<T, BinaryExpr>) {
            return std::string("(") + binop_symbol(p->op) +
                   " " + print_expr(p->lhs) +
                   " " + print_expr(p->rhs) + ")";
        }
        else if constexpr (std::is_same_v<T, UnaryExpr>) {
            return std::string("(") + unaryop_symbol(p->op) +
                   " " + print_expr(p->operand) + ")";
        }
        else if constexpr (std::is_same_v<T, CallExpr>) {
            return std::string("(") + builtin_fn_name(p->fn) +
                   " " + print_expr(p->arg) + ")";
        }
        else if constexpr (std::is_same_v<T, ConvertExpr>) {
            return "(convert " + print_expr(p->expr) +
                   " " + p->target_unit + ")";
        }
        else if constexpr (std::is_same_v<T, InputExpr>) {
            return "(input " + std::to_string(p->min_val) +
                   " " + std::to_string(p->max_val) + ")";
        }
        // ── Phase 7 ─────────────────────────────────────────
        else if constexpr (std::is_same_v<T, UserCallExpr>) {
            std::string r = "(call " + p->fn_name;
            for (const auto& a : p->args) r += " " + print_expr(a);
            r += ")";
            return r;
        }
        else if constexpr (std::is_same_v<T, ArrayIndexExpr>) {
            return "(array-index " + p->name +
                   " " + print_expr(p->index) + ")";
        }
        // Structs
        else if constexpr (std::is_same_v<T, StructInstanceExpr>) {
            std::string r = "(struct " + p->type_name + " {";
            for (std::size_t i = 0; i < p->inits.size(); ++i) {
                if (i) r += ", ";
                r += p->inits[i].field + ": " + print_expr(p->inits[i].value);
            }
            r += "})";
            return r;
        }
        else if constexpr (std::is_same_v<T, FieldAccessExpr>) {
            return p->instance + "." + p->field;
        }
        return "?expr";
    }, e);
}

} // namespace aura
