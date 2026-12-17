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

// Forward-declare BlockNode so FunctionEntry can hold a pointer to it
// without pulling in the full ast.hpp (which includes symbol_table.hpp).
namespace aura { struct BlockNode; }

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
    ValueType                type        = ValueType::Unknown;
    std::optional<TokenKind> quantity;   // e.g. KwResistance; nullopt = no annotation
    std::optional<std::string> unit;     // e.g. "metre"; nullopt = dimensionless/unknown
    SourceLocation           decl_loc;   // location of the declaration
    // Phase 7: array metadata
    bool                     is_array    = false;
    std::int64_t             array_size  = 0;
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

// ── FunctionEntry ────────────────────────────────────────────
// Phase 7: record for a user-defined function.
struct FunctionEntry {
    std::string              name;
    std::vector<std::string> params;
    const BlockNode*         body_ptr;   // non-owning pointer into the AST
    SourceLocation           decl_loc;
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
    bool declare(const Symbol& sym);
    const Symbol* lookup(const std::string& name) const;
          Symbol* lookup(const std::string& name);
    void update_type(const std::string& name, ValueType t);

    // ── Unit registry ────────────────────────────────
    bool register_unit(const UnitEntry& u);
    const UnitEntry* lookup_unit(const std::string& name) const;
    const std::unordered_map<std::string, UnitEntry>& units() const { return m_units; }

    // ── Function registry (Phase 7) ──────────────────
    // Returns false if a function with the same name is already registered.
    bool register_fn(const FunctionEntry& fn);
    const FunctionEntry* lookup_fn(const std::string& name) const;

private:
    std::vector<std::unordered_map<std::string, Symbol>> m_scopes;
    std::unordered_map<std::string, UnitEntry>           m_units;
    std::unordered_map<std::string, FunctionEntry>       m_functions; // Phase 7

    void register_builtin_units();
};

} // namespace aura
