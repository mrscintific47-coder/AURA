#pragma once
// ============================================================
//  semantic.hpp  —  Phase 3: Semantic analysis pass
//
//  Walks the AST produced by the Parser and:
//
//  1. Promotes the first AssignNode for each identifier to a
//     declaration (sets is_decl = true).
//  2. Rejects duplicate declarations in the same scope.
//  3. Rejects references to undeclared variables.
//  4. Validates quantity annotations (only on first declaration;
//     known quantity keyword required).
//  5. Validates unit annotations against the registered unit
//     table (built-in SI units + user unit declarations).
//  6. Registers user unit_decl nodes in the SymbolTable.
//  7. Infers ValueType (Int / Float) from literal RHS values.
//
//  Dimension checking (SI vectors) is deferred to Phase 4.
// ============================================================

#include "ast.hpp"
#include "symbol_table.hpp"
#include "source_manager.hpp"

#include <string>
#include <unordered_set>
#include <vector>

namespace aura {

// ── SemanticError ────────────────────────────────────────────
struct SemanticError {
    SourceLocation loc;
    std::string    message;
};

// ── SemanticPass ─────────────────────────────────────────────
class SemanticPass {
public:
    explicit SemanticPass(const SourceManager& sm);

    // Run the pass on a fully-parsed program.
    // Mutates the AST (sets AssignNode::is_decl).
    void analyse(ProgramNode& prog);

    bool                              has_errors() const { return !m_errors.empty(); }
    const std::vector<SemanticError>& errors()     const { return m_errors; }

    // The populated symbol table (available after analyse())
    const SymbolTable& symbol_table() const { return m_sym; }
          SymbolTable& symbol_table()       { return m_sym; }

private:
    const SourceManager&       m_sm;
    SymbolTable                m_sym;
    std::vector<SemanticError> m_errors;
    // Phase 7: function context tracking
    bool        m_in_function  = false;
    std::string m_current_fn;           // name of function currently being analysed
    // Call stack for mutual-recursion detection (DFS).  Contains every function
    // name on the current analysis call stack.
    std::unordered_set<std::string> m_call_stack;

    void error(SourceLocation loc, const std::string& msg);

    // ── Statement visitors ───────────────────────────
    void visit_stmts(std::vector<Stmt>& stmts);
    void visit_stmt(Stmt& s);
    void visit_unit_decl(UnitDeclNode& node);
    void visit_assign(AssignNode& node);
    void visit_if(IfNode& node);
    void visit_while(WhileNode& node);
    void visit_print(PrintNode& node);
    void visit_expr_stmt(ExprStmtNode& node);
    void visit_block(BlockNode& block);
    // Phase 7
    void visit_fn_decl(FnDeclNode& node);
    void visit_return(ReturnNode& node);
    void visit_array_decl(ArrayDeclNode& node);
    void visit_array_assign(ArrayAssignNode& node);
    // Structs
    void visit_struct_decl(StructDeclNode& node);
    void visit_struct_assign(StructAssignNode& node);

    // ── Expression visitors ──────────────────────────
    ValueType visit_expr(const Expr& e);
    // Phase 7 expression helpers (called from visit_expr)
    ValueType visit_user_call(const UserCallExpr& node);
    ValueType visit_array_index(const ArrayIndexExpr& node);
    // Struct expression helpers
    ValueType visit_struct_instance(const StructInstanceExpr& node);
    ValueType visit_field_access(const FieldAccessExpr& node);
};

} // namespace aura
