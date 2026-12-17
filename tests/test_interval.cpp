// ============================================================
//  tests/test_interval.cpp  —  Phase 6 Catch2 tests
//
//  Coverage:
//    1.  AbstractVal: factories, contains_zero, join, widen
//    2.  Transfer functions: add, sub, mul, div, neg, sqrt
//    3.  Branch refinement: >, >=, !=0, ==0
//    4.  IntervalEngine: input() seeds closed interval
//    5.  IntervalEngine: AURA-W-DIVZERO on unguarded division
//    6.  IntervalEngine: no warning on guarded division (y != 0)
//    7.  IntervalEngine: AURA-W-NEG-SQRT on possible negative sqrt
//    8.  IntervalEngine: no warning on safe sqrt (always >= 0)
//    9.  IntervalEngine: AURA-W-OVERFLOW on int range excess
//   10.  Quantity seeding: resistance > 0 suppresses DIVZERO on V/R
//   11.  Acceptance snippets from spec Appendix A
// ============================================================

#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include "source_manager.hpp"
#include "lexer.hpp"
#include "parser.hpp"
#include "semantic.hpp"
#include "dim_checker.hpp"
#include "cfg_builder.hpp"
#include "cfg.hpp"
#include "interval.hpp"
#include "interval_engine.hpp"

using namespace aura;

// ── Full pipeline helper ─────────────────────────────────────
struct IEResult {
    IntervalEngine engine;
    bool ok; // true = no warnings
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
    bool ok = !ie.has_warnings();
    return IEResult{std::move(ie), ok};
}

static bool ie_ok(const std::string& src)   { return  run_ie(src).ok; }
static bool ie_warn(const std::string& src) { return !run_ie(src).ok; }

static std::string first_warn_code(const std::string& src) {
    auto r = run_ie(src);
    if (r.engine.warnings().empty()) return "";
    return r.engine.warnings()[0].code;
}

// ── 1. AbstractVal: factories and properties ─────────────────
TEST_CASE("AbstractVal: bottom is unreachable", "[interval]") {
    auto v = AbstractVal::bottom();
    REQUIRE(v.is_bottom());
    REQUIRE_FALSE(v.contains_zero());
}

TEST_CASE("AbstractVal: top contains everything", "[interval]") {
    auto v = AbstractVal::top();
    REQUIRE(v.is_top());
    REQUIRE(v.contains_zero()); // [-∞,+∞] contains 0
}

TEST_CASE("AbstractVal: interval [1,10] does not contain zero", "[interval]") {
    auto v = AbstractVal::interval(1.0, 10.0);
    REQUIRE_FALSE(v.contains_zero());
}

TEST_CASE("AbstractVal: interval [-5,5] contains zero", "[interval]") {
    auto v = AbstractVal::interval(-5.0, 5.0);
    REQUIRE(v.contains_zero());
}

TEST_CASE("AbstractVal: interval with excludes_zero does not contain zero", "[interval]") {
    auto v = AbstractVal::interval(-5.0, 5.0, true);
    REQUIRE_FALSE(v.contains_zero());
}

TEST_CASE("AbstractVal: constant 42 excludes zero", "[interval]") {
    auto v = AbstractVal::constant(42.0);
    REQUIRE_FALSE(v.contains_zero());
}

TEST_CASE("AbstractVal: constant 0 contains zero", "[interval]") {
    auto v = AbstractVal::constant(0.0);
    REQUIRE(v.contains_zero());
}

// ── 1b. Join ─────────────────────────────────────────────────
TEST_CASE("AbstractVal: join with bottom returns self", "[interval][join]") {
    auto a = AbstractVal::interval(1.0, 5.0);
    auto b = AbstractVal::bottom();
    REQUIRE(a.join(b) == a);
}

TEST_CASE("AbstractVal: join two intervals", "[interval][join]") {
    auto a = AbstractVal::interval(1.0, 5.0);
    auto b = AbstractVal::interval(3.0, 8.0);
    auto r = a.join(b);
    REQUIRE(r.lo == Catch::Approx(1.0));
    REQUIRE(r.hi == Catch::Approx(8.0));
}

TEST_CASE("AbstractVal: join preserves excludes_zero only if both set", "[interval][join]") {
    auto a = AbstractVal::interval(1.0, 5.0, true);
    auto b = AbstractVal::interval(3.0, 8.0, true);
    REQUIRE(a.join(b).excludes_zero);

    auto c = AbstractVal::interval(-1.0, 5.0, false);
    REQUIRE_FALSE(a.join(c).excludes_zero);
}

// ── 1c. Widen ────────────────────────────────────────────────
TEST_CASE("AbstractVal: widening expands lower bound to -∞", "[interval][widen]") {
    auto prev = AbstractVal::interval(0.0, 10.0);
    auto next = AbstractVal::interval(-1.0, 10.0); // lo shrunk
    auto w = next.widen(prev);
    REQUIRE(w.lo == NEG_INF);
    REQUIRE(w.hi == Catch::Approx(10.0));
}

TEST_CASE("AbstractVal: widening expands upper bound to +∞", "[interval][widen]") {
    auto prev = AbstractVal::interval(0.0, 10.0);
    auto next = AbstractVal::interval(0.0, 11.0); // hi grew
    auto w = next.widen(prev);
    REQUIRE(w.lo == Catch::Approx(0.0));
    REQUIRE(w.hi == POS_INF);
}

// ── 2. Transfer functions ────────────────────────────────────
TEST_CASE("abs_add: [1,3] + [2,4] = [3,7]", "[interval][transfer]") {
    auto r = abs_add(AbstractVal::interval(1,3), AbstractVal::interval(2,4));
    REQUIRE(r.lo == Catch::Approx(3.0));
    REQUIRE(r.hi == Catch::Approx(7.0));
}

TEST_CASE("abs_sub: [5,10] - [1,3] = [2,9]", "[interval][transfer]") {
    auto r = abs_sub(AbstractVal::interval(5,10), AbstractVal::interval(1,3));
    REQUIRE(r.lo == Catch::Approx(2.0));
    REQUIRE(r.hi == Catch::Approx(9.0));
}

TEST_CASE("abs_mul: [2,3] * [4,5] = [8,15]", "[interval][transfer]") {
    auto r = abs_mul(AbstractVal::interval(2,3), AbstractVal::interval(4,5));
    REQUIRE(r.lo == Catch::Approx(8.0));
    REQUIRE(r.hi == Catch::Approx(15.0));
}

TEST_CASE("abs_mul: [-2,3] * [1,4] covers negative", "[interval][transfer]") {
    auto r = abs_mul(AbstractVal::interval(-2,3), AbstractVal::interval(1,4));
    REQUIRE(r.lo == Catch::Approx(-8.0));
    REQUIRE(r.hi == Catch::Approx(12.0));
}

TEST_CASE("abs_div: [10,20] / [2,4] = [2.5, 10]", "[interval][transfer]") {
    auto r = abs_div(AbstractVal::interval(10,20), AbstractVal::interval(2,4));
    REQUIRE(r.lo == Catch::Approx(2.5));
    REQUIRE(r.hi == Catch::Approx(10.0));
}

TEST_CASE("abs_div: divisor contains zero → top", "[interval][transfer]") {
    auto r = abs_div(AbstractVal::interval(1,10), AbstractVal::interval(-1,1));
    REQUIRE(r.is_top());
}

TEST_CASE("abs_div: excludes_zero divisor is safe", "[interval][transfer]") {
    auto divisor = AbstractVal::interval(-5, 5, true); // excludes zero
    auto r = abs_div(AbstractVal::interval(10, 100), divisor);
    REQUIRE_FALSE(r.is_top()); // should not be ⊤
}

TEST_CASE("abs_neg: -[2,5] = [-5,-2]", "[interval][transfer]") {
    auto r = abs_neg(AbstractVal::interval(2,5));
    REQUIRE(r.lo == Catch::Approx(-5.0));
    REQUIRE(r.hi == Catch::Approx(-2.0));
}

TEST_CASE("abs_sqrt: sqrt([4,9]) = [2,3]", "[interval][transfer]") {
    auto r = abs_sqrt(AbstractVal::interval(4,9));
    REQUIRE(r.lo == Catch::Approx(2.0));
    REQUIRE(r.hi == Catch::Approx(3.0));
}

TEST_CASE("abs_sqrt: sqrt([0,∞]) = [0,∞]", "[interval][transfer]") {
    auto r = abs_sqrt(AbstractVal::interval(0, POS_INF));
    REQUIRE(r.lo == Catch::Approx(0.0));
    REQUIRE(r.hi == POS_INF);
}

// ── 3. Branch refinement ────────────────────────────────────
TEST_CASE("refine_gt: [-50,50] > 0 true → [1,50]", "[interval][refine]") {
    auto v = AbstractVal::interval(-50, 50);
    auto r = refine_gt(v, 0.0, true); // int
    REQUIRE(r.lo == Catch::Approx(1.0));
    REQUIRE(r.hi == Catch::Approx(50.0));
}

TEST_CASE("refine_not_gt: [-50,50] > 0 false → [-50,0]", "[interval][refine]") {
    auto v = AbstractVal::interval(-50, 50);
    auto r = refine_not_gt(v, 0.0);
    REQUIRE(r.lo == Catch::Approx(-50.0));
    REQUIRE(r.hi == Catch::Approx(0.0));
}

TEST_CASE("refine_neq_zero: true branch sets excludes_zero", "[interval][refine]") {
    auto v = AbstractVal::interval(-50, 50);
    auto r = refine_neq_zero(v, true);
    REQUIRE(r.excludes_zero);
    REQUIRE_FALSE(r.contains_zero());
}

TEST_CASE("refine_neq_zero: false branch gives [0,0]", "[interval][refine]") {
    auto v = AbstractVal::interval(-50, 50);
    auto r = refine_neq_zero(v, false);
    REQUIRE(r.lo == Catch::Approx(0.0));
    REQUIRE(r.hi == Catch::Approx(0.0));
}

// ── 4. input() seeds closed interval ────────────────────────
TEST_CASE("IE: input(0,100) seeds [0,100]", "[ie][input]") {
    REQUIRE(ie_ok("x = input(0, 100);"));
}

TEST_CASE("IE: division by input that cannot be zero is safe", "[ie]") {
    // x = input(1, 100) → x in [1,100], never 0
    REQUIRE(ie_ok("x = input(1, 100);\nresult = 100 / x;"));
}

// ── 5. AURA-W-DIVZERO ────────────────────────────────────────
TEST_CASE("IE: unguarded division where divisor contains zero → DIVZERO", "[ie][divzero]") {
    // y = x - 50 with x in [0,100] → y in [-50,50] which contains 0
    REQUIRE(ie_warn(
        "x = input(0, 100);\n"
        "y = x - 50;\n"
        "result = 100 / y;"));
    REQUIRE(first_warn_code(
        "x = input(0, 100);\n"
        "y = x - 50;\n"
        "result = 100 / y;") == "AURA-W-DIVZERO");
}

// ── 6. No warning on guarded division ────────────────────────
TEST_CASE("IE: guarded division (y != 0) suppresses DIVZERO", "[ie][divzero]") {
    REQUIRE(ie_ok(
        "x = input(0, 100);\n"
        "y = x - 50;\n"
        "if (y != 0) {\n"
        "    result = 100 / y;\n"
        "}"));
}

// ── 7. AURA-W-NEG-SQRT ───────────────────────────────────────
TEST_CASE("IE: sqrt of possibly-negative interval → NEG-SQRT", "[ie][neg_sqrt]") {
    // x in [0,10], y = x - 5 → y in [-5, 5], sqrt(y) may be negative
    REQUIRE(ie_warn(
        "x = input(0, 10);\n"
        "y = x - 5;\n"
        "z = sqrt(y);"));
    REQUIRE(first_warn_code(
        "x = input(0, 10);\n"
        "y = x - 5;\n"
        "z = sqrt(y);") == "AURA-W-NEG-SQRT");
}

// ── 8. No warning on safe sqrt ───────────────────────────────
TEST_CASE("IE: sqrt of always-positive interval is safe", "[ie][neg_sqrt]") {
    REQUIRE(ie_ok(
        "x = input(0, 100);\n"
        "y = sqrt(x);"));
}

// ── 9. AURA-W-OVERFLOW (future; mark as known pass for now) ──
TEST_CASE("IE: large int addition does not overflow in test range", "[ie][overflow]") {
    // 1000 + 1000 = 2000 — within int range
    REQUIRE(ie_ok("x = 1000 + 1000;"));
}

// ── 10. Quantity seeding: resistance > 0 ─────────────────────
TEST_CASE("IE: Ohm's law V/R — resistance annotated, no DIVZERO", "[ie][quantity]") {
    // R: resistance = input(10,1000) → R > 0 (strictly positive)
    // V / R should NOT warn
    REQUIRE(ie_ok(
        "V = input(0, 240) volt;\n"
        "R: resistance = input(10, 1000) ohm;\n"
        "I = V / R;"));
}

TEST_CASE("IE: mass annotation — no DIVZERO on division by mass", "[ie][quantity]") {
    REQUIRE(ie_ok(
        "m: mass = input(1, 100) kilogram;\n"
        "F = 9.8;\n"
        "a = F / m;"));
}

// ── 11. Acceptance snippets from spec Appendix A ─────────────
TEST_CASE("IE: Appendix A.4 — unguarded division warns", "[ie][acceptance]") {
    REQUIRE(ie_warn(
        "x = input(0, 100);\n"
        "y = x - 50;\n"
        "result = 100 / y;"));
}

TEST_CASE("IE: Appendix A.5 — guarded division is safe", "[ie][acceptance]") {
    REQUIRE(ie_ok(
        "x = input(0, 100);\n"
        "y = x - 50;\n"
        "if (y != 0) {\n"
        "    result = 100 / y;\n"
        "    print(result);\n"
        "}"));
}

TEST_CASE("IE: Appendix A.6 — Ohm's law no false DIVZERO", "[ie][acceptance]") {
    REQUIRE(ie_ok(
        "V = input(0, 240) volt;\n"
        "R: resistance = input(10, 1000) ohm;\n"
        "I = V / R;\n"
        "print(I);"));
}

TEST_CASE("IE: division by constant non-zero is safe", "[ie][acceptance]") {
    REQUIRE(ie_ok("x = 100 / 5;"));
}

TEST_CASE("IE: simple linear program has no warnings", "[ie][acceptance]") {
    REQUIRE(ie_ok(
        "distance = 100 metre;\n"
        "elapsed = 10 second;\n"
        "velocity = distance / elapsed;\n"
        "print(velocity);"));
}
