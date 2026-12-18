// ============================================================
//  tests/test_lexer.cpp  —  Phase 1 Catch2 tests
//
//  Coverage:
//    1.  SourceManager: load_string, locate (line/col mapping)
//    2.  Literals: int, float, float with exponent
//    3.  Keywords: every reserved word emits the correct TokenKind
//    4.  Identifiers: plain idents, idents with digits/underscores
//    5.  Operators & punctuation: single and multi-char
//    6.  Whitespace and line comments are discarded
//    7.  Error tokens: unrecognised characters, bad exponent
//    8.  Multi-line source: correct line/col spans
//    9.  Acceptance snippets from Appendix A of the spec
// ============================================================

#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "source_manager.hpp"
#include "lexer.hpp"
#include "token.hpp"

using namespace aura;

// ── Helpers ─────────────────────────────────────────────────
static std::vector<Token> lex(const std::string& src) {
    SourceManager sm;
    sm.load_string(src);
    Lexer lx(sm);
    return lx.tokenise();
}

// Return every token kind (excluding final EOF)
static std::vector<TokenKind> kinds(const std::string& src) {
    auto toks = lex(src);
    std::vector<TokenKind> ks;
    for (auto& t : toks)
        if (t.kind != TokenKind::Eof) ks.push_back(t.kind);
    return ks;
}

// ── 1. SourceManager ────────────────────────────────────────
TEST_CASE("SourceManager: load_string and locate", "[source_manager]") {
    SourceManager sm;
    sm.load_string("ab\ncd\nef");

    // offset 0 → line 1, col 1
    auto loc0 = sm.locate(0);
    REQUIRE(loc0.line == 1);
    REQUIRE(loc0.col  == 1);

    // offset 1 → line 1, col 2
    auto loc1 = sm.locate(1);
    REQUIRE(loc1.line == 1);
    REQUIRE(loc1.col  == 2);

    // offset 3 → line 2, col 1  (after the '\n' at offset 2)
    auto loc3 = sm.locate(3);
    REQUIRE(loc3.line == 2);
    REQUIRE(loc3.col  == 1);

    // offset 4 → line 2, col 2
    auto loc4 = sm.locate(4);
    REQUIRE(loc4.line == 2);
    REQUIRE(loc4.col  == 2);

    // offset 6 → line 3, col 1
    auto loc6 = sm.locate(6);
    REQUIRE(loc6.line == 3);
    REQUIRE(loc6.col  == 1);
}

TEST_CASE("SourceManager: single-line source locate", "[source_manager]") {
    SourceManager sm;
    sm.load_string("hello world");
    auto loc5 = sm.locate(5);
    REQUIRE(loc5.line == 1);
    REQUIRE(loc5.col  == 6);
}

TEST_CASE("SourceManager: empty source is loaded", "[source_manager]") {
    SourceManager sm;
    sm.load_string("");
    REQUIRE(sm.is_loaded());
}

TEST_CASE("SourceManager: text_of returns correct slice", "[source_manager]") {
    SourceManager sm;
    sm.load_string("distance = 12 metre;");
    SourceLocation loc;
    loc.offset = 11;
    loc.length = 2;
    REQUIRE(sm.text_of(loc) == "12");
}

// ── 2. Literals ─────────────────────────────────────────────
TEST_CASE("Lexer: integer literal", "[lexer][literals]") {
    auto toks = lex("42");
    REQUIRE(toks.size() == 2); // IntLiteral + EOF
    REQUIRE(toks[0].kind == TokenKind::IntLiteral);
    REQUIRE(toks[0].lexeme == "42");
    REQUIRE(std::get<std::int64_t>(toks[0].value) == 42);
}

TEST_CASE("Lexer: zero literal", "[lexer][literals]") {
    auto toks = lex("0");
    REQUIRE(toks[0].kind == TokenKind::IntLiteral);
    REQUIRE(std::get<std::int64_t>(toks[0].value) == 0);
}

TEST_CASE("Lexer: float literal", "[lexer][literals]") {
    auto toks = lex("3.14");
    REQUIRE(toks[0].kind == TokenKind::FloatLiteral);
    REQUIRE(toks[0].lexeme == "3.14");
    REQUIRE(std::get<double>(toks[0].value) == Catch::Approx(3.14));
}

TEST_CASE("Lexer: float with positive exponent", "[lexer][literals]") {
    auto toks = lex("1.0e3");
    REQUIRE(toks[0].kind == TokenKind::FloatLiteral);
    REQUIRE(std::get<double>(toks[0].value) == Catch::Approx(1000.0));
}

TEST_CASE("Lexer: float with negative exponent", "[lexer][literals]") {
    auto toks = lex("2.5e-2");
    REQUIRE(toks[0].kind == TokenKind::FloatLiteral);
    REQUIRE(std::get<double>(toks[0].value) == Catch::Approx(0.025));
}

TEST_CASE("Lexer: float with capital E exponent", "[lexer][literals]") {
    auto toks = lex("1.0E+6");
    REQUIRE(toks[0].kind == TokenKind::FloatLiteral);
    REQUIRE(std::get<double>(toks[0].value) == Catch::Approx(1.0e6));
}

TEST_CASE("Lexer: integer not followed by dot digit stays int", "[lexer][literals]") {
    // "12 ." — integer followed by a space and then a dot accessor token
    // Since '.' is now a valid Dot token (struct field access), expect Dot not Error.
    auto toks = lex("12 .");
    REQUIRE(toks[0].kind == TokenKind::IntLiteral);
    REQUIRE(toks[1].kind == TokenKind::Dot);
}

// ── 3. Keywords ─────────────────────────────────────────────
TEST_CASE("Lexer: all keywords recognised", "[lexer][keywords]") {
    using K = TokenKind;
    std::vector<std::pair<std::string, K>> cases = {
        {"if",             K::KwIf},
        {"else",           K::KwElse},
        {"while",          K::KwWhile},
        {"print",          K::KwPrint},
        {"unit",           K::KwUnit},
        {"fn",             K::KwFn},
        {"sqrt",           K::KwSqrt},
        {"sin",            K::KwSin},
        {"cos",            K::KwCos},
        {"convert",        K::KwConvert},
        {"input",          K::KwInput},
        {"pi",             K::KwPi},
        {"mass",           K::KwMass},
        {"resistance",     K::KwResistance},
        {"kelvin_temp",    K::KwKelvinTemp},
        {"speed_of_light", K::KwSpeedOfLight},
        {"elapsed_time",   K::KwElapsedTime},
        {"true",           K::KwTrue},
        {"false",          K::KwFalse},
        {"struct",         K::KwStruct},
    };

    for (auto& [text, expected_kind] : cases) {
        INFO("keyword: " << text);
        auto toks = lex(text);
        REQUIRE(toks[0].kind == expected_kind);
        REQUIRE(toks[0].lexeme == text);
    }
}

// ── 4. Identifiers ──────────────────────────────────────────
TEST_CASE("Lexer: simple identifier", "[lexer][ident]") {
    auto toks = lex("distance");
    REQUIRE(toks[0].kind == TokenKind::Ident);
    REQUIRE(toks[0].lexeme == "distance");
}

TEST_CASE("Lexer: identifier with digits and underscore", "[lexer][ident]") {
    auto toks = lex("v_max2");
    REQUIRE(toks[0].kind == TokenKind::Ident);
    REQUIRE(toks[0].lexeme == "v_max2");
}

TEST_CASE("Lexer: underscore-only identifier", "[lexer][ident]") {
    auto toks = lex("_tmp");
    REQUIRE(toks[0].kind == TokenKind::Ident);
    REQUIRE(toks[0].lexeme == "_tmp");
}

TEST_CASE("Lexer: keyword prefix is not an identifier", "[lexer][ident]") {
    // "ifx" is a plain identifier, not the keyword 'if'
    auto toks = lex("ifx");
    REQUIRE(toks[0].kind == TokenKind::Ident);
    REQUIRE(toks[0].lexeme == "ifx");
}

// ── 5. Operators & Punctuation ──────────────────────────────
TEST_CASE("Lexer: single-character operators", "[lexer][operators]") {
    using K = TokenKind;
    std::vector<std::pair<std::string, K>> cases = {
        {"+", K::Plus}, {"-", K::Minus}, {"*", K::Star},  {"/", K::Slash},
        {"^", K::Caret},{"!", K::Bang},  {"=", K::Eq},    {";", K::Semicolon},
        {":", K::Colon},{",", K::Comma}, {"(", K::LParen}, {")", K::RParen},
        {"{", K::LBrace},{"}", K::RBrace},{"<", K::Lt},   {">", K::Gt},
    };
    for (auto& [text, expected] : cases) {
        INFO("op: " << text);
        REQUIRE(lex(text)[0].kind == expected);
    }
}

TEST_CASE("Lexer: multi-character operators", "[lexer][operators]") {
    using K = TokenKind;
    std::vector<std::pair<std::string, K>> cases = {
        {"**", K::StarStar}, {"!=", K::BangEq}, {"==", K::EqEq},
        {"<=", K::LtEq},     {">=", K::GtEq},   {"&&", K::AmpAmp},
        {"||", K::PipePipe},
    };
    for (auto& [text, expected] : cases) {
        INFO("op: " << text);
        REQUIRE(lex(text)[0].kind == expected);
    }
}

TEST_CASE("Lexer: = is not == unless followed by =", "[lexer][operators]") {
    auto toks = lex("= ==");
    REQUIRE(toks[0].kind == TokenKind::Eq);
    REQUIRE(toks[1].kind == TokenKind::EqEq);
}

TEST_CASE("Lexer: ! is not != unless followed by =", "[lexer][operators]") {
    auto toks = lex("! !=");
    REQUIRE(toks[0].kind == TokenKind::Bang);
    REQUIRE(toks[1].kind == TokenKind::BangEq);
}

TEST_CASE("Lexer: * vs ** disambiguation", "[lexer][operators]") {
    auto toks = lex("* **");
    REQUIRE(toks[0].kind == TokenKind::Star);
    REQUIRE(toks[1].kind == TokenKind::StarStar);
}

// ── 6. Trivia (whitespace + comments) ───────────────────────
TEST_CASE("Lexer: whitespace is discarded", "[lexer][trivia]") {
    auto toks = lex("  \t  42  \n  ");
    REQUIRE(toks[0].kind == TokenKind::IntLiteral);
    REQUIRE(toks[1].kind == TokenKind::Eof);
}

TEST_CASE("Lexer: line comment is discarded", "[lexer][trivia]") {
    auto toks = lex("// this is a comment\n42");
    REQUIRE(toks[0].kind == TokenKind::IntLiteral);
    REQUIRE(toks[0].lexeme == "42");
}

TEST_CASE("Lexer: comment at end of line, then more tokens", "[lexer][trivia]") {
    auto k = kinds("x = 1; // assign\ny = 2;");
    // Expected: Ident = IntLiteral ; Ident = IntLiteral ;  → 8 tokens
    REQUIRE(k.size() == 8);
    REQUIRE(k[0] == TokenKind::Ident);
    REQUIRE(k[1] == TokenKind::Eq);
    REQUIRE(k[2] == TokenKind::IntLiteral);
    REQUIRE(k[3] == TokenKind::Semicolon);
    REQUIRE(k[4] == TokenKind::Ident);
}

TEST_CASE("Lexer: empty source produces only EOF", "[lexer][trivia]") {
    auto toks = lex("");
    REQUIRE(toks.size() == 1);
    REQUIRE(toks[0].kind == TokenKind::Eof);
}

TEST_CASE("Lexer: only whitespace produces only EOF", "[lexer][trivia]") {
    auto toks = lex("   \n\t  ");
    REQUIRE(toks.size() == 1);
    REQUIRE(toks[0].kind == TokenKind::Eof);
}

// ── 7. Error tokens ─────────────────────────────────────────
TEST_CASE("Lexer: unrecognised character produces Error token", "[lexer][errors]") {
    auto toks = lex("@");
    REQUIRE(toks[0].kind == TokenKind::Error);
    REQUIRE(toks[0].lexeme == "@");
}

TEST_CASE("Lexer: single & is an Error token", "[lexer][errors]") {
    auto toks = lex("&");
    REQUIRE(toks[0].kind == TokenKind::Error);
}

TEST_CASE("Lexer: single | is an Error token", "[lexer][errors]") {
    auto toks = lex("|");
    REQUIRE(toks[0].kind == TokenKind::Error);
}

TEST_CASE("Lexer: bad exponent produces Error token", "[lexer][errors]") {
    // "1.0e" with no digits after 'e'
    auto toks = lex("1.0e");
    REQUIRE(toks[0].kind == TokenKind::Error);
}

TEST_CASE("Lexer: lexing continues after Error token", "[lexer][errors]") {
    auto toks = lex("@ 42");
    REQUIRE(toks[0].kind == TokenKind::Error);
    REQUIRE(toks[1].kind == TokenKind::IntLiteral);
    REQUIRE(toks[2].kind == TokenKind::Eof);
}

// ── 8. Multi-line source: line/col spans ────────────────────
TEST_CASE("Lexer: token locations on multiple lines", "[lexer][locations]") {
    // Line 1: "x = 1;\n"  (7 chars including newline)
    // Line 2: "y = 2;\n"
    auto toks = lex("x = 1;\ny = 2;");
    // toks[0] = Ident 'x'  → line 1, col 1
    REQUIRE(toks[0].loc.line == 1);
    REQUIRE(toks[0].loc.col  == 1);
    // toks[4] = Ident 'y'  → line 2, col 1
    REQUIRE(toks[4].loc.line == 2);
    REQUIRE(toks[4].loc.col  == 1);
}

TEST_CASE("Lexer: token length is set correctly", "[lexer][locations]") {
    auto toks = lex("distance");
    REQUIRE(toks[0].loc.length == 8);
}

TEST_CASE("Lexer: multi-char operator length", "[lexer][locations]") {
    auto toks = lex("<=");
    REQUIRE(toks[0].loc.length == 2);
}

// ── 9. Acceptance snippets from spec Appendix A ─────────────
TEST_CASE("Lexer: Appendix A.1 — velocity calculation", "[lexer][acceptance]") {
    const char* src =
        "distance = 100 metre;\n"
        "elapsed = 10 second;\n"
        "velocity = distance / elapsed;\n";

    auto k = kinds(src);
    // distance = 100 metre ;
    // elapsed = 10 second ;
    // velocity = distance / elapsed ;
    REQUIRE(k[0]  == TokenKind::Ident);        // distance
    REQUIRE(k[1]  == TokenKind::Eq);
    REQUIRE(k[2]  == TokenKind::IntLiteral);   // 100
    REQUIRE(k[3]  == TokenKind::Ident);        // metre
    REQUIRE(k[4]  == TokenKind::Semicolon);
    REQUIRE(k[5]  == TokenKind::Ident);        // elapsed
    REQUIRE(k[6]  == TokenKind::Eq);
    REQUIRE(k[7]  == TokenKind::IntLiteral);   // 10
    REQUIRE(k[8]  == TokenKind::Ident);        // second
    REQUIRE(k[9]  == TokenKind::Semicolon);
    REQUIRE(k[10] == TokenKind::Ident);        // velocity
    REQUIRE(k[11] == TokenKind::Eq);
    REQUIRE(k[12] == TokenKind::Ident);        // distance
    REQUIRE(k[13] == TokenKind::Slash);
    REQUIRE(k[14] == TokenKind::Ident);        // elapsed
    REQUIRE(k[15] == TokenKind::Semicolon);
}

TEST_CASE("Lexer: Appendix A.4 — input and division", "[lexer][acceptance]") {
    const char* src = "x = input(0, 100);\ny = x - 50;\nresult = 100 / y;";
    auto k = kinds(src);
    // x = input ( 0 , 100 ) ; y = x - 50 ; result = 100 / y ;
    REQUIRE(k[0]  == TokenKind::Ident);        // x
    REQUIRE(k[1]  == TokenKind::Eq);
    REQUIRE(k[2]  == TokenKind::KwInput);      // input (keyword)
    REQUIRE(k[3]  == TokenKind::LParen);
    REQUIRE(k[4]  == TokenKind::IntLiteral);   // 0
    REQUIRE(k[5]  == TokenKind::Comma);
    REQUIRE(k[6]  == TokenKind::IntLiteral);   // 100
    REQUIRE(k[7]  == TokenKind::RParen);
    REQUIRE(k[8]  == TokenKind::Semicolon);
}

TEST_CASE("Lexer: Appendix A.5 — guarded division with != 0", "[lexer][acceptance]") {
    const char* src =
        "if (y != 0) {\n"
        "    result = 100 / y;\n"
        "}";
    auto k = kinds(src);
    REQUIRE(k[0] == TokenKind::KwIf);
    REQUIRE(k[1] == TokenKind::LParen);
    REQUIRE(k[2] == TokenKind::Ident);         // y
    REQUIRE(k[3] == TokenKind::BangEq);        // !=
    REQUIRE(k[4] == TokenKind::IntLiteral);    // 0
    REQUIRE(k[5] == TokenKind::RParen);
    REQUIRE(k[6] == TokenKind::LBrace);
}

TEST_CASE("Lexer: unit declaration", "[lexer][acceptance]") {
    auto k = kinds("unit kilometre = 1000 metre;");
    REQUIRE(k[0] == TokenKind::KwUnit);
    REQUIRE(k[1] == TokenKind::Ident);         // kilometre
    REQUIRE(k[2] == TokenKind::Eq);
    REQUIRE(k[3] == TokenKind::IntLiteral);    // 1000
    REQUIRE(k[4] == TokenKind::Ident);         // metre
    REQUIRE(k[5] == TokenKind::Semicolon);
}

TEST_CASE("Lexer: quantity-annotated variable declaration", "[lexer][acceptance]") {
    auto k = kinds("R: resistance = input(10, 1000) ohm;");
    REQUIRE(k[0] == TokenKind::Ident);          // R
    REQUIRE(k[1] == TokenKind::Colon);
    REQUIRE(k[2] == TokenKind::KwResistance);   // resistance (keyword)
    REQUIRE(k[3] == TokenKind::Eq);
    REQUIRE(k[4] == TokenKind::KwInput);
    REQUIRE(k[5] == TokenKind::LParen);
    REQUIRE(k[6] == TokenKind::IntLiteral);     // 10
    REQUIRE(k[7] == TokenKind::Comma);
    REQUIRE(k[8] == TokenKind::IntLiteral);     // 1000
    REQUIRE(k[9] == TokenKind::RParen);
    REQUIRE(k[10] == TokenKind::Ident);         // ohm
    REQUIRE(k[11] == TokenKind::Semicolon);
}

TEST_CASE("Lexer: Appendix A.6 — Ohm's law snippet", "[lexer][acceptance]") {
    const char* src =
        "V = input(0, 240) volt;\n"
        "R: resistance = input(10, 1000) ohm;\n"
        "I = V / R;\n"
        "print(I);";
    auto k = kinds(src);

    // V = input ( 0 , 240 ) volt ;
    REQUIRE(k[0]  == TokenKind::Ident);         // V
    REQUIRE(k[2]  == TokenKind::KwInput);
    REQUIRE(k[8]  == TokenKind::Ident);         // volt
    REQUIRE(k[9]  == TokenKind::Semicolon);

    // R : resistance = input ( 10 , 1000 ) ohm ;
    REQUIRE(k[10] == TokenKind::Ident);         // R
    REQUIRE(k[11] == TokenKind::Colon);
    REQUIRE(k[12] == TokenKind::KwResistance);

    // I = V / R ;
    std::size_t i_start = 22;
    REQUIRE(k[i_start + 0] == TokenKind::Ident);    // I
    REQUIRE(k[i_start + 1] == TokenKind::Eq);
    REQUIRE(k[i_start + 2] == TokenKind::Ident);    // V
    REQUIRE(k[i_start + 3] == TokenKind::Slash);
    REQUIRE(k[i_start + 4] == TokenKind::Ident);    // R
    REQUIRE(k[i_start + 5] == TokenKind::Semicolon);

    // print ( I ) ;
    REQUIRE(k[i_start + 6] == TokenKind::KwPrint);
}
