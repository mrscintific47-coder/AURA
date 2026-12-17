#pragma once
// ============================================================
//  lexer.hpp  —  Phase 1: Lexer
//
//  Consumes the source string from a SourceManager and
//  produces a flat vector of Tokens.  The lexer is
//  single-pass: it materialises all tokens eagerly so that
//  the parser (Phase 2) can peek/backtrack freely.
//
//  Errors: unrecognised characters produce a Token with
//  kind == TokenKind::Error; they do NOT throw.  The caller
//  (aura check) collects all error tokens and reports them.
// ============================================================

#include "source_manager.hpp"
#include "token.hpp"
#include <vector>
#include <string>

namespace aura {

class Lexer {
public:
    explicit Lexer(const SourceManager& sm);

    // Tokenise the full source and return all tokens
    // (always ends with a TokenKind::Eof sentinel).
    std::vector<Token> tokenise();

private:
    const SourceManager& m_sm;
    std::string_view     m_src;   // alias into SourceManager's buffer
    std::uint32_t        m_pos;   // current byte position in m_src

    // ── Low-level character helpers ──────────────────
    bool   at_end()          const { return m_pos >= m_src.size(); }
    char   peek(int ahead=0) const;
    char   advance();
    bool   match(char expected);

    // ── Location helpers ─────────────────────────────
    SourceLocation loc_at(std::uint32_t offset, std::uint32_t len) const;

    // ── Skip whitespace and line comments ────────────
    void skip_trivia();

    // ── Scan individual token kinds ──────────────────
    Token scan_number(std::uint32_t start);
    Token scan_ident_or_keyword(std::uint32_t start);
    Token scan_operator_or_punct(std::uint32_t start);
};

} // namespace aura
