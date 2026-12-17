#pragma once
// ============================================================
//  ast.hpp  —  Phase 2: Abstract Syntax Tree node definitions
//
//  Design decisions:
//  - Every node owns its children via unique_ptr (no GC needed).
//  - Nodes carry a SourceLocation for diagnostics in later passes.
//  - Visitor pattern (std::visit over std::variant) keeps passes
//    decoupled from the node hierarchy without virtual dispatch.
//  - AssignNode covers both first-declaration and re-assignment;
//    the semantic pass (Phase 3) promotes the first occurrence to
//    a declaration by setting is_decl = true.
// ============================================================

#include "source_manager.hpp"
#include "token.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace aura {

// ── Forward-declare all node types ──────────────────────────
struct ProgramNode;
struct UnitDeclNode;
struct AssignNode;
struct IfNode;
struct WhileNode;
struct PrintNode;
struct ExprStmtNode;
struct BlockNode;

struct IntLitExpr;
struct FloatLitExpr;
struct PiExpr;
struct IdentExpr;
struct BinaryExpr;
struct UnaryExpr;
struct CallExpr;
struct ConvertExpr;
struct InputExpr;

// ── Expr variant ────────────────────────────────────────────
// An Expr is heap-allocated and type-erased so that any
// expression position can hold any expression kind.

using Expr = std::variant<
    std::unique_ptr<IntLitExpr>,
    std::unique_ptr<FloatLitExpr>,
    std::unique_ptr<PiExpr>,
    std::unique_ptr<IdentExpr>,
    std::unique_ptr<BinaryExpr>,
    std::unique_ptr<UnaryExpr>,
    std::unique_ptr<CallExpr>,
    std::unique_ptr<ConvertExpr>,
    std::unique_ptr<InputExpr>
>;

// ── Stmt variant ────────────────────────────────────────────
using Stmt = std::variant<
    std::unique_ptr<UnitDeclNode>,
    std::unique_ptr<AssignNode>,
    std::unique_ptr<IfNode>,
    std::unique_ptr<WhileNode>,
    std::unique_ptr<PrintNode>,
    std::unique_ptr<ExprStmtNode>
>;

// ── Helper: source location of an Expr ──────────────────────
SourceLocation expr_loc(const Expr& e);

// ============================================================
//  Expression nodes
// ============================================================

struct IntLitExpr {
    SourceLocation loc;
    std::int64_t   value;
};

struct FloatLitExpr {
    SourceLocation loc;
    double         value;
};

struct PiExpr {
    SourceLocation loc;
};

struct IdentExpr {
    SourceLocation loc;
    std::string    name;
};

// ── BinaryExpr ──────────────────────────────────────────────
// Covers all binary operators: +, -, *, /, ^, **, ==, !=,
// <, <=, >, >=, &&, ||
enum class BinOp {
    Add, Sub, Mul, Div,
    Pow,          // ^ or **
    Eq, NEq,
    Lt, LtEq, Gt, GtEq,
    And, Or,
};

const char* binop_symbol(BinOp op) noexcept;

struct BinaryExpr {
    SourceLocation loc;    // location of the operator token
    BinOp          op;
    Expr           lhs;
    Expr           rhs;
};

// ── UnaryExpr ───────────────────────────────────────────────
enum class UnaryOp { Neg, Not };

const char* unaryop_symbol(UnaryOp op) noexcept;

struct UnaryExpr {
    SourceLocation loc;
    UnaryOp        op;
    Expr           operand;
};

// ── CallExpr  (sqrt / sin / cos) ────────────────────────────
enum class BuiltinFn { Sqrt, Sin, Cos };

const char* builtin_fn_name(BuiltinFn fn) noexcept;

struct CallExpr {
    SourceLocation loc;
    BuiltinFn      fn;
    Expr           arg;
};

// ── ConvertExpr  (convert(expr, unit)) ──────────────────────
struct ConvertExpr {
    SourceLocation loc;
    Expr           expr;
    std::string    target_unit;
};

// ── InputExpr  (input(min, max)) ────────────────────────────
struct InputExpr {
    SourceLocation loc;
    double         min_val;   // always a numeric literal
    double         max_val;
};

// ============================================================
//  Statement nodes
// ============================================================

// ── UnitDeclNode  (unit kilometre = 1000 metre;) ─────────────
struct UnitDeclNode {
    SourceLocation loc;
    std::string    name;        // "kilometre"
    double         scale;       // 1000.0
    std::string    base_unit;   // "metre"
};

// ── AssignNode  (distance = 12 kilometre;  or  R: resistance = ...) ──
// Covers both var_decl and assignment productions (D1 in grammar).
// The semantic pass sets is_decl = true for the first occurrence.
struct AssignNode {
    SourceLocation           loc;
    std::string              lhs;              // variable name
    std::optional<TokenKind> quantity;         // e.g. KwResistance; nullopt if no annotation
    Expr                     rhs;
    std::optional<std::string> unit_annotation; // e.g. "kilometre" after the RHS expr
    bool                     is_decl = false;  // set by semantic pass
};

// ── BlockNode ────────────────────────────────────────────────
struct BlockNode {
    SourceLocation       loc;
    std::vector<Stmt>    stmts;
};

// ── IfNode ───────────────────────────────────────────────────
struct IfNode {
    SourceLocation              loc;
    Expr                        cond;
    BlockNode                   then_block;
    std::optional<BlockNode>    else_block;
};

// ── WhileNode ────────────────────────────────────────────────
struct WhileNode {
    SourceLocation loc;
    Expr           cond;
    BlockNode      body;
};

// ── PrintNode ────────────────────────────────────────────────
struct PrintNode {
    SourceLocation loc;
    Expr           expr;
};

// ── ExprStmtNode ─────────────────────────────────────────────
struct ExprStmtNode {
    SourceLocation loc;
    Expr           expr;
};

// ============================================================
//  Top-level program
// ============================================================

struct ProgramNode {
    std::vector<Stmt> stmts;
};

} // namespace aura
