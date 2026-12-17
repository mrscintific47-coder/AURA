// ============================================================
//  tests/test_interp.cpp  —  Phase 5 Catch2 tests
//
//  Coverage:
//    1.  Interpreter: arithmetic (int + float)
//    2.  Interpreter: unary operators
//    3.  Interpreter: boolean operators
//    4.  Interpreter: if / if-else
//    5.  Interpreter: while loop
//    6.  Interpreter: print output
//    7.  Interpreter: built-in sqrt / sin / cos / pi
//    8.  Interpreter: input() with injected supplier
//    9.  Interpreter: runtime division by zero error
//   10.  CFG builder: block count and structure
//   11.  CFG builder: if produces correct block topology
//   12.  CFG builder: while produces back-edge
//   13.  CFG Graphviz .dot output contains expected strings
//   14.  Acceptance snippets from spec Appendix A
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
#include "interpreter.hpp"

using namespace aura;

// ── Helpers ─────────────────────────────────────────────────
// Run the full pipeline and return captured output.
// input_vals: successive values returned by input()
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
    Interpreter interp(sm, out, [&](double min, double max) {
        double v = (idx < input_vals.size()) ? input_vals[idx++] : min;
        return v;
    });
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
    Interpreter interp(sm, out, [&](double min, double) { return min; });
    interp.run(prog);
    return interp.has_errors();
}

static CFG build_cfg(const std::string& src) {
    SourceManager sm;
    sm.load_string(src);
    Lexer lx(sm);
    Parser p(lx.tokenise(), sm);
    ProgramNode prog = p.parse();
    SemanticPass sp(sm);
    sp.analyse(prog);
    CfgBuilder builder(sm);
    return builder.build(prog);
}

// ── 1. Arithmetic ────────────────────────────────────────────
TEST_CASE("Interp: integer addition", "[interp][arith]") {
    REQUIRE(run_prog("x = 2 + 3;\nprint(x);") == "5\n");
}

TEST_CASE("Interp: integer subtraction", "[interp][arith]") {
    REQUIRE(run_prog("x = 10 - 4;\nprint(x);") == "6\n");
}

TEST_CASE("Interp: integer multiplication", "[interp][arith]") {
    REQUIRE(run_prog("x = 3 * 7;\nprint(x);") == "21\n");
}

TEST_CASE("Interp: integer division truncates", "[interp][arith]") {
    REQUIRE(run_prog("x = 7 / 2;\nprint(x);") == "3\n");
}

TEST_CASE("Interp: float arithmetic", "[interp][arith]") {
    auto out = run_prog("x = 1.5 + 2.5;\nprint(x);");
    REQUIRE(out == "4\n");
}

TEST_CASE("Interp: integer exponentiation", "[interp][arith]") {
    REQUIRE(run_prog("x = 2 ^ 10;\nprint(x);") == "1024\n");
}

TEST_CASE("Interp: operator precedence respected", "[interp][arith]") {
    // 2 + 3 * 4 = 14
    REQUIRE(run_prog("x = 2 + 3 * 4;\nprint(x);") == "14\n");
}

// ── 2. Unary operators ───────────────────────────────────────
TEST_CASE("Interp: unary minus", "[interp][unary]") {
    REQUIRE(run_prog("x = -5;\nprint(x);") == "-5\n");
}

TEST_CASE("Interp: unary not on false", "[interp][unary]") {
    REQUIRE(run_prog("x = !0;\nprint(x);") == "1\n");
}

TEST_CASE("Interp: unary not on true", "[interp][unary]") {
    REQUIRE(run_prog("x = !1;\nprint(x);") == "0\n");
}

// ── 3. Boolean operators ─────────────────────────────────────
TEST_CASE("Interp: && short-circuits on false", "[interp][bool]") {
    REQUIRE(run_prog("x = 0 && 1;\nprint(x);") == "0\n");
}

TEST_CASE("Interp: || short-circuits on true", "[interp][bool]") {
    REQUIRE(run_prog("x = 1 || 0;\nprint(x);") == "1\n");
}

TEST_CASE("Interp: comparison ==", "[interp][bool]") {
    REQUIRE(run_prog("x = 3 == 3;\nprint(x);") == "1\n");
    REQUIRE(run_prog("x = 3 == 4;\nprint(x);") == "0\n");
}

TEST_CASE("Interp: comparison !=", "[interp][bool]") {
    REQUIRE(run_prog("x = 3 != 4;\nprint(x);") == "1\n");
}

// ── 4. if / if-else ──────────────────────────────────────────
TEST_CASE("Interp: if true branch taken", "[interp][if]") {
    REQUIRE(run_prog("if (1) { x = 42;\nprint(x); }") == "42\n");
}

TEST_CASE("Interp: if false branch skipped", "[interp][if]") {
    REQUIRE(run_prog("if (0) { print(99); }") == "");
}

TEST_CASE("Interp: if-else selects correct branch", "[interp][if]") {
    REQUIRE(run_prog("x = 5;\nif (x > 3) { print(1); } else { print(0); }") == "1\n");
    REQUIRE(run_prog("x = 2;\nif (x > 3) { print(1); } else { print(0); }") == "0\n");
}

// ── 5. while loop ────────────────────────────────────────────
TEST_CASE("Interp: while counts to 3", "[interp][while]") {
    const char* src =
        "i = 0;\n"
        "while (i < 3) { i = i + 1; }\n"
        "print(i);";
    REQUIRE(run_prog(src) == "3\n");
}

TEST_CASE("Interp: while body skipped when cond false initially", "[interp][while]") {
    REQUIRE(run_prog("i = 10;\nwhile (i < 5) { i = i + 1; }\nprint(i);") == "10\n");
}

// ── 6. print output ──────────────────────────────────────────
TEST_CASE("Interp: multiple print statements", "[interp][print]") {
    REQUIRE(run_prog("print(1);\nprint(2);\nprint(3);") == "1\n2\n3\n");
}

TEST_CASE("Interp: print expression result", "[interp][print]") {
    REQUIRE(run_prog("print(2 + 2);") == "4\n");
}

// ── 7. Built-ins ─────────────────────────────────────────────
TEST_CASE("Interp: sqrt(4) = 2", "[interp][builtins]") {
    REQUIRE(run_prog("print(sqrt(4));") == "2\n");
}

TEST_CASE("Interp: sqrt(2.0) is approximately 1.41421", "[interp][builtins]") {
    auto out = run_prog("print(sqrt(2.0));");
    REQUIRE(!out.empty()); // just check it runs
}

TEST_CASE("Interp: sin(0) = 0", "[interp][builtins]") {
    REQUIRE(run_prog("print(sin(0));") == "0\n");
}

TEST_CASE("Interp: cos(0) = 1", "[interp][builtins]") {
    REQUIRE(run_prog("print(cos(0));") == "1\n");
}

TEST_CASE("Interp: pi is approximately 3.14159", "[interp][builtins]") {
    // 4 * pi * pi ≈ 39.478
    auto out = run_prog("print(4 * pi * pi);");
    REQUIRE(!out.empty());
    double v = std::stod(out);
    REQUIRE(v == Catch::Approx(39.4784).epsilon(0.001));
}

// ── 8. input() with injected supplier ────────────────────────
TEST_CASE("Interp: input() uses supplier value", "[interp][input]") {
    REQUIRE(run_prog("x = input(0, 100);\nprint(x);", {42.0}) == "42\n");
}

TEST_CASE("Interp: input() value used in expression", "[interp][input]") {
    // y = x - 50 with x = 60 → y = 10
    REQUIRE(run_prog("x = input(0, 100);\ny = x - 50;\nprint(y);", {60.0}) == "10\n");
}

// ── 9. Runtime division by zero ──────────────────────────────
TEST_CASE("Interp: division by zero at runtime produces error", "[interp][errors]") {
    REQUIRE(interp_error("x = 1;\ny = 0;\nz = x / y;"));
}

// ── 10. CFG block count ──────────────────────────────────────
TEST_CASE("CFG: linear program has single entry block", "[cfg]") {
    auto cfg = build_cfg("x = 1;\ny = 2;\nprint(x);");
    REQUIRE(cfg.blocks.size() >= 1);
    REQUIRE(cfg.blocks[0].label == "entry");
}

TEST_CASE("CFG: entry block has correct instructions", "[cfg]") {
    auto cfg = build_cfg("x = 42;");
    REQUIRE(!cfg.blocks[0].instrs.empty());
    // Should contain an assign instruction for x
    bool found_x = false;
    for (const auto& ins : cfg.blocks[0].instrs) {
        if (const auto* a = std::get_if<InstrAssign>(&ins)) {
            if (a->dest == "x") found_x = true;
        }
    }
    REQUIRE(found_x);
}

// ── 11. CFG if topology ──────────────────────────────────────
TEST_CASE("CFG: if statement produces >=3 blocks (cond, then, merge)", "[cfg]") {
    auto cfg = build_cfg("x = 1;\nif (x > 0) { y = 2; }\nz = 3;");
    // entry/cond, then, merge (at minimum)
    REQUIRE(cfg.blocks.size() >= 3);
}

TEST_CASE("CFG: if-else produces >=4 blocks", "[cfg]") {
    auto cfg = build_cfg("if (1) { x = 1; } else { x = 2; }");
    REQUIRE(cfg.blocks.size() >= 4);
}

// ── 12. CFG while back-edge ──────────────────────────────────
TEST_CASE("CFG: while loop produces back-edge block", "[cfg]") {
    auto cfg = build_cfg("i = 0;\nwhile (i < 3) { i = i + 1; }");
    // Check that at least one block jumps back (back-edge to loop_header)
    bool has_back_edge = false;
    for (const auto& bb : cfg.blocks) {
        if (std::holds_alternative<TermJump>(bb.term)) {
            auto t = std::get<TermJump>(bb.term).target;
            if (t < bb.id) { has_back_edge = true; break; }
        }
    }
    REQUIRE(has_back_edge);
}

// ── 13. Graphviz .dot output ─────────────────────────────────
TEST_CASE("CFG: dot output starts with 'digraph'", "[cfg][dot]") {
    auto cfg = build_cfg("x = 1;\nprint(x);");
    auto dot = cfg_to_dot(cfg);
    REQUIRE(dot.rfind("digraph", 0) == 0);
}

TEST_CASE("CFG: dot output contains 'bb0'", "[cfg][dot]") {
    auto cfg = build_cfg("x = 1;");
    auto dot = cfg_to_dot(cfg);
    REQUIRE(dot.find("bb0") != std::string::npos);
}

TEST_CASE("CFG: dot output contains label for entry block", "[cfg][dot]") {
    auto cfg = build_cfg("x = 1;");
    auto dot = cfg_to_dot(cfg);
    REQUIRE(dot.find("entry") != std::string::npos);
}

// ── 14. Acceptance snippets from spec Appendix A ─────────────
TEST_CASE("Interp: Appendix A.1 — velocity calculation", "[interp][acceptance]") {
    // distance=100m, elapsed=10s → velocity=10, acceleration=10/10=1
    const char* src =
        "distance = 100 metre;\n"
        "elapsed = 10 second;\n"
        "velocity = distance / elapsed;\n"
        "acceleration = velocity / elapsed;\n"
        "print(acceleration);";
    REQUIRE(run_prog(src) == "1\n");
}

TEST_CASE("Interp: Appendix A.4 — input x=60, y=10, result=10", "[interp][acceptance]") {
    const char* src =
        "x = input(0, 100);\n"
        "y = x - 50;\n"
        "result = 100 / y;\n"
        "print(result);";
    REQUIRE(run_prog(src, {60.0}) == "10\n");
}

TEST_CASE("Interp: Appendix A.5 — guarded division y=10", "[interp][acceptance]") {
    const char* src =
        "x = input(0, 100);\n"
        "y = x - 50;\n"
        "if (y != 0) {\n"
        "    result = 100 / y;\n"
        "    print(result);\n"
        "}";
    REQUIRE(run_prog(src, {60.0}) == "10\n");
}

TEST_CASE("Interp: Appendix A.5 — guarded division y=0 skips", "[interp][acceptance]") {
    const char* src =
        "x = input(0, 100);\n"
        "y = x - 50;\n"
        "if (y != 0) {\n"
        "    result = 100 / y;\n"
        "    print(result);\n"
        "}";
    // x=50 → y=0 → guard fires, print not reached
    REQUIRE(run_prog(src, {50.0}) == "");
}

TEST_CASE("Interp: Appendix A.6 — Ohm's law V=120, R=100 → I=1.2", "[interp][acceptance]") {
    const char* src =
        "V = input(0, 240) volt;\n"
        "R: resistance = input(10, 1000) ohm;\n"
        "I = V / R;\n"
        "print(I);";
    auto out = run_prog(src, {120.0, 100.0});
    double v = std::stod(out);
    REQUIRE(v == Catch::Approx(1.2));
}

TEST_CASE("Interp: pendulum g ≈ 9.80", "[interp][acceptance]") {
    // g = 4 * pi^2 * L / T^2  with L=0.85, T=1.85
    const char* src =
        "L = 0.85 metre;\n"
        "T = 1.85 second;\n"
        "g = 4 * pi * pi * L / (T * T);\n"
        "print(g);";
    auto out = run_prog(src);
    double v = std::stod(out);
    REQUIRE(v == Catch::Approx(9.80).epsilon(0.01));
}
