// ============================================================
//  symbol_table.cpp  —  Phase 3
// ============================================================

#include "symbol_table.hpp"

namespace aura {

// ── value_type_name ─────────────────────────────────────────
const char* value_type_name(ValueType t) noexcept {
    switch (t) {
    case ValueType::Int:     return "int";
    case ValueType::Float:   return "float";
    case ValueType::Bool:    return "bool";
    case ValueType::Unknown: return "unknown";
    }
    return "?";
}

// ── Constructor ─────────────────────────────────────────────
SymbolTable::SymbolTable() {
    // Start with a global scope
    m_scopes.push_back({});
    register_builtin_units();
}

// ── Scope management ────────────────────────────────────────
void SymbolTable::push_scope() {
    m_scopes.push_back({});
}

void SymbolTable::pop_scope() {
    if (m_scopes.size() > 1) m_scopes.pop_back();
}

// ── declare ─────────────────────────────────────────────────
bool SymbolTable::declare(const Symbol& sym) {
    auto& top = m_scopes.back();
    if (top.count(sym.name)) return false; // already in this scope
    top.emplace(sym.name, sym);
    return true;
}

// ── lookup ──────────────────────────────────────────────────
const Symbol* SymbolTable::lookup(const std::string& name) const {
    // Search from innermost scope outward
    for (auto it = m_scopes.rbegin(); it != m_scopes.rend(); ++it) {
        auto found = it->find(name);
        if (found != it->end()) return &found->second;
    }
    return nullptr;
}

Symbol* SymbolTable::lookup(const std::string& name) {
    for (auto it = m_scopes.rbegin(); it != m_scopes.rend(); ++it) {
        auto found = it->find(name);
        if (found != it->end()) return &found->second;
    }
    return nullptr;
}

// ── update_type ─────────────────────────────────────────────
void SymbolTable::update_type(const std::string& name, ValueType t) {
    Symbol* s = lookup(name);
    if (s) s->type = t;
}

// ── register_unit ───────────────────────────────────────────
bool SymbolTable::register_unit(const UnitEntry& u) {
    if (m_units.count(u.name)) return false;
    m_units.emplace(u.name, u);
    return true;
}

// ── lookup_unit ─────────────────────────────────────────────
const UnitEntry* SymbolTable::lookup_unit(const std::string& name) const {
    auto it = m_units.find(name);
    return (it != m_units.end()) ? &it->second : nullptr;
}

// ── register_fn (Phase 7) ────────────────────────────────────
bool SymbolTable::register_fn(const FunctionEntry& fn) {
    if (m_functions.count(fn.name)) return false;
    m_functions.emplace(fn.name, fn);
    return true;
}

// ── lookup_fn (Phase 7) ──────────────────────────────────────
const FunctionEntry* SymbolTable::lookup_fn(const std::string& name) const {
    auto it = m_functions.find(name);
    return (it != m_functions.end()) ? &it->second : nullptr;
}

// ── register_struct ──────────────────────────────────────────
bool SymbolTable::register_struct(const StructEntry& se) {
    if (m_structs.count(se.name)) return false;
    m_structs.emplace(se.name, se);
    return true;
}

// ── lookup_struct ────────────────────────────────────────────
const StructEntry* SymbolTable::lookup_struct(const std::string& name) const {
    auto it = m_structs.find(name);
    return (it != m_structs.end()) ? &it->second : nullptr;
}

// ── register_builtin_units ──────────────────────────────────
// Pre-registers all 7 SI base units and common derived units
// that appear in the spec examples (volt, ohm, etc.) without
// requiring a user unit declaration.
void SymbolTable::register_builtin_units() {
    // 7 SI base units — scale 1.0, no base_unit
    static const char* si_base[] = {
        "kilogram", "metre", "second", "ampere",
        "kelvin",   "mole",  "candela"
    };
    for (const char* name : si_base) {
        UnitEntry u;
        u.name       = name;
        u.scale      = 1.0;
        u.base_unit  = "";
        u.is_builtin = true;
        m_units.emplace(name, u);
    }

    // Common derived units used in spec examples and physics labs.
    // Phase 4 will attach full SI vectors; here we just mark them
    // as valid names so the semantic pass doesn't reject them.
    // scale = 1.0 relative to themselves (Phase 4 fills vectors).
    static const char* derived[] = {
        "volt",    // V  = kg⋅m²⋅s⁻³⋅A⁻¹
        "ohm",     // Ω  = kg⋅m²⋅s⁻³⋅A⁻²
        "newton",  // N  = kg⋅m⋅s⁻²
        "joule",   // J  = kg⋅m²⋅s⁻²
        "watt",    // W  = kg⋅m²⋅s⁻³
        "hertz",   // Hz = s⁻¹
        "pascal",  // Pa = kg⋅m⁻¹⋅s⁻²
        "coulomb", // C  = A⋅s
        "farad",   // F  = kg⁻¹⋅m⁻²⋅s⁴⋅A²
        "henry",   // H  = kg⋅m²⋅s⁻²⋅A⁻²
        "radian",  // rad = dimensionless
        "gram",    // g  = 0.001 kg
    };
    for (const char* name : derived) {
        UnitEntry u;
        u.name       = name;
        u.scale      = 1.0;
        u.base_unit  = "";
        u.is_builtin = true;
        m_units.emplace(name, u);
    }
}

} // namespace aura
