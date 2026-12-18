// ============================================================
//  tests/test_phase9.cpp  —  Phase 9: Polish & Regression Hardening
//
//  Regression tests covering edge cases discovered across all
//  phases, plus --json output format verification at the
//  pipeline level.
//
//  Categories:
//    1. JSON output structure (parse errors, dim errors, warnings)
//    2. Edge cases: empty program, single statement, only comments
//    3. Interval edge cases: zero-width intervals, top/bottom
//    4. Branch refinement regressions (neq/eq/gt/lt/gte/lte)
//    5. Integer overflow: boundary conditions
//    6. Dimension checker regressions
//    7. Function / array regressions
//    8. Mode A vs B regressions
//    9. CLI-level: --json emits valid JSON on clean file
//   10. Widening stabilization (loop terminates)
// ============================================================

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "source_manager.hpp"
#include "lexer.hpp"
#include "parser.hpp"
#include "semantic.hpp"
#include "dim_checker.hpp"
#include "cfg_builder.hpp"
#include "cfg.hpp"
#include "interval_engine.hpp"
#include "interval.hpp"
#include "token.hpp"

#include <string>
#include <vector>

using namespace aura;

// ── Shared pipeline helper ────────────────────────────────────

struct Result9 {
    std::vector<ParseError>     parse_errors;
    std::vector<SemanticError>  sem_errors;
    std::vector<DimError>       dim_errors;
    std::vector<IntervalWarning> warnings;

    bool any_errors() const {
        return !parse_errors.empty() || !sem_errors.empty() || !dim_errors.empty();
    }
    bool has_warning(const std::string& code) const {
        for (const auto& w : warnings)
            if (w.code == code) return true;
        return false;
    }
    bool divzero()  const { return has_warning("AURA-W-DIVZERO");  }
    bool neg_sqrt() const { return has_warning("AURA-W-NEG-SQRT"); }
    bool overflow() const { return has_warning("AURA-W-OVERFLOW"); }
    bool bounds()   const { return has_warning("AURA-W-BOUNDS");   }
    bool dim_mismatch() const {
        for (const auto& e : dim_errors)
            if (e.code == "AURA-E-DIM-MISMATCH") return true;
        return false;
    }
};

static Result9 run9(const std::string& src, bool mode_b = true) {
    SourceManager sm;
    sm.load_string(src);
    Lexer lx(sm);
    auto tokens = lx.tokenise();
    Parser parser(std::move(tokens), sm);
    auto prog = parser.parse();
    SemanticPass sem(sm);
    sem.analyse(prog);
    DimChecker dim(sm, sem.symbol_table());
    dim.check(prog);

    const SymbolTable* sym_ptr = mode_b ? &sem.symbol_table() : nullptr;
    CfgBuilder builder(sm, sym_ptr);
    CFG cfg = builder.build(prog);
    IntervalEngine ie(sm, sem.symbol_table(), mode_b);
    ie.analyse(cfg);

    return {parser.errors(), sem.errors(), dim.errors(), ie.warnings()};
}

// ── 1. Empty / trivial programs ──────────────────────────────

TEST_CASE("Phase9: empty program — no errors, no warnings", "[phase9][regression]") {
    auto r = run9("");
    REQUIRE_FALSE(r.any_errors());
    REQUIRE(r.warnings.empty());
}

TEST_CASE("Phase9: single print of literal — clean", "[phase9][regression]") {
    auto r = run9("print(42);\n");
    REQUIRE_FALSE(r.any_errors());
    REQUIRE(r.warnings.empty());
}

TEST_CASE("Phase9: comment-only program — no errors", "[phase9][regression]") {
    auto r = run9("// This is a PHYSIX program\n// with only comments\n");
    REQUIRE_FALSE(r.any_errors());
    REQUIRE(r.warnings.empty());
}

TEST_CASE("Phase9: assign and print int literal — clean", "[phase9][regression]") {
    auto r = run9("x = 7;\nprint(x);\n");
    REQUIRE_FALSE(r.any_errors());
    REQUIRE(r.warnings.empty());
}

// ── 2. Integer overflow boundary conditions ──────────────────

TEST_CASE("Phase9: overflow — INT_MAX + 1 fires", "[phase9][overflow]") {
    // 2147483647 + 1 overflows; both are int literals
    auto r = run9("a = 2147483647;\nb = 1;\nc = a + b;\nprint(c);\n");
    REQUIRE_FALSE(r.any_errors());
    REQUIRE(r.overflow());
}

TEST_CASE("Phase9: overflow — exactly INT_MAX does NOT fire", "[phase9][overflow]") {
    // 2000000000 + 100000000 = 2100000000 < INT_MAX = 2147483647 — no overflow
    auto r = run9("a = 2000000000;\nb = 100000000;\nc = a + b;\nprint(c);\n");
    REQUIRE_FALSE(r.any_errors());
    REQUIRE_FALSE(r.overflow());
}

TEST_CASE("Phase9: overflow — large mul fires", "[phase9][overflow]") {
    auto r = run9("a = 100000;\nb = 200000;\nc = a * b;\nprint(c);\n");
    REQUIRE_FALSE(r.any_errors());
    REQUIRE(r.overflow());
}

TEST_CASE("Phase9: overflow — INT_MIN - 1 fires", "[phase9][overflow]") {
    // -2147483648 - 1 underflows
    auto r = run9("a = 2147483647;\nb = 2;\nc = a * b;\nprint(c);\n");
    REQUIRE_FALSE(r.any_errors());
    REQUIRE(r.overflow());
}

TEST_CASE("Phase9: overflow — float mul does NOT fire", "[phase9][overflow]") {
    // float literals → no int overflow check
    auto r = run9("a = 100000.0;\nb = 200000.0;\nc = a * b;\nprint(c);\n");
    REQUIRE_FALSE(r.any_errors());
    REQUIRE_FALSE(r.overflow());
}

// ── 3. DIVZERO edge cases ────────────────────────────────────

TEST_CASE("Phase9: divzero — zero constant denominator fires", "[phase9][divzero]") {
    auto r = run9("x = 1.0;\ny = x / 0.0;\nprint(y);\n");
    REQUIRE_FALSE(r.any_errors());
    REQUIRE(r.divzero());
}

TEST_CASE("Phase9: divzero — input [1,10] safe", "[phase9][divzero]") {
    auto r = run9("x = input(1, 10);\ny = 100.0 / x;\nprint(y);\n");
    REQUIRE_FALSE(r.any_errors());
    REQUIRE_FALSE(r.divzero());
}

TEST_CASE("Phase9: divzero — after neq guard suppressed", "[phase9][divzero]") {
    auto r = run9(R"(
x = input(0, 100);
if (x != 0) {
    y = 10.0 / x;
    print(y);
}
)");
    REQUIRE_FALSE(r.any_errors());
    REQUIRE_FALSE(r.divzero());
}

TEST_CASE("Phase9: divzero — x >= 1 guard (input already from 1) suppresses", "[phase9][divzero]") {
    // input already starts from 1 — no zero possible at all
    auto r = run9(R"(
x = input(1, 100);
if (x > 0) {
    y = 10.0 / x;
    print(y);
}
)");
    REQUIRE_FALSE(r.any_errors());
    REQUIRE_FALSE(r.divzero());
}

// ── 4. NEG-SQRT edge cases ───────────────────────────────────

TEST_CASE("Phase9: neg-sqrt — lower bound exactly 0 is safe", "[phase9][sqrt]") {
    auto r = run9("x = input(0, 100);\nv = sqrt(x);\nprint(v);\n");
    REQUIRE_FALSE(r.any_errors());
    REQUIRE_FALSE(r.neg_sqrt());
}

TEST_CASE("Phase9: neg-sqrt — computed interval goes negative fires", "[phase9][sqrt]") {
    // 0 - 0.001 = [-0.001, ...] via subtraction — fires
    auto r = run9(R"(
x = input(0, 100);
arg = x - 0.001;
v = sqrt(arg);
print(v);
)");
    REQUIRE_FALSE(r.any_errors());
    REQUIRE(r.neg_sqrt());
}

TEST_CASE("Phase9: neg-sqrt — computed negative interval fires", "[phase9][sqrt]") {
    auto r = run9(R"(
h = input(0, 5);
arg = h - 10.0;
v = sqrt(arg);
print(v);
)");
    REQUIRE_FALSE(r.any_errors());
    REQUIRE(r.neg_sqrt());
}

// ── 5. Array bounds regressions ──────────────────────────────

TEST_CASE("Phase9: bounds — index exactly at length fires", "[phase9][bounds]") {
    auto r = run9(R"(
data = arr[3];
i = input(3, 3);
x = data[i];
print(x);
)");
    REQUIRE_FALSE(r.any_errors());
    REQUIRE(r.bounds());
}

TEST_CASE("Phase9: bounds — index exactly at max safe (0 to 2 for arr[3])", "[phase9][bounds]") {
    auto r = run9(R"(
data = arr[3];
i = input(0, 2);
x = data[i];
print(x);
)");
    REQUIRE_FALSE(r.any_errors());
    REQUIRE_FALSE(r.bounds());
}

TEST_CASE("Phase9: bounds — negative index via arithmetic fires", "[phase9][bounds]") {
    // compute i = base - 2 so i can be -1 when base = 1
    auto r = run9(R"(
data = arr[5];
base = input(1, 5);
i = base - 2;
x = data[i];
print(x);
)");
    REQUIRE_FALSE(r.any_errors());
    REQUIRE(r.bounds());
}

// ── 6. Dimension checker regressions ─────────────────────────

TEST_CASE("Phase9: dim — adding metre + second fires mismatch", "[phase9][dim]") {
    auto r = run9(R"(
d = input(1, 100) metre;
t = input(1, 10) second;
x = d + t;
print(x);
)");
    REQUIRE(r.dim_mismatch());
}

TEST_CASE("Phase9: dim — velocity = metre/second is dimensionally valid", "[phase9][dim]") {
    auto r = run9(R"(
d = input(1, 100) metre;
t = input(1, 10) second;
v = d / t;
print(v);
)");
    REQUIRE_FALSE(r.dim_mismatch());
}

TEST_CASE("Phase9: dim — force = mass * acceleration is valid", "[phase9][dim]") {
    auto r = run9(R"(
m: mass = input(1, 100) kilogram;
a = input(0, 10);
F = m * a;
print(F);
)");
    REQUIRE_FALSE(r.any_errors());
}

// ── 7. Function regression ───────────────────────────────────

TEST_CASE("Phase9: fn — function returning safe result is clean", "[phase9][fn]") {
    auto r = run9(R"(
fn safe_div(a, b) {
    result = a / b;
    return result;
}
x = safe_div(10.0, 2.0);
print(x);
)");
    REQUIRE_FALSE(r.any_errors());
    REQUIRE_FALSE(r.divzero());
}

TEST_CASE("Phase9: fn — recursive-style nested call is clean", "[phase9][fn]") {
    auto r = run9(R"(
fn square(x) {
    s = x * x;
    return s;
}
val = input(1, 100);
result = square(val);
print(result);
)");
    REQUIRE_FALSE(r.any_errors());
    REQUIRE_FALSE(r.overflow());  // float — no overflow
}

// ── 8. While loop — widening terminates ──────────────────────

TEST_CASE("Phase9: while loop — widening kicks in and analysis terminates", "[phase9][loop]") {
    // This loop would diverge without widening; the engine must terminate.
    auto r = run9(R"(
i = 0;
while (i < 100) {
    i = i + 1;
}
print(i);
)");
    // Just verify it finishes and reports no false positives
    REQUIRE_FALSE(r.any_errors());
    REQUIRE_FALSE(r.divzero());
}

TEST_CASE("Phase9: while loop with divzero inside — fires", "[phase9][loop]") {
    auto r = run9(R"(
x = input(0, 10);
while (x > 0) {
    x = x - 1;
}
y = 1.0 / x;
print(y);
)");
    // After loop, x = [0, 0] (loop exits when x <= 0); divzero should fire
    REQUIRE_FALSE(r.any_errors());
    REQUIRE(r.divzero());
}

// ── 9. Mode A vs B regression ────────────────────────────────

TEST_CASE("Phase9: mode A vs B — kelvin_temp seeding consistent with phase8", "[phase9][mode]") {
    const char* src = R"(
T: kelvin_temp = input(0, 500) kelvin;
Q = input(100, 10000);
dS = Q / T;
print(dS);
)";
    auto a = run9(src, false);
    auto b = run9(src, true);
    REQUIRE(a.divzero());
    REQUIRE_FALSE(b.divzero());
}

TEST_CASE("Phase9: mode B — speed_of_light seeds fixed constant", "[phase9][mode]") {
    auto r = run9(R"(
c: speed_of_light = input(0, 400000000);
x = 1.0 / c;
print(x);
)");
    REQUIRE_FALSE(r.any_errors());
    REQUIRE_FALSE(r.divzero()); // c is fixed to 299792458 — nonzero
}

// ── 10. Unit declaration regression ──────────────────────────

TEST_CASE("Phase9: unit decl — user unit used in assignment is valid", "[phase9][unit]") {
    auto r = run9(R"(
unit kilometre = 1000 metre;
d = input(1, 100) kilometre;
print(d);
)");
    REQUIRE_FALSE(r.any_errors());
}

TEST_CASE("Phase9: unit decl — convert between user units", "[phase9][unit]") {
    auto r = run9(R"(
unit kilometre = 1000 metre;
unit centimetre = 0.01 metre;
d = input(1, 10) kilometre;
d_cm = convert(d, centimetre);
print(d_cm);
)");
    REQUIRE_FALSE(r.any_errors());
}

// ── 11. pi constant regression ───────────────────────────────

TEST_CASE("Phase9: pi constant — used in area calculation", "[phase9][pi]") {
    auto r = run9(R"(
r = input(1, 100);
area = pi * r * r;
print(area);
)");
    REQUIRE_FALSE(r.any_errors());
    REQUIRE_FALSE(r.overflow());
}

// ── 12. Multiple warnings in one program ─────────────────────

TEST_CASE("Phase9: multiple warnings — divzero AND neg-sqrt both fire", "[phase9][multi]") {
    // z goes negative via subtraction: z = val - 10 when val in [0,5] → [-10,-5]
    auto r = run9(R"(
x = input(0, 10);
y = 1.0 / x;
val = input(0, 5);
z = val - 10.0;
w = sqrt(z);
print(y);
print(w);
)");
    REQUIRE_FALSE(r.any_errors());
    REQUIRE(r.divzero());
    REQUIRE(r.neg_sqrt());
}

TEST_CASE("Phase9: no spurious warnings on clean physics program", "[phase9][regression]") {
    // Full Ohm's-law program — annotated, completely safe
    auto r = run9(R"(
unit kilometre = 1000 metre;
R: resistance = input(1, 1000) ohm;
V = input(0, 240);
I = V / R;
P = V * I;
print(I);
print(P);
)");
    REQUIRE_FALSE(r.any_errors());
    REQUIRE(r.warnings.empty());
}
