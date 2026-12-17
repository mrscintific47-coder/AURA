#pragma once
// ============================================================
//  dim_checker.hpp  —  Phase 4: Dimensional type checker
//
//  Walks the type-annotated AST (after the SemanticPass) and:
//
//  1. Assigns a DimVec to every expression.
//  2. Validates dimensional algebra rules (§3.2):
//       +/-   : operands must have identical DimVec
//       *     : element-wise add DimVecs
//       /     : element-wise subtract DimVecs
//       ^ n   : multiply DimVec by integer n
//       sqrt  : all exponents must be even; halve them
//       sin/cos: argument must be dimensionless
//       comparisons: operands must have identical DimVecs
//  3. Validates quantity annotations (§3.3):
//       The declared dimension of a quantity-annotated variable
//       must match the expected DimVec for that quantity.
//  4. Populates the SymbolTable's UnitEntry SI vectors (so that
//     Phase 5 / 6 can use them for scale conversions).
//
//  Errors use the diagnostic code AURA-E-DIM-MISMATCH.
// ============================================================

#include "ast.hpp"
#include "dim_vec.hpp"
#include "symbol_table.hpp"
#include "source_manager.hpp"

#include <string>
#include <unordered_map>
#include <vector>

namespace aura {

// ── DimError ─────────────────────────────────────────────────
struct DimError {
    SourceLocation loc;
    std::string    code;    // e.g. "AURA-E-DIM-MISMATCH"
    std::string    message;
};

// ── DimChecker ───────────────────────────────────────────────
class DimChecker {
public:
    DimChecker(const SourceManager& sm, SymbolTable& sym);

    // Run the pass on a fully-parsed, semantically-checked program.
    void check(const ProgramNode& prog);

    bool                           has_errors() const { return !m_errors.empty(); }
    const std::vector<DimError>&   errors()     const { return m_errors; }

private:
    const SourceManager& m_sm;
    SymbolTable&         m_sym;
    std::vector<DimError> m_errors;

    // Per-variable dimension cache (name → DimVec)
    // Set on declaration; checked on use.
    std::unordered_map<std::string, DimVec> m_var_dims;

    void dim_error(SourceLocation loc, const std::string& msg);

    // ── Statement visitors ───────────────────────────
    void check_stmts(const std::vector<Stmt>& stmts);
    void check_stmt(const Stmt& s);
    void check_assign(const AssignNode& node);
    void check_if(const IfNode& node);
    void check_while(const WhileNode& node);
    void check_print(const PrintNode& node);
    void check_block(const std::vector<Stmt>& stmts);

    // ── Expression visitor ───────────────────────────
    // Returns the DimVec of the expression (or DIM_DIMENSIONLESS on error).
    DimVec check_expr(const Expr& e);

    // ── Unit helpers ─────────────────────────────────
    // Look up the DimVec for a named unit (built-in or user-declared).
    // Returns DIM_DIMENSIONLESS and emits an error if unknown.
    DimVec unit_dim(const std::string& unit_name, SourceLocation loc);

    // Build SI DimVec table for all units in the SymbolTable.
    void build_unit_dim_table();

    std::unordered_map<std::string, DimVec> m_unit_dims;
};

} // namespace aura
