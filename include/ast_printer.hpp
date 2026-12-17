#pragma once
// ============================================================
//  ast_printer.hpp  —  Phase 2: S-expression AST pretty-printer
//
//  Renders any Expr or Stmt as a parenthesised string for
//  debugging and test assertions.  Example:
//
//    "distance = 12 kilometre;"
//    → (assign distance (int 12) :unit kilometre)
//
//    "if (y != 0) { result = 100 / y; }"
//    → (if (!= y (int 0)) (block (assign result (/ (int 100) y))))
// ============================================================

#include "ast.hpp"
#include <string>

namespace aura {

class AstPrinter {
public:
    std::string print_program(const ProgramNode& prog);
    std::string print_stmt(const Stmt& s);
    std::string print_expr(const Expr& e);

private:
    std::string do_block(const BlockNode& b);
};

} // namespace aura
