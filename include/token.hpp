#pragma once
// ============================================================
//  token.hpp  —  Phase 1: Token definitions
//
//  Every token the Lexer produces is a Token value.
//  TokenKind is an enum class so comparisons are always
//  explicit and unambiguous.
// ============================================================

#include "source_manager.hpp"
#include <string>
#include <variant>

namespace aura {

// ── TokenKind ───────────────────────────────────────────────
enum class TokenKind {
    // ── Literals ──────────────────────────────────────
    IntLiteral,     // 42
    FloatLiteral,   // 3.14, 1.0e-3

    // ── Identifier ────────────────────────────────────
    Ident,          // any non-keyword identifier

    // ── Keywords ──────────────────────────────────────
    // Control flow
    KwIf,           // if
    KwElse,         // else
    KwWhile,        // while

    // Statement keywords
    KwPrint,        // print
    KwUnit,         // unit
    KwFn,           // fn
    KwReturn,       // return
    KwArr,          // arr

    // Built-in functions
    KwSqrt,         // sqrt
    KwSin,          // sin
    KwCos,          // cos
    KwConvert,      // convert
    KwInput,        // input

    // Constant
    KwPi,           // pi

    // Quantity names (§6.4)
    KwMass,             // mass
    KwResistance,       // resistance
    KwKelvinTemp,       // kelvin_temp
    KwSpeedOfLight,     // speed_of_light
    KwElapsedTime,      // elapsed_time

    // Reserved for future boolean literals
    KwTrue,         // true  (reserved)
    KwFalse,        // false (reserved)

    // Struct type declaration
    KwStruct,       // struct

    // ── Operators ─────────────────────────────────────
    Plus,           // +
    Minus,          // -
    Star,           // *
    Slash,          // /
    Caret,          // ^
    StarStar,       // **
    Bang,           // !

    // Comparison
    EqEq,           // ==
    BangEq,         // !=
    Lt,             // <
    LtEq,           // <=
    Gt,             // >
    GtEq,           // >=

    // Logical
    AmpAmp,         // &&
    PipePipe,       // ||

    // ── Punctuation ───────────────────────────────────
    Eq,             // =
    Semicolon,      // ;
    Colon,          // :
    Comma,          // ,
    Dot,            // .
    LParen,         // (
    RParen,         // )
    LBrace,         // {
    RBrace,         // }
    LBracket,       // [
    RBracket,       // ]

    // ── Special ───────────────────────────────────────
    Eof,            // end of input
    Error,          // unrecognised character (carries the char in lexeme)
};

// ── Token ───────────────────────────────────────────────────
struct Token {
    TokenKind      kind;
    SourceLocation loc;    // position in source (line/col filled in)
    std::string    lexeme; // raw text of the token

    // Convenience: numeric value already parsed
    // (valid only for IntLiteral / FloatLiteral)
    std::variant<std::monostate, std::int64_t, double> value;

    // Factory helpers
    static Token make(TokenKind k, SourceLocation loc, std::string lexeme) {
        return Token{k, loc, std::move(lexeme), {}};
    }
    static Token make_int(SourceLocation loc, std::string lexeme, std::int64_t v) {
        return Token{TokenKind::IntLiteral, loc, std::move(lexeme), v};
    }
    static Token make_float(SourceLocation loc, std::string lexeme, double v) {
        return Token{TokenKind::FloatLiteral, loc, std::move(lexeme), v};
    }
    static Token make_eof(SourceLocation loc) {
        return Token{TokenKind::Eof, loc, "", {}};
    }
};

// ── Helper: human-readable kind name (for diagnostics / tests) ──
const char* token_kind_name(TokenKind k) noexcept;

} // namespace aura
