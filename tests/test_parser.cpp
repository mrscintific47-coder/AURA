// ============================================================
//  tests/test_parser.cpp  —  Phase 2 Catch2 tests
//
//  Coverage:
//    1.  Helpers: lex+parse pipeline, AstPrinter round-trip
//    2.  Literals: int, float, pi
//    3.  Identifier expressions
//    4.  Unary operators: -, !
//    5.  Binary operators: precedence and associativity
//    6.  Right-associativity of ^ and **
//    7.  Grouping with parentheses overrides precedence
//    8.  Built-in calls: sqrt, sin, cos
//    9.  convert() expression
//   10.  input() expression
//   11.  Assignment statements (plain and unit-annotated)
//   12.  Quantity-annotated variable declarations
//   13.  unit declarations
//   14.  if / if-else statements
//   15.  while statements
//   16.  print statements
//   17.  Nested blocks and mixed statements
//   18.  Error recovery: bad token, missing semicolon
//   19.  Acceptance snippets from spec Appendix A
// ============================================================

#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include "source_manager.hpp"
#include "lexer.hpp"
#include "parser.hpp"
#include "ast_printer.hpp"

using namespace aura;

// ── Helpers ─────────────────────────────────────────────────
static ProgramNode parse_prog(const std::string& src) {
    SourceManager sm;
    sm.load_string(src);
    Lexer lx(sm);
    Parser p(lx.tokenise(), sm);
    return p.parse();
}

static std::string ast(const std::string& src) {
    SourceManager sm;
    sm.load_string(src);
    Lexer lx(sm);
    Parser p(lx.tokenise(), sm);
    ProgramNode prog = p.parse();
    AstPrinter pr;
    return pr.print_program(prog);
}

static bool no_errors(const std::string& src) {
    SourceManager sm;
    sm.load_string(src);
    Lexer lx(sm);
    Parser p(lx.tokenise(), sm);
    p.parse();
    return !p.has_errors();
}

static bool has_errors(const std::string& src) {
    return !no_errors(src);
}

// ── 1. Helpers / basic program ───────────────────────────────
TEST_CASE("Parser: empty program", "[parser]") {
    auto prog = parse_prog("");
    REQUIRE(prog.stmts.empty());
}

TEST_CASE("Parser: AstPrinter on empty program", "[parser][printer]") {
    REQUIRE(ast("") == "(program)");
}

// ── 2. Literals ─────────────────────────────────────────────
TEST_CASE("Parser: integer literal in assignment", "[parser][literals]") {
    REQUIRE(ast("x = 42;") == "(program (assign x (int 42)))");
}

TEST_CASE("Parser: float literal in assignment", "[parser][literals]") {
    auto out = ast("x = 3.14;");
    REQUIRE(out.find("(float") != std::string::npos);
}

TEST_CASE("Parser: pi in assignment", "[parser][literals]") {
    REQUIRE(ast("x = pi;") == "(program (assign x pi))");
}

TEST_CASE("Parser: zero literal", "[parser][literals]") {
    REQUIRE(ast("x = 0;") == "(program (assign x (int 0)))");
}

// ── 3. Identifiers ──────────────────────────────────────────
TEST_CASE("Parser: identifier expression", "[parser][ident]") {
    REQUIRE(ast("x = y;") == "(program (assign x y))");
}

// ── 4. Unary operators ──────────────────────────────────────
TEST_CASE("Parser: unary minus", "[parser][unary]") {
    REQUIRE(ast("x = -42;") == "(program (assign x (- (int 42))))");
}

TEST_CASE("Parser: unary not", "[parser][unary]") {
    REQUIRE(ast("x = !y;") == "(program (assign x (! y)))");
}

TEST_CASE("Parser: double negation", "[parser][unary]") {
    REQUIRE(ast("x = --y;") == "(program (assign x (- (- y))))");
}

// ── 5. Binary operators: precedence ─────────────────────────
TEST_CASE("Parser: addition is left-associative", "[parser][precedence]") {
    // 1 + 2 + 3  →  (+ (+ 1 2) 3)
    REQUIRE(ast("x = 1 + 2 + 3;") ==
            "(program (assign x (+ (+ (int 1) (int 2)) (int 3))))");
}

TEST_CASE("Parser: * binds tighter than +", "[parser][precedence]") {
    // 1 + 2 * 3  →  (+ 1 (* 2 3))
    REQUIRE(ast("x = 1 + 2 * 3;") ==
            "(program (assign x (+ (int 1) (* (int 2) (int 3)))))");
}

TEST_CASE("Parser: * and / are left-associative", "[parser][precedence]") {
    // 8 / 2 / 2  →  (/ (/ 8 2) 2)
    REQUIRE(ast("x = 8 / 2 / 2;") ==
            "(program (assign x (/ (/ (int 8) (int 2)) (int 2))))");
}

TEST_CASE("Parser: comparison binds less than +", "[parser][precedence]") {
    // a + b < c + d  →  (< (+ a b) (+ c d))
    REQUIRE(ast("x = a + b < c + d;") ==
            "(program (assign x (< (+ a b) (+ c d))))");
}

TEST_CASE("Parser: && binds tighter than ||", "[parser][precedence]") {
    // a || b && c  →  (|| a (&& b c))
    REQUIRE(ast("x = a || b && c;") ==
            "(program (assign x (|| a (&& b c))))");
}

TEST_CASE("Parser: == binds tighter than &&", "[parser][precedence]") {
    // a && b == c  →  (&& a (== b c))
    REQUIRE(ast("x = a && b == c;") ==
            "(program (assign x (&& a (== b c))))");
}

// ── 6. Right-associativity of ^ and ** ──────────────────────
TEST_CASE("Parser: ^ is right-associative (via grouping)", "[parser][precedence]") {
    // Grammar D3: a ^ b ^ c is a syntax error — must write a ^ (b ^ c)
    // So test: a ^ (b ^ c)  →  (^ a (^ b c))
    REQUIRE(ast("x = a ^ (b ^ c);") ==
            "(program (assign x (^ a (^ b c))))");
}

TEST_CASE("Parser: ** is synonym for ^", "[parser][precedence]") {
    REQUIRE(ast("x = a ** 2;") ==
            "(program (assign x (^ a (int 2))))");
}

TEST_CASE("Parser: ^ binds tighter than *", "[parser][precedence]") {
    // 2 * 3 ^ 4  →  (* 2 (^ 3 4))
    REQUIRE(ast("x = 2 * 3 ^ 4;") ==
            "(program (assign x (* (int 2) (^ (int 3) (int 4)))))");
}

// ── 7. Grouping overrides precedence ────────────────────────
TEST_CASE("Parser: parentheses override precedence", "[parser][grouping]") {
    // (1 + 2) * 3  →  (* (+ 1 2) 3)
    REQUIRE(ast("x = (1 + 2) * 3;") ==
            "(program (assign x (* (+ (int 1) (int 2)) (int 3))))");
}

TEST_CASE("Parser: nested parentheses", "[parser][grouping]") {
    REQUIRE(ast("x = ((a));") == "(program (assign x a))");
}

// ── 8. Built-in calls ────────────────────────────────────────
TEST_CASE("Parser: sqrt call", "[parser][builtins]") {
    REQUIRE(ast("x = sqrt(y);") == "(program (assign x (sqrt y)))");
}

TEST_CASE("Parser: sin call", "[parser][builtins]") {
    REQUIRE(ast("x = sin(a);") == "(program (assign x (sin a)))");
}

TEST_CASE("Parser: cos call", "[parser][builtins]") {
    REQUIRE(ast("x = cos(pi);") == "(program (assign x (cos pi)))");
}

TEST_CASE("Parser: nested call expression", "[parser][builtins]") {
    // sqrt(a + b)
    REQUIRE(ast("x = sqrt(a + b);") ==
            "(program (assign x (sqrt (+ a b))))");
}

// ── 9. convert() ────────────────────────────────────────────
TEST_CASE("Parser: convert expression", "[parser][convert]") {
    REQUIRE(ast("x = convert(d, metre);") ==
            "(program (assign x (convert d metre)))");
}

// ── 10. input() ─────────────────────────────────────────────
TEST_CASE("Parser: input expression with int bounds", "[parser][input]") {
    auto out = ast("x = input(0, 100);");
    REQUIRE(out.find("(input") != std::string::npos);
    REQUIRE(out.find("0.000000") != std::string::npos);
    REQUIRE(out.find("100.000000") != std::string::npos);
}

TEST_CASE("Parser: input expression with float bounds", "[parser][input]") {
    REQUIRE(no_errors("x = input(0.5, 9.5);"));
}

// ── 11. Assignment statements ────────────────────────────────
TEST_CASE("Parser: plain assignment", "[parser][assign]") {
    REQUIRE(ast("distance = 100;") ==
            "(program (assign distance (int 100)))");
}

TEST_CASE("Parser: assignment with unit annotation", "[parser][assign]") {
    REQUIRE(ast("distance = 100 metre;") ==
            "(program (assign distance (int 100) :unit metre))");
}

TEST_CASE("Parser: multiple assignments", "[parser][assign]") {
    auto prog = parse_prog("x = 1;\ny = 2;\nz = 3;");
    REQUIRE(prog.stmts.size() == 3);
}

// ── 12. Quantity-annotated declarations ─────────────────────
TEST_CASE("Parser: quantity-annotated declaration", "[parser][quantity]") {
    auto out = ast("R: resistance = input(10, 1000) ohm;");
    REQUIRE(out.find(":resistance") != std::string::npos);
    REQUIRE(out.find(":unit ohm") != std::string::npos);
}

TEST_CASE("Parser: mass annotation", "[parser][quantity]") {
    REQUIRE(no_errors("m: mass = input(1, 100) kilogram;"));
}

TEST_CASE("Parser: kelvin_temp annotation", "[parser][quantity]") {
    REQUIRE(no_errors("T: kelvin_temp = input(100, 500) kelvin;"));
}

TEST_CASE("Parser: elapsed_time annotation", "[parser][quantity]") {
    REQUIRE(no_errors("t: elapsed_time = input(0, 60) second;"));
}

TEST_CASE("Parser: speed_of_light annotation", "[parser][quantity]") {
    REQUIRE(no_errors("c: speed_of_light = 299792458 metre;"));
}

// ── 13. unit declarations ────────────────────────────────────
TEST_CASE("Parser: unit declaration with int scale", "[parser][unit_decl]") {
    REQUIRE(ast("unit kilometre = 1000 metre;") ==
            "(program (unit kilometre 1000.000000 metre))");
}

TEST_CASE("Parser: unit declaration with float scale", "[parser][unit_decl]") {
    REQUIRE(no_errors("unit minute = 60.0 second;"));
}

// ── 14. if / if-else ─────────────────────────────────────────
TEST_CASE("Parser: if without else", "[parser][if]") {
    auto out = ast("if (x > 0) { y = 1; }");
    REQUIRE(out.find("(if") != std::string::npos);
    REQUIRE(out.find("(> x (int 0))") != std::string::npos);
    REQUIRE(out.find("(assign y (int 1))") != std::string::npos);
}

TEST_CASE("Parser: if with else", "[parser][if]") {
    auto out = ast("if (x > 0) { y = 1; } else { y = 2; }");
    // Count occurrences of (block — expect two
    std::size_t cnt = 0, pos = 0;
    while ((pos = out.find("(block", pos)) != std::string::npos) { ++cnt; ++pos; }
    REQUIRE(cnt == 2);
}

TEST_CASE("Parser: nested if", "[parser][if]") {
    REQUIRE(no_errors("if (a) { if (b) { x = 1; } }"));
}

// ── 15. while ────────────────────────────────────────────────
TEST_CASE("Parser: while loop", "[parser][while]") {
    auto out = ast("while (i < 10) { i = i + 1; }");
    REQUIRE(out.find("(while") != std::string::npos);
    REQUIRE(out.find("(< i (int 10))") != std::string::npos);
}

// ── 16. print ────────────────────────────────────────────────
TEST_CASE("Parser: print statement", "[parser][print]") {
    REQUIRE(ast("print(x);") == "(program (print x))");
}

TEST_CASE("Parser: print expression", "[parser][print]") {
    REQUIRE(ast("print(a + b);") == "(program (print (+ a b)))");
}

// ── 17. Nested and mixed ─────────────────────────────────────
TEST_CASE("Parser: mixed statements", "[parser][mixed]") {
    const char* src =
        "unit km = 1000 metre;\n"
        "d = 12 km;\n"
        "t = 30;\n"
        "v = d / t;\n"
        "print(v);";
    auto prog = parse_prog(src);
    REQUIRE(prog.stmts.size() == 5);
    REQUIRE(no_errors(src));
}

TEST_CASE("Parser: while with print inside", "[parser][mixed]") {
    const char* src =
        "i = 0;\n"
        "while (i < 3) {\n"
        "    i = i + 1;\n"
        "    print(i);\n"
        "}";
    REQUIRE(no_errors(src));
}

// ── 18. Error recovery ───────────────────────────────────────
TEST_CASE("Parser: missing semicolon reports error", "[parser][errors]") {
    REQUIRE(has_errors("x = 42"));
}

TEST_CASE("Parser: bad quantity name reports error", "[parser][errors]") {
    REQUIRE(has_errors("x: notAQuantity = 1;"));
}

TEST_CASE("Parser: missing closing paren in if reports error", "[parser][errors]") {
    REQUIRE(has_errors("if (x > 0 { y = 1; }"));
}

TEST_CASE("Parser: parsing continues after error", "[parser][errors]") {
    // After the bad statement, 'z = 3;' should still be parsed
    SourceManager sm;
    sm.load_string("x = 42\nz = 3;"); // missing ; on first line
    Lexer lx(sm);
    Parser p(lx.tokenise(), sm);
    auto prog = p.parse();
    // Has errors (missing ;), but z=3 should still appear
    REQUIRE(p.has_errors());
    REQUIRE(!prog.stmts.empty());
}

TEST_CASE("Parser: input() with non-literal bound reports error", "[parser][errors]") {
    REQUIRE(has_errors("x = input(a, 100);"));
}

// ── 19. Acceptance snippets from spec Appendix A ─────────────
TEST_CASE("Parser: Appendix A.1 — velocity calculation", "[parser][acceptance]") {
    const char* src =
        "distance = 100 metre;\n"
        "elapsed = 10 second;\n"
        "velocity = distance / elapsed;\n"
        "acceleration = velocity / elapsed;\n"
        "print(acceleration);";
    REQUIRE(no_errors(src));
    auto prog = parse_prog(src);
    REQUIRE(prog.stmts.size() == 5);
}

TEST_CASE("Parser: Appendix A.4 — potential division by zero", "[parser][acceptance]") {
    const char* src =
        "x = input(0, 100);\n"
        "y = x - 50;\n"
        "result = 100 / y;";
    REQUIRE(no_errors(src));
    auto out = ast(src);
    REQUIRE(out.find("(/ (int 100) y)") != std::string::npos);
}

TEST_CASE("Parser: Appendix A.5 — guarded division", "[parser][acceptance]") {
    const char* src =
        "x = input(0, 100);\n"
        "y = x - 50;\n"
        "if (y != 0) {\n"
        "    result = 100 / y;\n"
        "    print(result);\n"
        "}";
    REQUIRE(no_errors(src));
    auto out = ast(src);
    REQUIRE(out.find("(!= y (int 0))") != std::string::npos);
}

TEST_CASE("Parser: Appendix A.6 — Ohm's law", "[parser][acceptance]") {
    const char* src =
        "V = input(0, 240) volt;\n"
        "R: resistance = input(10, 1000) ohm;\n"
        "I = V / R;\n"
        "print(I);";
    REQUIRE(no_errors(src));
    auto prog = parse_prog(src);
    REQUIRE(prog.stmts.size() == 4);
}

TEST_CASE("Parser: Appendix A.6 — pendulum g calculation", "[parser][acceptance]") {
    const char* src =
        "L = 0.85 metre;\n"
        "T = 1.85 second;\n"
        "g = 4 * pi * pi * L / (T * T);\n"
        "print(g);";
    REQUIRE(no_errors(src));
    auto out = ast(src);
    REQUIRE(out.find("pi") != std::string::npos);
}

TEST_CASE("Parser: unit conversion expression", "[parser][acceptance]") {
    const char* src =
        "unit kilometre = 1000 metre;\n"
        "distance = 2 kilometre;\n"
        "dm = convert(distance, metre);\n"
        "print(dm);";
    REQUIRE(no_errors(src));
    auto out = ast(src);
    REQUIRE(out.find("(convert distance metre)") != std::string::npos);
}
