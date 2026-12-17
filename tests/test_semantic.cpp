// ============================================================
//  tests/test_semantic.cpp  —  Phase 3 Catch2 tests
//
//  Coverage:
//    1.  SymbolTable: declare, lookup, scope push/pop
//    2.  SymbolTable: unit registry (built-ins + user-declared)
//    3.  SemanticPass: first assignment becomes declaration
//    4.  SemanticPass: re-assignment resolves to existing symbol
//    5.  SemanticPass: undefined variable error
//    6.  SemanticPass: quantity-annotated declaration
//    7.  SemanticPass: quantity annotation on re-assignment is an error
//    8.  SemanticPass: unknown unit in declaration is an error
//    9.  SemanticPass: unknown unit in convert() is an error
//   10.  SemanticPass: unit_decl registers unit + validates base
//   11.  SemanticPass: duplicate unit declaration is an error
//   12.  SemanticPass: ValueType inference (int, float, unknown)
//   13.  SemanticPass: block scoping — inner var shadows outer
//   14.  SemanticPass: inner variable not visible after block
//   15.  SemanticPass: input() min > max is an error
//   16.  Acceptance snippets from spec Appendix A
// ============================================================

#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include "source_manager.hpp"
#include "lexer.hpp"
#include "parser.hpp"
#include "semantic.hpp"
#include "symbol_table.hpp"

using namespace aura;

// ── Helpers ─────────────────────────────────────────────────
struct AnalysisResult {
    ProgramNode   prog;
    SemanticPass  pass;
    bool          ok;
};

static AnalysisResult analyse(const std::string& src) {
    SourceManager sm;
    sm.load_string(src);
    Lexer lx(sm);
    Parser p(lx.tokenise(), sm);
    ProgramNode prog = p.parse();
    SemanticPass sp(sm);
    sp.analyse(prog);
    bool ok = !sp.has_errors();
    return AnalysisResult{std::move(prog), std::move(sp), ok};
}

static bool sem_ok(const std::string& src) {
    return analyse(src).ok;
}

static bool sem_err(const std::string& src) {
    return !sem_ok(src);
}

// Returns the first error message, or "" if none
static std::string first_error(const std::string& src) {
    auto res = analyse(src);
    if (res.pass.errors().empty()) return "";
    return res.pass.errors()[0].message;
}

// ── 1. SymbolTable: declare and lookup ───────────────────────
TEST_CASE("SymbolTable: declare and lookup in global scope", "[symtab]") {
    SymbolTable st;
    Symbol sym;
    sym.name = "x";
    sym.type = ValueType::Int;
    REQUIRE(st.declare(sym));
    const Symbol* found = st.lookup("x");
    REQUIRE(found != nullptr);
    REQUIRE(found->name == "x");
    REQUIRE(found->type == ValueType::Int);
}

TEST_CASE("SymbolTable: duplicate declare in same scope returns false", "[symtab]") {
    SymbolTable st;
    Symbol sym;
    sym.name = "x";
    REQUIRE(st.declare(sym));
    REQUIRE_FALSE(st.declare(sym)); // second declare fails
}

TEST_CASE("SymbolTable: lookup returns nullptr for undeclared", "[symtab]") {
    SymbolTable st;
    REQUIRE(st.lookup("y") == nullptr);
}

// ── 2. SymbolTable: scope push/pop ───────────────────────────
TEST_CASE("SymbolTable: inner scope shadows outer", "[symtab][scope]") {
    SymbolTable st;
    Symbol outer; outer.name = "x"; outer.type = ValueType::Int;
    st.declare(outer);

    st.push_scope();
    Symbol inner; inner.name = "x"; inner.type = ValueType::Float;
    st.declare(inner);

    // Inside inner scope: finds float x
    REQUIRE(st.lookup("x")->type == ValueType::Float);

    st.pop_scope();
    // After pop: finds int x from outer scope
    REQUIRE(st.lookup("x")->type == ValueType::Int);
}

TEST_CASE("SymbolTable: variable from inner scope invisible after pop", "[symtab][scope]") {
    SymbolTable st;
    st.push_scope();
    Symbol sym; sym.name = "tmp";
    st.declare(sym);
    REQUIRE(st.lookup("tmp") != nullptr);
    st.pop_scope();
    REQUIRE(st.lookup("tmp") == nullptr);
}

// ── 3. SymbolTable: unit registry ────────────────────────────
TEST_CASE("SymbolTable: built-in SI units pre-registered", "[symtab][units]") {
    SymbolTable st;
    REQUIRE(st.lookup_unit("metre")   != nullptr);
    REQUIRE(st.lookup_unit("second")  != nullptr);
    REQUIRE(st.lookup_unit("kilogram")!= nullptr);
    REQUIRE(st.lookup_unit("ampere")  != nullptr);
    REQUIRE(st.lookup_unit("kelvin")  != nullptr);
    REQUIRE(st.lookup_unit("mole")    != nullptr);
    REQUIRE(st.lookup_unit("candela") != nullptr);
}

TEST_CASE("SymbolTable: user unit registration", "[symtab][units]") {
    SymbolTable st;
    UnitEntry u;
    u.name       = "kilometre";
    u.scale      = 1000.0;
    u.base_unit  = "metre";
    u.is_builtin = false;
    REQUIRE(st.register_unit(u));
    const UnitEntry* found = st.lookup_unit("kilometre");
    REQUIRE(found != nullptr);
    REQUIRE(found->scale == Catch::Approx(1000.0));
}

TEST_CASE("SymbolTable: duplicate unit registration returns false", "[symtab][units]") {
    SymbolTable st;
    UnitEntry u; u.name = "metre"; // already built-in
    REQUIRE_FALSE(st.register_unit(u));
}

// ── 4. SemanticPass: first assignment = declaration ──────────
TEST_CASE("Semantic: first assignment becomes declaration", "[semantic][decl]") {
    auto res = analyse("x = 42;");
    REQUIRE(res.ok);
    // The AssignNode should have is_decl = true
    auto& stmt = res.prog.stmts[0];
    auto& assign = *std::get<std::unique_ptr<AssignNode>>(stmt);
    REQUIRE(assign.is_decl == true);
    // Symbol should be in the table
    REQUIRE(res.pass.symbol_table().lookup("x") != nullptr);
}

TEST_CASE("Semantic: re-assignment does not re-declare", "[semantic][decl]") {
    auto res = analyse("x = 1;\nx = 2;");
    REQUIRE(res.ok);
    auto& stmt2 = res.prog.stmts[1];
    auto& assign2 = *std::get<std::unique_ptr<AssignNode>>(stmt2);
    REQUIRE(assign2.is_decl == false);
}

// ── 5. SemanticPass: undefined variable ──────────────────────
TEST_CASE("Semantic: undefined variable is an error", "[semantic][errors]") {
    REQUIRE(sem_err("x = y;"));
    auto msg = first_error("x = y;");
    REQUIRE(msg.find("undefined") != std::string::npos);
    REQUIRE(msg.find("y") != std::string::npos);
}

TEST_CASE("Semantic: variable used before declaration is an error", "[semantic][errors]") {
    REQUIRE(sem_err("print(z);"));
}

TEST_CASE("Semantic: variable defined then used is ok", "[semantic][decl]") {
    REQUIRE(sem_ok("x = 1;\ny = x + 1;"));
}

// ── 6. SemanticPass: quantity annotations ────────────────────
TEST_CASE("Semantic: quantity annotation on first decl is ok", "[semantic][quantity]") {
    REQUIRE(sem_ok("R: resistance = input(10, 1000) ohm;"));
    auto res = analyse("R: resistance = input(10, 1000) ohm;");
    const Symbol* sym = res.pass.symbol_table().lookup("R");
    REQUIRE(sym != nullptr);
    REQUIRE(sym->quantity.has_value());
    REQUIRE(*sym->quantity == TokenKind::KwResistance);
}

TEST_CASE("Semantic: all quantity annotations accepted", "[semantic][quantity]") {
    REQUIRE(sem_ok("m: mass = input(1, 100) kilogram;"));
    REQUIRE(sem_ok("T: kelvin_temp = input(100, 500) kelvin;"));
    REQUIRE(sem_ok("t: elapsed_time = input(0, 60) second;"));
    REQUIRE(sem_ok("c: speed_of_light = 299792458 metre;"));
}

// ── 7. SemanticPass: quantity annotation on re-assignment ────
TEST_CASE("Semantic: quantity annotation on re-assignment is an error", "[semantic][errors]") {
    REQUIRE(sem_err("R: resistance = input(10, 1000) ohm;\nR: resistance = 50;"));
    auto msg = first_error("R: resistance = input(10, 1000) ohm;\nR: resistance = 50;");
    REQUIRE(msg.find("re-assignment") != std::string::npos);
}

// ── 8. SemanticPass: unknown unit ────────────────────────────
TEST_CASE("Semantic: unknown unit in declaration is an error", "[semantic][errors]") {
    REQUIRE(sem_err("x = 10 furlong;"));
    auto msg = first_error("x = 10 furlong;");
    REQUIRE(msg.find("furlong") != std::string::npos);
}

TEST_CASE("Semantic: known built-in unit is ok", "[semantic][units]") {
    REQUIRE(sem_ok("x = 10 metre;"));
    REQUIRE(sem_ok("t = 5 second;"));
    REQUIRE(sem_ok("m = 2 kilogram;"));
}

TEST_CASE("Semantic: user-declared unit is usable", "[semantic][units]") {
    REQUIRE(sem_ok("unit kilometre = 1000 metre;\nx = 5 kilometre;"));
}

// ── 9. SemanticPass: unknown unit in convert() ───────────────
TEST_CASE("Semantic: unknown unit in convert() is an error", "[semantic][errors]") {
    REQUIRE(sem_err("x = 1 metre;\ny = convert(x, lightyear);"));
}

TEST_CASE("Semantic: known unit in convert() is ok", "[semantic][units]") {
    REQUIRE(sem_ok("unit km = 1000 metre;\nx = 2 km;\ny = convert(x, metre);"));
}

// ── 10. SemanticPass: unit_decl ──────────────────────────────
TEST_CASE("Semantic: unit_decl registers the unit", "[semantic][unit_decl]") {
    auto res = analyse("unit kilometre = 1000 metre;");
    REQUIRE(res.ok);
    const UnitEntry* u = res.pass.symbol_table().lookup_unit("kilometre");
    REQUIRE(u != nullptr);
    REQUIRE(u->scale == Catch::Approx(1000.0));
    REQUIRE(u->base_unit == "metre");
}

TEST_CASE("Semantic: unit_decl with unknown base is an error", "[semantic][errors]") {
    REQUIRE(sem_err("unit km = 1000 furlong;"));
    auto msg = first_error("unit km = 1000 furlong;");
    REQUIRE(msg.find("furlong") != std::string::npos);
}

// ── 11. Duplicate unit declaration ───────────────────────────
TEST_CASE("Semantic: duplicate unit declaration is an error", "[semantic][errors]") {
    REQUIRE(sem_err("unit km = 1000 metre;\nunit km = 500 metre;"));
}

// ── 12. ValueType inference ──────────────────────────────────
TEST_CASE("Semantic: int literal infers Int type", "[semantic][types]") {
    auto res = analyse("x = 42;");
    REQUIRE(res.ok);
    REQUIRE(res.pass.symbol_table().lookup("x")->type == ValueType::Int);
}

TEST_CASE("Semantic: float literal infers Float type", "[semantic][types]") {
    auto res = analyse("x = 3.14;");
    REQUIRE(res.ok);
    REQUIRE(res.pass.symbol_table().lookup("x")->type == ValueType::Float);
}

TEST_CASE("Semantic: pi infers Float type", "[semantic][types]") {
    auto res = analyse("x = pi;");
    REQUIRE(res.ok);
    REQUIRE(res.pass.symbol_table().lookup("x")->type == ValueType::Float);
}

TEST_CASE("Semantic: int + int infers Int", "[semantic][types]") {
    auto res = analyse("x = 1 + 2;");
    REQUIRE(res.ok);
    REQUIRE(res.pass.symbol_table().lookup("x")->type == ValueType::Int);
}

TEST_CASE("Semantic: int + float infers Float", "[semantic][types]") {
    auto res = analyse("x = 1 + 2.0;");
    REQUIRE(res.ok);
    REQUIRE(res.pass.symbol_table().lookup("x")->type == ValueType::Float);
}

TEST_CASE("Semantic: sqrt infers Float", "[semantic][types]") {
    auto res = analyse("a = 4;\nb = sqrt(a);");
    REQUIRE(res.ok);
    REQUIRE(res.pass.symbol_table().lookup("b")->type == ValueType::Float);
}

TEST_CASE("Semantic: input() infers Float", "[semantic][types]") {
    auto res = analyse("x = input(0, 100);");
    REQUIRE(res.ok);
    REQUIRE(res.pass.symbol_table().lookup("x")->type == ValueType::Float);
}

// ── 13. Block scoping ────────────────────────────────────────
TEST_CASE("Semantic: variable declared in if block is visible inside", "[semantic][scope]") {
    // 'inner' used only inside block — ok
    REQUIRE(sem_ok("if (1) { inner = 5; print(inner); }"));
}

TEST_CASE("Semantic: outer variable accessible inside block", "[semantic][scope]") {
    REQUIRE(sem_ok("x = 10;\nif (1) { y = x + 1; }"));
}

TEST_CASE("Semantic: inner block variable not visible outside", "[semantic][scope]") {
    // 'inner' declared in block, used outside → error
    REQUIRE(sem_err("if (1) { inner = 5; }\nprint(inner);"));
}

// ── 14. input() min > max ────────────────────────────────────
TEST_CASE("Semantic: input() min <= max is ok", "[semantic][input]") {
    REQUIRE(sem_ok("x = input(0, 100);"));
    REQUIRE(sem_ok("x = input(5, 5);"));  // equal bounds ok
}

TEST_CASE("Semantic: input() min > max is an error", "[semantic][input]") {
    REQUIRE(sem_err("x = input(100, 0);"));
    auto msg = first_error("x = input(100, 0);");
    REQUIRE(msg.find("min") != std::string::npos);
}

// ── 15. Acceptance snippets from spec Appendix A ─────────────
TEST_CASE("Semantic: Appendix A.1 — velocity calculation", "[semantic][acceptance]") {
    const char* src =
        "distance = 100 metre;\n"
        "elapsed = 10 second;\n"
        "velocity = distance / elapsed;\n"
        "acceleration = velocity / elapsed;\n"
        "print(acceleration);";
    REQUIRE(sem_ok(src));
}

TEST_CASE("Semantic: Appendix A.4 — input and division", "[semantic][acceptance]") {
    REQUIRE(sem_ok(
        "x = input(0, 100);\n"
        "y = x - 50;\n"
        "result = 100 / y;"));
}

TEST_CASE("Semantic: Appendix A.5 — guarded division", "[semantic][acceptance]") {
    REQUIRE(sem_ok(
        "x = input(0, 100);\n"
        "y = x - 50;\n"
        "if (y != 0) {\n"
        "    result = 100 / y;\n"
        "    print(result);\n"
        "}"));
}

TEST_CASE("Semantic: Appendix A.6 — Ohm's law", "[semantic][acceptance]") {
    REQUIRE(sem_ok(
        "V = input(0, 240) volt;\n"
        "R: resistance = input(10, 1000) ohm;\n"
        "I = V / R;\n"
        "print(I);"));
}

TEST_CASE("Semantic: Appendix A.6 — pendulum g calculation", "[semantic][acceptance]") {
    REQUIRE(sem_ok(
        "L = 0.85 metre;\n"
        "T = 1.85 second;\n"
        "g = 4 * pi * pi * L / (T * T);\n"
        "print(g);"));
}

TEST_CASE("Semantic: unit alias chain", "[semantic][acceptance]") {
    REQUIRE(sem_ok(
        "unit kilometre = 1000 metre;\n"
        "unit minute    = 60 second;\n"
        "distance = 12 kilometre;\n"
        "duration = 30 minute;\n"
        "velocity = distance / duration;\n"
        "print(velocity);"));
}

TEST_CASE("Semantic: Appendix A.3 — unit conversion", "[semantic][acceptance]") {
    REQUIRE(sem_ok(
        "unit kilometre = 1000 metre;\n"
        "distance = 2 kilometre;\n"
        "dm = convert(distance, metre);\n"
        "print(dm);"));
}
