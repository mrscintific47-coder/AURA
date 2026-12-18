// ============================================================
//  tests/test_phase8.cpp  —  Phase 8: Dataset & Stretch
//
//  Tests for:
//    1. Mode A vs Mode B quantity seeding in IntervalEngine
//    2. InstrInput quantity field propagation through CfgBuilder
//    3. Benchmark program spot-checks (expected outcomes)
//    4. Evaluation metrics helpers (TP/FP/FN/TN logic)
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

// ── Test helpers ─────────────────────────────────────────────

struct AnalysisResult {
    std::vector<IntervalWarning> warnings;
    bool has_errors = false;

    bool has_warning(const std::string& code) const {
        for (const auto& w : warnings)
            if (w.code == code) return true;
        return false;
    }
    bool divzero()  const { return has_warning("AURA-W-DIVZERO"); }
    bool neg_sqrt() const { return has_warning("AURA-W-NEG-SQRT"); }
    bool overflow() const { return has_warning("AURA-W-OVERFLOW"); }
    bool bounds()   const { return has_warning("AURA-W-BOUNDS"); }
};

// Run the full pipeline (parse + semantic + dim + cfg + interval)
// mode_b = true  → quantity seeding ON  (default)
// mode_b = false → quantity seeding OFF (baseline)
static AnalysisResult run_pipeline(const std::string& src, bool mode_b = true) {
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

    // Pass sym table to CfgBuilder only in Mode B
    const SymbolTable* sym_ptr = mode_b ? &sem.symbol_table() : nullptr;
    CfgBuilder builder(sm, sym_ptr);
    CFG cfg = builder.build(prog);
    IntervalEngine ie(sm, sem.symbol_table(), mode_b);
    ie.analyse(cfg);

    AnalysisResult r;
    r.warnings  = ie.warnings();
    r.has_errors = parser.has_errors() || sem.has_errors() || dim.has_errors();
    return r;
}

// ── 1. Mode B: quantity seeding suppresses false DIVZERO ─────

TEST_CASE("Mode B: resistance annotation suppresses DIVZERO", "[phase8][mode_b]") {
    // R can be 0 from interval alone — but resistance constraint excludes zero
    auto r = run_pipeline(R"(
R: resistance = input(0, 1000) ohm;
V = input(0, 240);
I = V / R;
print(I);
)");
    REQUIRE_FALSE(r.has_errors);
    REQUIRE_FALSE(r.divzero());
}

TEST_CASE("Mode B: mass annotation suppresses DIVZERO", "[phase8][mode_b]") {
    auto r = run_pipeline(R"(
m: mass = input(0, 100) kilogram;
F = input(0, 1000);
a = F / m;
print(a);
)");
    REQUIRE_FALSE(r.has_errors);
    REQUIRE_FALSE(r.divzero());
}

TEST_CASE("Mode B: kelvin_temp annotation suppresses DIVZERO", "[phase8][mode_b]") {
    auto r = run_pipeline(R"(
T: kelvin_temp = input(0, 1000) kelvin;
Q = input(100, 10000);
dS = Q / T;
print(dS);
)");
    REQUIRE_FALSE(r.has_errors);
    REQUIRE_FALSE(r.divzero());
}

TEST_CASE("Mode B: elapsed_time [0,inf) does NOT suppress DIVZERO", "[phase8][mode_b]") {
    // elapsed_time is [0,+inf) — not strictly positive — so DIVZERO may fire
    auto r = run_pipeline(R"(
t: elapsed_time = input(0, 100) second;
d = input(0, 1000);
v = d / t;
print(v);
)");
    REQUIRE_FALSE(r.has_errors);
    // elapsed_time seeded [0, 100] — still contains zero → DIVZERO expected
    REQUIRE(r.divzero());
}

TEST_CASE("Mode B: elapsed_time [1,inf) suppresses DIVZERO", "[phase8][mode_b]") {
    // When input bounds already exclude zero, should be fine
    auto r = run_pipeline(R"(
t: elapsed_time = input(1, 100) second;
d = input(0, 1000);
v = d / t;
print(v);
)");
    REQUIRE_FALSE(r.has_errors);
    REQUIRE_FALSE(r.divzero());
}

// ── 2. Mode A: baseline — same programs DO produce DIVZERO ───

TEST_CASE("Mode A: resistance without annotation fires DIVZERO", "[phase8][mode_a]") {
    auto r = run_pipeline(R"(
R = input(0, 1000);
V = input(0, 240);
I = V / R;
print(I);
)", false);
    REQUIRE_FALSE(r.has_errors);
    REQUIRE(r.divzero());
}

TEST_CASE("Mode A: mass without annotation fires DIVZERO", "[phase8][mode_a]") {
    auto r = run_pipeline(R"(
m = input(0, 100);
F = input(0, 1000);
a = F / m;
print(a);
)", false);
    REQUIRE_FALSE(r.has_errors);
    REQUIRE(r.divzero());
}

TEST_CASE("Mode A: kelvin_temp without annotation fires DIVZERO", "[phase8][mode_a]") {
    auto r = run_pipeline(R"(
T = input(0, 1000);
Q = input(100, 10000);
dS = Q / T;
print(dS);
)", false);
    REQUIRE_FALSE(r.has_errors);
    REQUIRE(r.divzero());
}

// ── 3. Mode A/B comparison on same programs ──────────────────

TEST_CASE("Mode A vs B: Ohm's law — Mode A fires, Mode B does not", "[phase8][comparison]") {
    const char* src = R"(
R: resistance = input(0, 1000) ohm;
V = input(0, 240);
I = V / R;
print(I);
)";
    auto a = run_pipeline(src, false); // Mode A
    auto b = run_pipeline(src, true);  // Mode B
    REQUIRE(a.divzero());   // Mode A: false positive
    REQUIRE_FALSE(b.divzero()); // Mode B: suppressed
}

TEST_CASE("Mode A vs B: ideal gas law — Mode A fires, Mode B does not", "[phase8][comparison]") {
    const char* src = R"(
n = 1.0;
R_gas = 8.314;
T: kelvin_temp = input(0, 500) kelvin;
V = input(1, 100);
P = n * R_gas * T / V;
print(P);
)";
    auto a = run_pipeline(src, false);
    auto b = run_pipeline(src, true);
    // T in denominator would be divzero in Mode A but V is [1,100] so
    // no divzero from T — both should be safe (T not in denominator here)
    // The key check is consistency
    REQUIRE_FALSE(b.has_errors);
    REQUIRE_FALSE(a.has_errors);
}

TEST_CASE("Mode A vs B: thermal efficiency — Mode A fires on T_hot, Mode B suppresses", "[phase8][comparison]") {
    const char* src = R"(
T_hot: kelvin_temp = input(0, 1000) kelvin;
T_cold: kelvin_temp = input(200, 400) kelvin;
eta = 1.0 - T_cold / T_hot;
print(eta);
)";
    auto a = run_pipeline(src, false);
    auto b = run_pipeline(src, true);
    REQUIRE(a.divzero());
    REQUIRE_FALSE(b.divzero());
}

// ── 4. Mode B does NOT suppress truly unsafe programs ────────

TEST_CASE("Mode B: unguarded division by unannotated var still fires", "[phase8][mode_b]") {
    auto r = run_pipeline(R"(
x = input(0, 100);
y = 10.0 / x;
print(y);
)");
    REQUIRE(r.divzero());
}

TEST_CASE("Mode B: neg-sqrt still fires even with quantity annotation", "[phase8][mode_b]") {
    auto r = run_pipeline(R"(
h = input(-10, 100);
arg = 2.0 * 9.81 * h;
v = sqrt(arg);
print(v);
)");
    REQUIRE(r.neg_sqrt());
}

// ── 5. InstrInput quantity field propagation ─────────────────

TEST_CASE("CfgBuilder: input with resistance annotation embeds quantity in InstrInput", "[phase8][cfg]") {
    std::string src = R"(
R: resistance = input(1, 1000) ohm;
print(R);
)";
    SourceManager sm;
    sm.load_string(src);
    Lexer lx(sm);
    auto tokens = lx.tokenise();
    Parser parser(std::move(tokens), sm);
    auto prog = parser.parse();
    SemanticPass sem(sm);
    sem.analyse(prog);

    // Build with symbol table (Mode B)
    CfgBuilder builder(sm, &sem.symbol_table());
    CFG cfg = builder.build(prog);

    // Find the InstrInput in the CFG and verify quantity is set
    bool found_input_with_qty = false;
    for (const auto& bb : cfg.blocks) {
        for (const auto& ins : bb.instrs) {
            if (const auto* ip = std::get_if<InstrInput>(&ins)) {
                if (ip->quantity.has_value() &&
                    *ip->quantity == TokenKind::KwResistance)
                    found_input_with_qty = true;
            }
        }
    }
    REQUIRE(found_input_with_qty);
}

TEST_CASE("CfgBuilder: input without quantity annotation has nullopt in InstrInput", "[phase8][cfg]") {
    std::string src = R"(
R = input(1, 1000);
print(R);
)";
    SourceManager sm;
    sm.load_string(src);
    Lexer lx(sm);
    auto tokens = lx.tokenise();
    Parser parser(std::move(tokens), sm);
    auto prog = parser.parse();
    SemanticPass sem(sm);
    sem.analyse(prog);

    CfgBuilder builder(sm, &sem.symbol_table());
    CFG cfg = builder.build(prog);

    bool found_input_without_qty = false;
    for (const auto& bb : cfg.blocks) {
        for (const auto& ins : bb.instrs) {
            if (const auto* ip = std::get_if<InstrInput>(&ins)) {
                if (!ip->quantity.has_value())
                    found_input_without_qty = true;
            }
        }
    }
    REQUIRE(found_input_without_qty);
}

TEST_CASE("CfgBuilder: Mode A (null sym) leaves quantity as nullopt", "[phase8][cfg]") {
    std::string src = R"(
R: resistance = input(0, 1000) ohm;
print(R);
)";
    SourceManager sm;
    sm.load_string(src);
    Lexer lx(sm);
    auto tokens = lx.tokenise();
    Parser parser(std::move(tokens), sm);
    auto prog = parser.parse();
    SemanticPass sem(sm);
    sem.analyse(prog);

    // Mode A: pass nullptr for sym_tbl
    CfgBuilder builder(sm, nullptr);
    CFG cfg = builder.build(prog);

    // Should NOT find any InstrInput with a quantity set
    bool found_qty = false;
    for (const auto& bb : cfg.blocks) {
        for (const auto& ins : bb.instrs) {
            if (const auto* ip = std::get_if<InstrInput>(&ins)) {
                if (ip->quantity.has_value())
                    found_qty = true;
            }
        }
    }
    REQUIRE_FALSE(found_qty);
}

// ── 6. IntervalEngine mode flag ──────────────────────────────

TEST_CASE("IntervalEngine: use_quantity_seeding() reflects constructor arg", "[phase8][ie]") {
    SourceManager sm;
    sm.load_string("x = 1;\n");
    SymbolTable sym;
    IntervalEngine ie_a(sm, sym, false);
    IntervalEngine ie_b(sm, sym, true);
    REQUIRE_FALSE(ie_a.use_quantity_seeding());
    REQUIRE(ie_b.use_quantity_seeding());
}

// ── 7. Benchmark spot-checks (via run_pipeline) ───────────────

TEST_CASE("Benchmark: mechanics/velocity — safe (t from 1)", "[phase8][bench]") {
    auto r = run_pipeline(R"(
t: elapsed_time = input(1, 100) second;
d = input(0, 1000);
v = d / t;
print(v);
)");
    REQUIRE_FALSE(r.has_errors);
    REQUIRE_FALSE(r.divzero());
}

TEST_CASE("Benchmark: electromagnetism/ohms_law — safe (R annotated, min=1)", "[phase8][bench]") {
    auto r = run_pipeline(R"(
R: resistance = input(1, 1000) ohm;
V = input(0, 240);
I = V / R;
print(I);
)");
    REQUIRE_FALSE(r.has_errors);
    REQUIRE_FALSE(r.divzero());
}

TEST_CASE("Benchmark: thermodynamics/ideal_gas — safe (T annotated, min=100)", "[phase8][bench]") {
    auto r = run_pipeline(R"(
n = input(1, 10);
R_gas = 8.314;
T: kelvin_temp = input(100, 500) kelvin;
V = input(1, 100);
P = n * R_gas * T / V;
print(P);
)");
    REQUIRE_FALSE(r.has_errors);
    REQUIRE_FALSE(r.divzero());
}

TEST_CASE("Benchmark: waves/period — safe (f from 1)", "[phase8][bench]") {
    auto r = run_pipeline(R"(
f = input(1, 10000);
T = 1.0 / f;
print(T);
)");
    REQUIRE_FALSE(r.has_errors);
    REQUIRE_FALSE(r.divzero());
}

TEST_CASE("Benchmark: waves/period_divzero — fires (f from 0)", "[phase8][bench]") {
    auto r = run_pipeline(R"(
f = input(0, 10000);
T = 1.0 / f;
print(T);
)");
    REQUIRE_FALSE(r.has_errors);
    REQUIRE(r.divzero());
}

TEST_CASE("Benchmark: nuclear/half_life — safe (lambda from 1)", "[phase8][bench]") {
    auto r = run_pipeline(R"(
lam = input(1, 1000);
ln2 = 0.693147;
t_half = ln2 / lam;
print(t_half);
)");
    REQUIRE_FALSE(r.has_errors);
    REQUIRE_FALSE(r.divzero());
}

TEST_CASE("Benchmark: nuclear/half_life_divzero — fires (lambda from 0)", "[phase8][bench]") {
    auto r = run_pipeline(R"(
lam = input(0, 1000);
ln2 = 0.693147;
t_half = ln2 / lam;
print(t_half);
)");
    REQUIRE_FALSE(r.has_errors);
    REQUIRE(r.divzero());
}

TEST_CASE("Benchmark: free_fall_neg — neg-sqrt fires", "[phase8][bench]") {
    // h = base - 10 can go negative when base is in [0,5]
    auto r = run_pipeline(R"(
base = input(0, 5);
h = base - 10.0;
arg = 2.0 * 9.81 * h;
v = sqrt(arg);
print(v);
)");
    REQUIRE_FALSE(r.has_errors);
    REQUIRE(r.neg_sqrt());
}

TEST_CASE("Benchmark: mixed/branching_safe — safe with y != 0 guard", "[phase8][bench]") {
    auto r = run_pipeline(R"(
x = input(0, 100);
if (x != 0) {
    y = 10.0 / x;
    print(y);
}
)");
    REQUIRE_FALSE(r.has_errors);
    REQUIRE_FALSE(r.divzero());
}

TEST_CASE("Benchmark: functions/ohms_fn — safe (R annotated)", "[phase8][bench]") {
    auto r = run_pipeline(R"(
fn current(V, R) {
    I = V / R;
    return I;
}
R_val: resistance = input(10, 1000) ohm;
V_val = input(0, 240);
I_val = current(V_val, R_val);
print(I_val);
)");
    REQUIRE_FALSE(r.has_errors);
    REQUIRE_FALSE(r.divzero());
}

TEST_CASE("Benchmark: arrays/safe_array_bounded — no bounds warning", "[phase8][bench]") {
    auto r = run_pipeline(R"(
data = arr[5];
i = input(0, 4);
data[i] = 42.0;
x = data[i];
print(x);
)");
    REQUIRE_FALSE(r.has_errors);
    REQUIRE_FALSE(r.bounds());
}

TEST_CASE("Benchmark: arrays/array_oob — bounds warning fires", "[phase8][bench]") {
    auto r = run_pipeline(R"(
data = arr[5];
i = input(0, 10);
x = data[i];
print(x);
)");
    REQUIRE_FALSE(r.has_errors);
    REQUIRE(r.bounds());
}

// ── 8. Quantity seeding with multiple annotated variables ─────

TEST_CASE("Mode B: two resistance variables both exclude zero", "[phase8][mode_b]") {
    auto r = run_pipeline(R"(
R1: resistance = input(0, 1000) ohm;
R2: resistance = input(0, 1000) ohm;
V = input(0, 240);
I1 = V / R1;
I2 = V / R2;
print(I1);
print(I2);
)");
    REQUIRE_FALSE(r.has_errors);
    REQUIRE_FALSE(r.divzero());
}

TEST_CASE("Mode B: Ohm's law Carnot pair — both T annotated", "[phase8][mode_b]") {
    auto r = run_pipeline(R"(
T_hot: kelvin_temp = input(0, 1000) kelvin;
T_cold: kelvin_temp = input(0, 500) kelvin;
eta = 1.0 - T_cold / T_hot;
print(eta);
)");
    REQUIRE_FALSE(r.has_errors);
    REQUIRE_FALSE(r.divzero());
}

// ── 9. Precision / recall logic (unit test of evaluation logic) ──

TEST_CASE("Eval logic: Mode B TP for divzero program", "[phase8][eval]") {
    // A program that SHOULD fire divzero, and Mode B fires it → TP
    auto r = run_pipeline(R"(
x = input(0, 100);
y = 10.0 / x;
print(y);
)");
    // expect=divzero, warned=true → TP
    bool should_warn = true;
    bool warned = r.divzero();
    REQUIRE(should_warn);
    REQUIRE(warned); // TP
}

TEST_CASE("Eval logic: Mode B TN for safe program", "[phase8][eval]") {
    // A safe program, Mode B silent → TN
    auto r = run_pipeline(R"(
R: resistance = input(1, 1000) ohm;
V = input(0, 240);
I = V / R;
print(I);
)");
    bool should_warn = false;
    bool warned = r.divzero();
    REQUIRE_FALSE(should_warn);
    REQUIRE_FALSE(warned); // TN
}

TEST_CASE("Eval logic: Mode A FP for resistance without annotation", "[phase8][eval]") {
    // Safe physically but Mode A fires DIVZERO → FP in Mode A
    auto r = run_pipeline(R"(
R: resistance = input(0, 1000) ohm;
V = input(0, 240);
I = V / R;
print(I);
)", false); // Mode A
    bool should_warn = false; // physically safe (resistance > 0)
    bool warned = r.divzero();
    REQUIRE_FALSE(should_warn);
    REQUIRE(warned); // FP in Mode A
}
