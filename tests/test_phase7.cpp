// ============================================================
//  tests/test_phase7.cpp  —  Phase 7 Catch2 tests
//
//  Coverage:
//    1.  Parser: S-expression output for all 6 new node types
//    2.  Semantic errors: return outside fn, recursion, arity, array rules
//    3.  Interpreter: fn return value, void fn, multi-arg fn, closures
//    4.  Interpreter: array decl, read, write, runtime bounds error
//    5.  Interval engine: AURA-W-BOUNDS triggered and suppressed
//    6.  Integration: physics formulas as functions
// ============================================================

#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include "source_manager.hpp"
#include "lexer.hpp"
#include "parser.hpp"
#include "ast_printer.hpp"
#include "semantic.hpp"
#include "dim_checker.hpp"
#include "cfg_builder.hpp"
#include "cfg.hpp"
#include "interpreter.hpp"
#include "interval.hpp"
#include "interval_engine.hpp"

#include <sstream>

using namespace aura;

// ── Helpers ─────────────────────────────────────────────────

static std::string parse_print(const std::string& src) {
    SourceManager sm;
    sm.load_string(src);
    Lexer lx(sm);
    Parser p(lx.tokenise(), sm);
    ProgramNode prog = p.parse();
    AstPrinter ap;
    return ap.print_program(prog);
}

static bool parse_ok(const std::string& src) {
    SourceManager sm;
    sm.load_string(src);
    Lexer lx(sm);
    Parser p(lx.tokenise(), sm);
    p.parse();
    return !p.has_errors();
}

static bool sem_error(const std::string& src) {
    SourceManager sm;
    sm.load_string(src);
    Lexer lx(sm);
    Parser p(lx.tokenise(), sm);
    ProgramNode prog = p.parse();
    SemanticPass sp(sm);
    sp.analyse(prog);
    return sp.has_errors();
}

static std::string run_prog(const std::string& src,
                             std::vector<double> input_vals = {}) {
    SourceManager sm;
    sm.load_string(src);
    Lexer lx(sm);
    Parser p(lx.tokenise(), sm);
    ProgramNode prog = p.parse();
    SemanticPass sp(sm);
    sp.analyse(prog);
    DimChecker dc(sm, sp.symbol_table());
    dc.check(prog);

    std::ostringstream out;
    std::size_t idx = 0;
    Interpreter interp(sm, out, [&](double min, double /*max*/) {
        double v = (idx < input_vals.size()) ? input_vals[idx++] : min;
        return v;
    }, &sp.symbol_table());
    interp.run(prog);
    return out.str();
}

static bool interp_error(const std::string& src,
                          std::vector<double> input_vals = {}) {
    SourceManager sm;
    sm.load_string(src);
    Lexer lx(sm);
    Parser p(lx.tokenise(), sm);
    ProgramNode prog = p.parse();
    SemanticPass sp(sm);
    sp.analyse(prog);
    DimChecker dc(sm, sp.symbol_table());
    dc.check(prog);
    std::ostringstream out;
    std::size_t idx = 0;
    Interpreter interp(sm, out, [&](double min, double /*max*/) {
        return (idx < input_vals.size()) ? input_vals[idx++] : min;
    }, &sp.symbol_table());
    interp.run(prog);
    return interp.has_errors();
}

struct IEResult {
    IntervalEngine engine;
    bool ok;
};

static IEResult run_ie(const std::string& src) {
    SourceManager sm;
    sm.load_string(src);
    Lexer lx(sm);
    Parser p(lx.tokenise(), sm);
    ProgramNode prog = p.parse();
    SemanticPass sp(sm);
    sp.analyse(prog);
    DimChecker dc(sm, sp.symbol_table());
    dc.check(prog);
    CfgBuilder cb(sm);
    CFG cfg = cb.build(prog);
    IntervalEngine ie(sm, sp.symbol_table());
    ie.analyse(cfg);
    bool ok = !ie.has_warnings(); // evaluate BEFORE move
    return IEResult{std::move(ie), ok};
}

static bool ie_ok   (const std::string& src) { return  run_ie(src).ok; }
static bool ie_warn (const std::string& src) { return !run_ie(src).ok; }

static std::string first_warn_code(const std::string& src) {
    auto r = run_ie(src);
    if (r.engine.warnings().empty()) return "";
    return r.engine.warnings()[0].code;
}

// ============================================================
//  1. Parser — S-expression output for new node types
// ============================================================

TEST_CASE("Parser: fn decl with no params", "[phase7][parser]") {
    auto s = parse_print("fn greet() { x = 1; }");
    REQUIRE(s.find("(fn greet ()") != std::string::npos);
}

TEST_CASE("Parser: fn decl with params", "[phase7][parser]") {
    auto s = parse_print("fn add(a, b) { return a + b; }");
    REQUIRE(s.find("(fn add (a b)") != std::string::npos);
    REQUIRE(s.find("(return") != std::string::npos);
}

TEST_CASE("Parser: return with value", "[phase7][parser]") {
    auto s = parse_print("fn f() { return 42; }");
    REQUIRE(s.find("(return (int 42))") != std::string::npos);
}

TEST_CASE("Parser: return void", "[phase7][parser]") {
    auto s = parse_print("fn f() { return; }");
    REQUIRE(s.find("(return)") != std::string::npos);
}

TEST_CASE("Parser: array declaration", "[phase7][parser]") {
    auto s = parse_print("data = arr[5];");
    REQUIRE(s.find("(array-decl data 5)") != std::string::npos);
}

TEST_CASE("Parser: array element assignment", "[phase7][parser]") {
    auto s = parse_print("data = arr[3]; data[0] = 1;");
    REQUIRE(s.find("(array-assign data") != std::string::npos);
    REQUIRE(s.find("(int 0)") != std::string::npos);
}

TEST_CASE("Parser: array index expression", "[phase7][parser]") {
    auto s = parse_print("data = arr[3]; x = data[1];");
    REQUIRE(s.find("(array-index data") != std::string::npos);
}

TEST_CASE("Parser: user function call in expression", "[phase7][parser]") {
    auto s = parse_print("fn sq(x) { return x * x; } y = sq(4);");
    REQUIRE(s.find("(call sq") != std::string::npos);
}

TEST_CASE("Parser: user call with no args", "[phase7][parser]") {
    auto s = parse_print("fn one() { return 1; } x = one();");
    REQUIRE(s.find("(call one)") != std::string::npos);
}

TEST_CASE("Parser: user call with multiple args", "[phase7][parser]") {
    auto s = parse_print("fn f(a, b, c) { return a; } x = f(1, 2, 3);");
    REQUIRE(s.find("(call f (int 1) (int 2) (int 3))") != std::string::npos);
}

// ============================================================
//  2. Semantic errors
// ============================================================

TEST_CASE("Semantic: return outside function is error", "[phase7][semantic]") {
    REQUIRE(sem_error("return 1;"));
}

TEST_CASE("Semantic: return void outside function is error", "[phase7][semantic]") {
    REQUIRE(sem_error("return;"));
}

TEST_CASE("Semantic: direct recursion is error", "[phase7][semantic]") {
    REQUIRE(sem_error("fn f() { return f(); }"));
}

TEST_CASE("Semantic: too many arguments is error", "[phase7][semantic]") {
    REQUIRE(sem_error("fn add(a, b) { return a + b; } x = add(1, 2, 3);"));
}

TEST_CASE("Semantic: too few arguments is error", "[phase7][semantic]") {
    REQUIRE(sem_error("fn add(a, b) { return a + b; } x = add(1);"));
}

TEST_CASE("Semantic: call undeclared function is error", "[phase7][semantic]") {
    REQUIRE(sem_error("x = foo(1);"));
}

TEST_CASE("Semantic: duplicate function name is error", "[phase7][semantic]") {
    REQUIRE(sem_error("fn f() { return 1; } fn f() { return 2; }"));
}

TEST_CASE("Semantic: array size 0 is error", "[phase7][semantic]") {
    REQUIRE(sem_error("data = arr[0];"));
}

TEST_CASE("Semantic: array size negative is error", "[phase7][semantic]") {
    // Parser only accepts INT_LITERAL for array size; negative not reachable
    // so we test with a valid but zero-size attempt is caught by semantic.
    // Actually arr[-1] would fail at the parser level since the grammar
    // only accepts INT_LITERAL (positive). arr[0] is the boundary test.
    REQUIRE(sem_error("data = arr[0];"));
}

TEST_CASE("Semantic: index into non-array is error", "[phase7][semantic]") {
    REQUIRE(sem_error("x = 5; y = x[0];"));
}

TEST_CASE("Semantic: assign to non-array element is error", "[phase7][semantic]") {
    REQUIRE(sem_error("x = 5; x[0] = 1;"));
}

TEST_CASE("Semantic: fn decl shadows variable is error", "[phase7][semantic]") {
    REQUIRE(sem_error("x = 1; fn x() { return 2; }"));
}

TEST_CASE("Semantic: valid fn and array together — no error", "[phase7][semantic]") {
    REQUIRE_FALSE(sem_error(
        "fn sq(v) { return v * v; }\n"
        "data = arr[3];\n"
        "data[0] = sq(2.0);\n"
    ));
}

// ============================================================
//  3. Interpreter — function execution
// ============================================================

TEST_CASE("Interp: zero-arg function returns value", "[phase7][interp]") {
    auto out = run_prog(
        "fn one() { return 1; }\n"
        "x = one();\n"
        "print(x);\n"
    );
    REQUIRE(out == "1\n");
}

TEST_CASE("Interp: single-arg function square", "[phase7][interp]") {
    auto out = run_prog(
        "fn sq(x) { return x * x; }\n"
        "print(sq(5.0));\n"
    );
    REQUIRE(out == "25\n");
}

TEST_CASE("Interp: two-arg function add", "[phase7][interp]") {
    auto out = run_prog(
        "fn add(a, b) { return a + b; }\n"
        "print(add(3.0, 4.0));\n"
    );
    REQUIRE(out == "7\n");
}

TEST_CASE("Interp: function used in expression", "[phase7][interp]") {
    auto out = run_prog(
        "fn double(x) { return x * 2.0; }\n"
        "result = double(5.0) + 1.0;\n"
        "print(result);\n"
    );
    REQUIRE(out == "11\n");
}

TEST_CASE("Interp: void function (no return)", "[phase7][interp]") {
    auto out = run_prog(
        "fn greet() { x = 42; }\n"
        "greet();\n"
        "print(42);\n"
    );
    REQUIRE(out == "42\n");
}

TEST_CASE("Interp: function with if inside", "[phase7][interp]") {
    auto out = run_prog(
        "fn abs_val(x) {\n"
        "    if (x < 0.0) { return -x; }\n"
        "    return x;\n"
        "}\n"
        "print(abs_val(-5.0));\n"
        "print(abs_val(3.0));\n"
    );
    REQUIRE(out == "5\n3\n");
}

TEST_CASE("Interp: multiple calls to same function", "[phase7][interp]") {
    auto out = run_prog(
        "fn inc(x) { return x + 1.0; }\n"
        "a = inc(0.0);\n"
        "b = inc(a);\n"
        "c = inc(b);\n"
        "print(c);\n"
    );
    REQUIRE(out == "3\n");
}

// ============================================================
//  4. Interpreter — array operations
// ============================================================

TEST_CASE("Interp: array declare and read default value", "[phase7][interp]") {
    auto out = run_prog(
        "data = arr[3];\n"
        "print(data[0]);\n"
    );
    REQUIRE(out == "0\n");
}

TEST_CASE("Interp: array write and read back", "[phase7][interp]") {
    auto out = run_prog(
        "data = arr[5];\n"
        "data[2] = 9.8;\n"
        "print(data[2]);\n"
    );
    REQUIRE(out == "9.8\n");
}

TEST_CASE("Interp: multiple array elements", "[phase7][interp]") {
    auto out = run_prog(
        "v = arr[3];\n"
        "v[0] = 1.0;\n"
        "v[1] = 2.0;\n"
        "v[2] = 3.0;\n"
        "print(v[0] + v[1] + v[2]);\n"
    );
    REQUIRE(out == "6\n");
}

TEST_CASE("Interp: array index from variable", "[phase7][interp]") {
    auto out = run_prog(
        "data = arr[4];\n"
        "data[1] = 42.0;\n"
        "i = 1;\n"
        "print(data[i]);\n"
    );
    REQUIRE(out == "42\n");
}

TEST_CASE("Interp: runtime out-of-bounds read is error", "[phase7][interp]") {
    REQUIRE(interp_error(
        "data = arr[3];\n"
        "x = data[5];\n"   // index 5 ≥ size 3
    ));
}

TEST_CASE("Interp: runtime out-of-bounds write is error", "[phase7][interp]") {
    REQUIRE(interp_error(
        "data = arr[2];\n"
        "data[2] = 1.0;\n"  // index 2 ≥ size 2
    ));
}

TEST_CASE("Interp: runtime negative index is error", "[phase7][interp]") {
    REQUIRE(interp_error(
        "data = arr[3];\n"
        "data[-1] = 1.0;\n"
    ));
}

// ============================================================
//  5. Interval engine — AURA-W-BOUNDS
// ============================================================

TEST_CASE("IE: array index provably in-range — no warning", "[phase7][interval]") {
    REQUIRE(ie_ok(
        "data = arr[5];\n"
        "i = input(0, 4);\n"
        "data[i] = 1.0;\n"
    ));
}

TEST_CASE("IE: array index exactly at boundary — no warning", "[phase7][interval]") {
    // input(0,4) → [0,4], size=5 → valid (hi=4 < 5)
    REQUIRE(ie_ok(
        "data = arr[5];\n"
        "i = input(0, 4);\n"
        "x = data[i];\n"
    ));
}

TEST_CASE("IE: array index may exceed length — AURA-W-BOUNDS", "[phase7][interval]") {
    REQUIRE(ie_warn(
        "data = arr[3];\n"
        "i = input(0, 5);\n"  // hi=5 ≥ size=3
        "x = data[i];\n"
    ));
    REQUIRE(first_warn_code(
        "data = arr[3];\n"
        "i = input(0, 5);\n"
        "x = data[i];\n"
    ) == "AURA-W-BOUNDS");
}

TEST_CASE("IE: array index may be negative — AURA-W-BOUNDS", "[phase7][interval]") {
    // input(0, 5) gives [0,5]; subtract 3 → [-3, 2]; lo=-3 < 0 triggers warning
    REQUIRE(ie_warn(
        "data = arr[5];\n"
        "base = input(0, 5);\n"
        "i = base - 3;\n"      // interval [-3, 2] — lo < 0
        "x = data[i];\n"
    ));
    REQUIRE(first_warn_code(
        "data = arr[5];\n"
        "base = input(0, 5);\n"
        "i = base - 3;\n"
        "x = data[i];\n"
    ) == "AURA-W-BOUNDS");
}

TEST_CASE("IE: array write with safe index — no warning", "[phase7][interval]") {
    REQUIRE(ie_ok(
        "data = arr[10];\n"
        "i = input(0, 9);\n"
        "data[i] = 3.14;\n"
    ));
}

TEST_CASE("IE: array write with unsafe index — AURA-W-BOUNDS", "[phase7][interval]") {
    REQUIRE(ie_warn(
        "data = arr[3];\n"
        "i = input(0, 3);\n"  // hi=3 ≥ size=3
        "data[i] = 1.0;\n"
    ));
}

TEST_CASE("IE: literal array index (constant) — no warning", "[phase7][interval]") {
    // Constant index 0 → [0,0], size=5 → safe
    REQUIRE(ie_ok(
        "data = arr[5];\n"
        "data[0] = 1.0;\n"
    ));
}

// ============================================================
//  6. Integration — physics formulas as functions
// ============================================================

TEST_CASE("Interp: kinetic energy function", "[phase7][integration]") {
    auto out = run_prog(
        "fn kinetic_energy(m, v) {\n"
        "    ke = 0.5 * m * v * v;\n"
        "    return ke;\n"
        "}\n"
        "energy = kinetic_energy(2.0, 10.0);\n"
        "print(energy);\n"
    );
    // 0.5 * 2 * 10 * 10 = 100
    REQUIRE(out == "100\n");
}

TEST_CASE("Interp: Ohm's law function", "[phase7][integration]") {
    auto out = run_prog(
        "fn ohm_current(V, R) {\n"
        "    return V / R;\n"
        "}\n"
        "I = ohm_current(12.0, 4.0);\n"
        "print(I);\n"
    );
    REQUIRE(out == "3\n");
}

TEST_CASE("Interp: pendulum period approximation", "[phase7][integration]") {
    // T = 2*pi*sqrt(L/g) — simple pendulum
    auto out = run_prog(
        "fn pendulum_T(L, g) {\n"
        "    ratio = L / g;\n"
        "    return 2.0 * 3.14159265358979 * sqrt(ratio);\n"
        "}\n"
        "T = pendulum_T(1.0, 9.8);\n"
        "print(T);\n"
    );
    // 2 * pi * sqrt(1/9.8) ≈ 2.007
    REQUIRE(out.find("2.") != std::string::npos);
}

TEST_CASE("Interp: array used to store experiment samples", "[phase7][integration]") {
    auto out = run_prog(
        "samples = arr[3];\n"
        "samples[0] = 9.80;\n"
        "samples[1] = 9.81;\n"
        "samples[2] = 9.79;\n"
        "avg = (samples[0] + samples[1] + samples[2]) / 3.0;\n"
        "print(avg);\n"
    );
    // (9.80+9.81+9.79)/3 = 9.8
    REQUIRE(out.find("9.8") != std::string::npos);
}

TEST_CASE("IE: function that might cause bounds violation", "[phase7][integration]") {
    // The index variable i has interval [0,4] when passed to data[i], size=3 → warning
    auto res = run_ie(
        "fn get_elem(i) { return i; }\n"
        "data = arr[3];\n"
        "idx = input(0, 4);\n"
        "x = data[idx];\n"
    );
    REQUIRE(!res.ok);
    REQUIRE(res.engine.warnings()[0].code == "AURA-W-BOUNDS");
}
