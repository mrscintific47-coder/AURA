#pragma once
// ============================================================
//  symbol_table.hpp  —  Phase 3: Symbol table
//
//  Tracks every variable declared in a PHYSIX program.
//  Scopes: PHYSIX v1 is single-file with a flat global scope
//  plus nested block scopes for if/while bodies.
//  Variables declared in an inner scope shadow outer ones and
//  are removed when the scope exits.
//
//  Unit registry: also stores declared unit aliases so that
//  the semantic pass can validate unit annotations before the
//  dimension checker fills in SI vectors in Phase 4.
// ============================================================

#include "token.hpp"
#include "source_manager.hpp"

#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace aura {

// ── ValueType ───────────────────────────────────────────────
// The two numeric types in PHYSIX (§5.1).
// A variable is int if its first RHS is an IntLiteral or an
// int-typed expression; otherwise float.
// The semantic pass uses a simple rule: int literal → int,
// anything else (float literal, input(), arithmetic involving
// float) → float.  Phase 4 will refine this further.
enum class ValueType { Int, Float, Unknown };

const char* value_type_name(ValueType t) noexcept;

// ── Symbol ───────────────────────────────────────────────────
struct Symbol {
    std::string              name;
    ValueType                type     = ValueType::Unknown;
    std::optional<TokenKind> quantity; // e.g. KwResistance; nullopt = no annotation
    std::optional<std::string> unit;   // e.g. "metre"; nullopt = dimensionless/unknown
    SourceLocation           decl_loc; // location of the declaration
};

// ── UnitEntry ────────────────────────────────────────────────
// Minimal record for a declared or built-in unit.
// SI vectors and scale factors are computed by Phase 4.
struct UnitEntry {
    std::string    name;
    double         scale;       // scale relative to base_unit
    std::string    base_unit;   // "" for built-in SI base units
    bool           is_builtin;
    SourceLocation decl_loc;
};

// ── SymbolTable ──────────────────────────────────────────────
class SymbolTable {
public:
    SymbolTable();

    // ── Scope management ─────────────────────────────
    void push_scope();
    void pop_scope();
    int  scope_depth() const { return static_cast<int>(m_scopes.size()) - 1; }

    // ── Variable operations ───────────────────────────
    // Declare a new variable in the current scope.
    // Returns false if already declared in this scope.
    bool declare(const Symbol& sym);

    // Look up a variable by name (innermost scope first).
    // Returns nullptr if not found.
    const Symbol* lookup(const std::string& name) const;
          Symbol* lookup(const std::string& name);

    // Update the type of an existing symbol (used when we
    // infer the type from the RHS expression).
    void update_type(const std::string& name, ValueType t);

    // ── Unit registry ────────────────────────────────
    // Register a unit (from a unit_decl or built-in).
    // Returns false if already registered.
    bool register_unit(const UnitEntry& u);

    // Look up a unit by name. Returns nullptr if not found.
    const UnitEntry* lookup_unit(const std::string& name) const;

    // All registered units (for Phase 4 iteration)
    const std::unordered_map<std::string, UnitEntry>& units() const { return m_units; }

private:
    // Each scope is a map from name → Symbol
    std::vector<std::unordered_map<std::string, Symbol>> m_scopes;
    std::unordered_map<std::string, UnitEntry>           m_units;

    void register_builtin_units();
};

} // namespace aura
