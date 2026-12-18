// ============================================================
//  lexer.cpp  —  Phase 1
// ============================================================

#include "lexer.hpp"

#include <cassert>
#include <cctype>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <unordered_map>

namespace aura {

// ── Keyword table ───────────────────────────────────────────
// Built once; maps identifier text → TokenKind.
static const std::unordered_map<std::string, TokenKind> s_keywords = {
    {"if",              TokenKind::KwIf},
    {"else",            TokenKind::KwElse},
    {"while",           TokenKind::KwWhile},
    {"print",           TokenKind::KwPrint},
    {"unit",            TokenKind::KwUnit},
    {"fn",              TokenKind::KwFn},
    {"return",          TokenKind::KwReturn},
    {"arr",             TokenKind::KwArr},
    {"sqrt",            TokenKind::KwSqrt},
    {"sin",             TokenKind::KwSin},
    {"cos",             TokenKind::KwCos},
    {"convert",         TokenKind::KwConvert},
    {"input",           TokenKind::KwInput},
    {"pi",              TokenKind::KwPi},
    {"mass",            TokenKind::KwMass},
    {"resistance",      TokenKind::KwResistance},
    {"kelvin_temp",     TokenKind::KwKelvinTemp},
    {"speed_of_light",  TokenKind::KwSpeedOfLight},
    {"elapsed_time",    TokenKind::KwElapsedTime},
    {"true",            TokenKind::KwTrue},
    {"false",           TokenKind::KwFalse},
    {"struct",          TokenKind::KwStruct},
};

// ── token_kind_name (defined here, declared in token.hpp) ───
const char* token_kind_name(TokenKind k) noexcept {
    switch (k) {
    case TokenKind::IntLiteral:     return "IntLiteral";
    case TokenKind::FloatLiteral:   return "FloatLiteral";
    case TokenKind::Ident:          return "Ident";
    case TokenKind::KwIf:           return "if";
    case TokenKind::KwElse:         return "else";
    case TokenKind::KwWhile:        return "while";
    case TokenKind::KwPrint:        return "print";
    case TokenKind::KwUnit:         return "unit";
    case TokenKind::KwFn:           return "fn";
    case TokenKind::KwReturn:       return "return";
    case TokenKind::KwArr:          return "arr";
    case TokenKind::KwSqrt:         return "sqrt";
    case TokenKind::KwSin:          return "sin";
    case TokenKind::KwCos:          return "cos";
    case TokenKind::KwConvert:      return "convert";
    case TokenKind::KwInput:        return "input";
    case TokenKind::KwPi:           return "pi";
    case TokenKind::KwMass:         return "mass";
    case TokenKind::KwResistance:   return "resistance";
    case TokenKind::KwKelvinTemp:   return "kelvin_temp";
    case TokenKind::KwSpeedOfLight: return "speed_of_light";
    case TokenKind::KwElapsedTime:  return "elapsed_time";
    case TokenKind::KwTrue:         return "true";
    case TokenKind::KwFalse:        return "false";
    case TokenKind::KwStruct:       return "struct";
    case TokenKind::Plus:           return "+";
    case TokenKind::Minus:          return "-";
    case TokenKind::Star:           return "*";
    case TokenKind::Slash:          return "/";
    case TokenKind::Caret:          return "^";
    case TokenKind::StarStar:       return "**";
    case TokenKind::Bang:           return "!";
    case TokenKind::EqEq:           return "==";
    case TokenKind::BangEq:         return "!=";
    case TokenKind::Lt:             return "<";
    case TokenKind::LtEq:           return "<=";
    case TokenKind::Gt:             return ">";
    case TokenKind::GtEq:           return ">=";
    case TokenKind::AmpAmp:         return "&&";
    case TokenKind::PipePipe:       return "||";
    case TokenKind::Eq:             return "=";
    case TokenKind::Semicolon:      return ";";
    case TokenKind::Colon:          return ":";
    case TokenKind::Comma:          return ",";
    case TokenKind::Dot:            return ".";
    case TokenKind::LParen:         return "(";
    case TokenKind::RParen:         return ")";
    case TokenKind::LBrace:         return "{";
    case TokenKind::RBrace:         return "}";
    case TokenKind::LBracket:       return "[";
    case TokenKind::RBracket:       return "]";
    case TokenKind::Eof:            return "EOF";
    case TokenKind::Error:          return "Error";
    }
    return "?";
}

// ── Lexer constructor ────────────────────────────────────────
Lexer::Lexer(const SourceManager& sm)
    : m_sm(sm), m_src(sm.source()), m_pos(0) {}

// ── peek ────────────────────────────────────────────────────
char Lexer::peek(int ahead) const {
    std::uint32_t idx = m_pos + static_cast<std::uint32_t>(ahead);
    if (idx >= m_src.size()) return '\0';
    return m_src[idx];
}

// ── advance ─────────────────────────────────────────────────
char Lexer::advance() {
    return m_src[m_pos++];
}

// ── match ───────────────────────────────────────────────────
bool Lexer::match(char expected) {
    if (at_end() || m_src[m_pos] != expected) return false;
    ++m_pos;
    return true;
}

// ── loc_at ──────────────────────────────────────────────────
SourceLocation Lexer::loc_at(std::uint32_t offset, std::uint32_t len) const {
    SourceLocation sl = m_sm.locate(offset);
    sl.length = len;
    return sl;
}

// ── skip_trivia ─────────────────────────────────────────────
// Skip whitespace and // line comments.
void Lexer::skip_trivia() {
    while (!at_end()) {
        char c = peek();
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            advance();
        } else if (c == '/' && peek(1) == '/') {
            // Line comment: consume until newline or EOF
            while (!at_end() && peek() != '\n') advance();
        } else {
            break;
        }
    }
}

// ── scan_number ─────────────────────────────────────────────
// Called when peek() is a digit.
// Grammar (§grammar.ebnf):
//   INT_LITERAL   ::= DIGIT { DIGIT }
//   FLOAT_LITERAL ::= DIGIT { DIGIT } "." DIGIT { DIGIT }
//                     [ ("e"|"E") ["+"|"-"] DIGIT { DIGIT } ]
Token Lexer::scan_number(std::uint32_t start) {
    // Consume integer part
    while (!at_end() && std::isdigit(static_cast<unsigned char>(peek()))) advance();

    bool is_float = false;

    // Check for decimal point followed by at least one digit
    if (!at_end() && peek() == '.' && std::isdigit(static_cast<unsigned char>(peek(1)))) {
        is_float = true;
        advance(); // consume '.'
        while (!at_end() && std::isdigit(static_cast<unsigned char>(peek()))) advance();
    }

    // Optional exponent
    if (!at_end() && (peek() == 'e' || peek() == 'E')) {
        is_float = true;
        advance(); // consume 'e'/'E'
        if (!at_end() && (peek() == '+' || peek() == '-')) advance();
        if (at_end() || !std::isdigit(static_cast<unsigned char>(peek()))) {
            // Malformed exponent — emit error token for the whole span
            std::uint32_t len = m_pos - start;
            std::string lex(m_src.substr(start, len));
            return Token{TokenKind::Error,
                         loc_at(start, len),
                         std::move(lex), {}};
        }
        while (!at_end() && std::isdigit(static_cast<unsigned char>(peek()))) advance();
    }

    std::uint32_t len = m_pos - start;
    std::string lex(m_src.substr(start, len));

    if (is_float) {
        double val = std::stod(lex);
        return Token::make_float(loc_at(start, len), lex, val);
    } else {
        // Parse as int64 to detect overflow later; store as int64_t
        // (the semantic pass converts to int32 and warns on overflow)
        std::int64_t val = std::stoll(lex);
        return Token::make_int(loc_at(start, len), lex, val);
    }
}

// ── scan_ident_or_keyword ────────────────────────────────────
// Called when peek() is a letter or '_'.
Token Lexer::scan_ident_or_keyword(std::uint32_t start) {
    while (!at_end()) {
        char c = peek();
        if (std::isalpha(static_cast<unsigned char>(c)) ||
            std::isdigit(static_cast<unsigned char>(c)) ||
            c == '_') {
            advance();
        } else {
            break;
        }
    }

    std::uint32_t len = m_pos - start;
    std::string lex(m_src.substr(start, len));

    auto it = s_keywords.find(lex);
    TokenKind kind = (it != s_keywords.end()) ? it->second : TokenKind::Ident;

    return Token::make(kind, loc_at(start, len), std::move(lex));
}

// ── scan_operator_or_punct ──────────────────────────────────
// Called for every character that isn't a digit, letter, or '_'.
Token Lexer::scan_operator_or_punct(std::uint32_t start) {
    char c = advance(); // consume the leading character

    switch (c) {
    case '+': return Token::make(TokenKind::Plus,      loc_at(start, 1), "+");
    case '-': return Token::make(TokenKind::Minus,     loc_at(start, 1), "-");
    case '/': return Token::make(TokenKind::Slash,     loc_at(start, 1), "/");
    case '^': return Token::make(TokenKind::Caret,     loc_at(start, 1), "^");
    case ';': return Token::make(TokenKind::Semicolon, loc_at(start, 1), ";");
    case ':': return Token::make(TokenKind::Colon,     loc_at(start, 1), ":");
    case ',': return Token::make(TokenKind::Comma,     loc_at(start, 1), ",");
    case '.': return Token::make(TokenKind::Dot,       loc_at(start, 1), ".");
    case '(': return Token::make(TokenKind::LParen,    loc_at(start, 1), "(");
    case ')': return Token::make(TokenKind::RParen,    loc_at(start, 1), ")");
    case '{': return Token::make(TokenKind::LBrace,    loc_at(start, 1), "{");
    case '}': return Token::make(TokenKind::RBrace,    loc_at(start, 1), "}");
    case '[': return Token::make(TokenKind::LBracket,  loc_at(start, 1), "[");
    case ']': return Token::make(TokenKind::RBracket,  loc_at(start, 1), "]");

    case '*':
        if (match('*')) return Token::make(TokenKind::StarStar, loc_at(start, 2), "**");
        return Token::make(TokenKind::Star, loc_at(start, 1), "*");

    case '!':
        if (match('=')) return Token::make(TokenKind::BangEq, loc_at(start, 2), "!=");
        return Token::make(TokenKind::Bang, loc_at(start, 1), "!");

    case '=':
        if (match('=')) return Token::make(TokenKind::EqEq, loc_at(start, 2), "==");
        return Token::make(TokenKind::Eq, loc_at(start, 1), "=");

    case '<':
        if (match('=')) return Token::make(TokenKind::LtEq, loc_at(start, 2), "<=");
        return Token::make(TokenKind::Lt, loc_at(start, 1), "<");

    case '>':
        if (match('=')) return Token::make(TokenKind::GtEq, loc_at(start, 2), ">=");
        return Token::make(TokenKind::Gt, loc_at(start, 1), ">");

    case '&':
        if (match('&')) return Token::make(TokenKind::AmpAmp, loc_at(start, 2), "&&");
        // Single '&' is not valid in PHYSIX — emit error token
        return Token{TokenKind::Error, loc_at(start, 1), "&", {}};

    case '|':
        if (match('|')) return Token::make(TokenKind::PipePipe, loc_at(start, 2), "||");
        return Token{TokenKind::Error, loc_at(start, 1), "|", {}};

    default: {
        // Unrecognised character
        std::string lex(1, c);
        return Token{TokenKind::Error, loc_at(start, 1), std::move(lex), {}};
    }
    }
}

// ── tokenise ────────────────────────────────────────────────
std::vector<Token> Lexer::tokenise() {
    std::vector<Token> tokens;
    m_pos = 0;

    while (true) {
        skip_trivia();

        if (at_end()) {
            tokens.push_back(Token::make_eof(loc_at(m_pos, 0)));
            break;
        }

        std::uint32_t start = m_pos;
        char c = peek();

        Token tok = [&]() -> Token {
            if (std::isdigit(static_cast<unsigned char>(c)))
                return scan_number(start);
            if (std::isalpha(static_cast<unsigned char>(c)) || c == '_')
                return scan_ident_or_keyword(start);
            return scan_operator_or_punct(start);
        }();

        tokens.push_back(std::move(tok));
    }

    return tokens;
}

} // namespace aura
