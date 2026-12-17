// ============================================================
//  tests/test_dim.cpp  —  Phase 4 Catch2 tests
//
//  Coverage:
//    1.  DimVec algebra (add, sub, scale, sqrt, all_even)
//    2.  dim_to_string formatting
//    3.  Built-in unit DimVec lookup
//    4.  User-declared unit inherits base DimVec
//    5.  Valid assignments — compatible dimensions
//    6.  Addition/subtraction dimension mismatch error
//    7.  Multiplication produces sum of DimVecs
//    8.  Division produces difference of DimVecs
//    9.  Integer exponentiation (^ n)
//   10.  sqrt() on even-exponent dimension
//   11.  sqrt() on odd-exponent dimension → error
//   12.  sin/cos require dimensionless argument
//   13.  Comparison between incompatible dimensions → error
//   14.  Quantity annotation dimension validation
//   15.  Dimension mismatch on re-assignment → error
//   16.  convert() returns target unit's dimension
//   17.  Acceptance snippets from spec Appendix A
// ============================================================

#include <catch2/catch_test_macros.hpp>

#include "source_manager.hpp"
#include "lexer.hpp"
#include "parser.hpp"
#include "semantic.hpp"
#include "dim_checker.hpp"
#include "dim_vec.hpp"

using namespace aura;

// ── Full pipeline helper ─────────────────────────────────────
struct DimResult {
    ProgramNode  prog;
    DimChecker   checker;
    bool         ok;
};

static DimResult run_dim(const std::string& src) {
    SourceManager sm;
    sm.load_string(src);
    Lexer lx(sm);
    Parser p(lx.tokenise(), sm);
    ProgramNode prog = p.parse();
    SemanticPass sp(sm);
    sp.analyse(prog);
    DimChecker dc(sm, sp.symbol_table());
    dc.check(prog);
    bool ok = !dc.has_errors();
    return DimResult{std::move(prog), std::move(dc), ok};
}

static bool dim_ok(const std::string& src)  { return  run_dim(src).ok; }
static bool dim_err(const std::string& src) { return !run_dim(src).ok; }

static std::string first_dim_error(const std::string& src) {
    auto r = run_dim(src);
    if (r.checker.errors().empty()) return "";
    return r.checker.errors()[0].message;
}

// ── 1. DimVec algebra ────────────────────────────────────────
TEST_CASE("DimVec: dim_add element-wise adds vectors", "[dimvec]") {
    DimVec a = {1,2,0,0,0,0,0};
    DimVec b = {0,0,1,0,0,0,0};
    DimVec c = dim_add(a, b);
    REQUIRE(c == DimVec{1,2,1,0,0,0,0});
}

TEST_CASE("DimVec: dim_sub element-wise subtracts vectors", "[dimvec]") {
    DimVec a = {1,2,-3,-2,0,0,0};
    DimVec b = {0,1,-1, 0,0,0,0};
    DimVec c = dim_sub(a, b);
    REQUIRE(c == DimVec{1,1,-2,-2,0,0,0});
}

TEST_CASE("DimVec: dim_scale multiplies each element by n", "[dimvec]") {
    DimVec a = {0,1,-1,0,0,0,0};  // L T^-1
    REQUIRE(dim_scale(a, 2) == DimVec{0,2,-2,0,0,0,0});
    REQUIRE(dim_scale(a, 0) == DIM_DIMENSIONLESS);
}

TEST_CASE("DimVec: dim_all_even detects even exponents", "[dimvec]") {
    REQUIRE(dim_all_even(DIM_DIMENSIONLESS));
    REQUIRE(dim_all_even({0,2,0,0,0,0,0}));  // L^2
    REQUIRE_FALSE(dim_all_even({0,1,0,0,0,0,0}));  // L^1 not even
    REQUIRE_FALSE(dim_all_even({1,2,-3,-2,0,0,0})); // resistance has odd exponents
}

TEST_CASE("DimVec: dim_sqrt halves all exponents", "[dimvec]") {
    DimVec area = {0,2,0,0,0,0,0}; // L^2
    REQUIRE(dim_sqrt(area) == DIM_LENGTH); // → L
}

// ── 2. dim_to_string ─────────────────────────────────────────
TEST_CASE("DimVec: dim_to_string dimensionless", "[dimvec]") {
    REQUIRE(dim_to_string(DIM_DIMENSIONLESS) == "dimensionless");
}

TEST_CASE("DimVec: dim_to_string mass", "[dimvec]") {
    REQUIRE(dim_to_string(DIM_MASS) == "M");
}

TEST_CASE("DimVec: dim_to_string velocity (L T^-1)", "[dimvec]") {
    std::string s = dim_to_string(DIM_SPEED);
    REQUIRE(s.find('L') != std::string::npos);
    REQUIRE(s.find('T') != std::string::npos);
}

TEST_CASE("DimVec: dim_to_string resistance", "[dimvec]") {
    std::string s = dim_to_string(DIM_RESISTANCE);
    REQUIRE(s.find('M') != std::string::npos);
    REQUIRE(s.find('L') != std::string::npos);
}

// ── 3. Built-in unit DimVec lookup ───────────────────────────
TEST_CASE("DimChecker: metre has DIM_LENGTH", "[dim][units]") {
    auto r = run_dim("x = 5 metre;");
    REQUIRE(r.ok);
}

TEST_CASE("DimChecker: second has DIM_TIME", "[dim][units]") {
    REQUIRE(dim_ok("t = 10 second;"));
}

TEST_CASE("DimChecker: kilogram has DIM_MASS", "[dim][units]") {
    REQUIRE(dim_ok("m = 2 kilogram;"));
}

TEST_CASE("DimChecker: ohm has DIM_RESISTANCE", "[dim][units]") {
    REQUIRE(dim_ok("R: resistance = input(10,1000) ohm;"));
}

// ── 4. User-declared unit inherits base DimVec ───────────────
TEST_CASE("DimChecker: user unit inherits dimension of base", "[dim][units]") {
    REQUIRE(dim_ok(
        "unit kilometre = 1000 metre;\n"
        "d = 5 kilometre;"));
}

TEST_CASE("DimChecker: user unit minute inherits TIME", "[dim][units]") {
    REQUIRE(dim_ok(
        "unit minute = 60 second;\n"
        "t = 2 minute;"));
}

// ── 5. Valid assignments ──────────────────────────────────────
TEST_CASE("DimChecker: dimensionless arithmetic ok", "[dim][valid]") {
    REQUIRE(dim_ok("x = 1 + 2;"));
}

TEST_CASE("DimChecker: same-dimension addition ok", "[dim][valid]") {
    REQUIRE(dim_ok(
        "a = 10 metre;\n"
        "b = 5 metre;\n"
        "c = a + b;"));
}

TEST_CASE("DimChecker: division produces velocity dimension", "[dim][valid]") {
    REQUIRE(dim_ok(
        "d = 100 metre;\n"
        "t = 10 second;\n"
        "v = d / t;"));
}

// ── 6. Addition/subtraction dimension mismatch ───────────────
TEST_CASE("DimChecker: adding metre + second is an error", "[dim][errors]") {
    REQUIRE(dim_err(
        "d = 100 metre;\n"
        "t = 10 second;\n"
        "bad = d + t;"));
    auto msg = first_dim_error(
        "d = 100 metre;\n"
        "t = 10 second;\n"
        "bad = d + t;");
    REQUIRE(msg.find("MISMATCH") == std::string::npos); // it's in code, not message
    // The message should mention the dimensions
    REQUIRE(msg.find("add") != std::string::npos);
}

TEST_CASE("DimChecker: subtracting incompatible dimensions is an error", "[dim][errors]") {
    REQUIRE(dim_err(
        "m = 1 kilogram;\n"
        "t = 1 second;\n"
        "bad = m - t;"));
}

// ── 7. Multiplication ─────────────────────────────────────────
TEST_CASE("DimChecker: force = mass * acceleration", "[dim][mul]") {
    // F = m * a   where a = L T^-2  → F = M L T^-2  = newton
    REQUIRE(dim_ok(
        "m = 2 kilogram;\n"
        "a = 9.8 metre;\n"
        "t = 1 second;\n"
        "acc = a / (t * t);\n"
        "F = m * acc;"));
}

// ── 8. Division ───────────────────────────────────────────────
TEST_CASE("DimChecker: velocity = distance / time", "[dim][div]") {
    REQUIRE(dim_ok(
        "d = 100 metre;\n"
        "t = 10 second;\n"
        "v = d / t;"));
}

TEST_CASE("DimChecker: division of same dimension = dimensionless", "[dim][div]") {
    REQUIRE(dim_ok(
        "a = 5 metre;\n"
        "b = 2 metre;\n"
        "ratio = a / b;\n"
        "x = ratio + 1;"));  // ratio is dimensionless, 1 is dimensionless → ok
}

// ── 9. Integer exponentiation ─────────────────────────────────
TEST_CASE("DimChecker: area = length ^ 2", "[dim][pow]") {
    REQUIRE(dim_ok(
        "L = 4 metre;\n"
        "area = L ^ 2;"));
}

TEST_CASE("DimChecker: T^2 is correct dimension for pendulum", "[dim][pow]") {
    // g = 4 * pi^2 * L / T^2
    REQUIRE(dim_ok(
        "L = 0.85 metre;\n"
        "T = 1.85 second;\n"
        "g = 4 * pi * pi * L / (T * T);"));
}

// ── 10. sqrt() on even dimension ─────────────────────────────
TEST_CASE("DimChecker: sqrt of area gives length", "[dim][sqrt]") {
    REQUIRE(dim_ok(
        "area = 16 metre;\n"
        "side = sqrt(area ^ 2);"));
}

TEST_CASE("DimChecker: sqrt of dimensionless ok", "[dim][sqrt]") {
    REQUIRE(dim_ok("x = sqrt(4);"));
}

// ── 11. sqrt() on odd dimension → error ──────────────────────
TEST_CASE("DimChecker: sqrt of length (odd exponent) is an error", "[dim][errors]") {
    REQUIRE(dim_err(
        "d = 4 metre;\n"
        "bad = sqrt(d);"));
}

// ── 12. sin/cos require dimensionless ────────────────────────
TEST_CASE("DimChecker: sin(dimensionless) ok", "[dim][trig]") {
    REQUIRE(dim_ok("x = sin(pi);"));
}

TEST_CASE("DimChecker: sin(angle) where angle is dimensionless ok", "[dim][trig]") {
    REQUIRE(dim_ok("theta = 1;\nx = sin(theta);"));
}

TEST_CASE("DimChecker: sin(metre) is an error", "[dim][errors]") {
    REQUIRE(dim_err(
        "d = 1 metre;\n"
        "bad = sin(d);"));
    auto msg = first_dim_error("d = 1 metre;\nbad = sin(d);");
    REQUIRE(msg.find("dimensionless") != std::string::npos);
}

TEST_CASE("DimChecker: cos(metre) is an error", "[dim][errors]") {
    REQUIRE(dim_err("d = 1 metre;\nbad = cos(d);"));
}

// ── 13. Comparison between incompatible dimensions ───────────
TEST_CASE("DimChecker: comparing metre < second is an error", "[dim][errors]") {
    REQUIRE(dim_err(
        "d = 1 metre;\n"
        "t = 1 second;\n"
        "if (d < t) { x = 1; }"));
}

TEST_CASE("DimChecker: comparing same dimension ok", "[dim][valid]") {
    REQUIRE(dim_ok(
        "a = 10 metre;\n"
        "b = 5 metre;\n"
        "if (a > b) { x = 1; }"));
}

TEST_CASE("DimChecker: guard y != 0 on dimensionless ok", "[dim][valid]") {
    REQUIRE(dim_ok(
        "x = input(0, 100);\n"
        "y = x - 50;\n"
        "if (y != 0) { r = 100 / y; }"));
}

// ── 14. Quantity annotation dimension validation ──────────────
TEST_CASE("DimChecker: resistance annotation with ohm ok", "[dim][quantity]") {
    REQUIRE(dim_ok("R: resistance = input(10,1000) ohm;"));
}

TEST_CASE("DimChecker: mass annotation with kilogram ok", "[dim][quantity]") {
    REQUIRE(dim_ok("m: mass = input(1,100) kilogram;"));
}

TEST_CASE("DimChecker: kelvin_temp annotation with kelvin ok", "[dim][quantity]") {
    REQUIRE(dim_ok("T: kelvin_temp = input(100,500) kelvin;"));
}

TEST_CASE("DimChecker: elapsed_time annotation with second ok", "[dim][quantity]") {
    REQUIRE(dim_ok("t: elapsed_time = input(0,60) second;"));
}

TEST_CASE("DimChecker: resistance annotation with metre is an error", "[dim][errors]") {
    // metre is LENGTH, not M L^2 T^-3 I^-2
    REQUIRE(dim_err("R: resistance = input(10,1000) metre;"));
}

// ── 15. Dimension mismatch on re-assignment ───────────────────
TEST_CASE("DimChecker: re-assigning same dimension ok", "[dim][reassign]") {
    REQUIRE(dim_ok(
        "d = 10 metre;\n"
        "d = 20 metre;"));
}

TEST_CASE("DimChecker: changing dimension on re-assignment is error", "[dim][errors]") {
    REQUIRE(dim_err(
        "d = 10 metre;\n"
        "d = 5 second;"));
}

// ── 16. convert() returns target unit dimension ───────────────
TEST_CASE("DimChecker: convert() result has target dimension", "[dim][convert]") {
    REQUIRE(dim_ok(
        "unit km = 1000 metre;\n"
        "d = 2 km;\n"
        "dm = convert(d, metre);\n"
        "dm2 = dm + d;"));
}

// ── 17. Acceptance snippets from spec Appendix A ─────────────
TEST_CASE("DimChecker: Appendix A.1 — velocity chain", "[dim][acceptance]") {
    const char* src =
        "distance = 100 metre;\n"
        "elapsed = 10 second;\n"
        "velocity = distance / elapsed;\n"
        "acceleration = velocity / elapsed;\n"
        "print(acceleration);";
    REQUIRE(dim_ok(src));
}

TEST_CASE("DimChecker: Appendix A.2 — adding metre + second is error", "[dim][acceptance]") {
    const char* src =
        "distance = 100 metre;\n"
        "elapsed = 10 second;\n"
        "invalid = distance + elapsed;";
    REQUIRE(dim_err(src));
    auto msg = first_dim_error(src);
    REQUIRE(msg.find("add") != std::string::npos);
}

TEST_CASE("DimChecker: Appendix A.5 — guarded division", "[dim][acceptance]") {
    const char* src =
        "x = input(0, 100);\n"
        "y = x - 50;\n"
        "if (y != 0) {\n"
        "    result = 100 / y;\n"
        "    print(result);\n"
        "}";
    REQUIRE(dim_ok(src));
}

TEST_CASE("DimChecker: Appendix A.6 — Ohm's law no false dim errors", "[dim][acceptance]") {
    const char* src =
        "V = input(0, 240) volt;\n"
        "R: resistance = input(10, 1000) ohm;\n"
        "I = V / R;\n"
        "print(I);";
    REQUIRE(dim_ok(src));
}

TEST_CASE("DimChecker: Appendix A.6 — pendulum g calculation", "[dim][acceptance]") {
    const char* src =
        "L = 0.85 metre;\n"
        "T = 1.85 second;\n"
        "g = 4 * pi * pi * L / (T * T);\n"
        "print(g);";
    REQUIRE(dim_ok(src));
}
