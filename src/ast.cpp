// ============================================================
//  ast.cpp  —  Phase 2: AST helper implementations
// ============================================================

#include "ast.hpp"

namespace aura {

// ── binop_symbol ────────────────────────────────────────────
const char* binop_symbol(BinOp op) noexcept {
    switch (op) {
    case BinOp::Add:  return "+";
    case BinOp::Sub:  return "-";
    case BinOp::Mul:  return "*";
    case BinOp::Div:  return "/";
    case BinOp::Pow:  return "^";
    case BinOp::Eq:   return "==";
    case BinOp::NEq:  return "!=";
    case BinOp::Lt:   return "<";
    case BinOp::LtEq: return "<=";
    case BinOp::Gt:   return ">";
    case BinOp::GtEq: return ">=";
    case BinOp::And:  return "&&";
    case BinOp::Or:   return "||";
    }
    return "?";
}

// ── unaryop_symbol ──────────────────────────────────────────
const char* unaryop_symbol(UnaryOp op) noexcept {
    switch (op) {
    case UnaryOp::Neg: return "-";
    case UnaryOp::Not: return "!";
    }
    return "?";
}

// ── builtin_fn_name ─────────────────────────────────────────
const char* builtin_fn_name(BuiltinFn fn) noexcept {
    switch (fn) {
    case BuiltinFn::Sqrt: return "sqrt";
    case BuiltinFn::Sin:  return "sin";
    case BuiltinFn::Cos:  return "cos";
    }
    return "?";
}

// ── expr_loc ────────────────────────────────────────────────
SourceLocation expr_loc(const Expr& e) {
    return std::visit([](const auto& p) -> SourceLocation {
        return p->loc;
    }, e);
}

} // namespace aura
