#pragma once
// ============================================================
//  parser.hpp  —  Phase 2: Recursive-descent + Pratt parser
//
//  Input:  flat token vector from Lexer
//  Output: ProgramNode (owned AST)
//
//  Error strategy: on a syntax error the parser emits a
//  ParseError into an error list and attempts to synchronise
//  to the next statement boundary (';' or '}') so that it
//  can report multiple errors in one pass.
// ============================================================

#include "ast.hpp"
#include "source_manager.hpp"
#include "token.hpp"

#include <string>
#include <vector>

namespace aura {

// ── ParseError ──────────────────────────────────────────────
struct ParseError {
    SourceLocation loc;
    std::string    message;
};

// ── Parser ──────────────────────────────────────────────────
class Parser {
public:
    Parser(std::vector<Token> tokens, const SourceManager& sm);

    // Parse the full program.
    // Check has_errors() afterwards.
    ProgramNode parse();

    bool                           has_errors() const { return !m_errors.empty(); }
    const std::vector<ParseError>& errors()     const { return m_errors; }

private:
    std::vector<Token>  m_tokens;
    std::size_t         m_pos;
    const SourceManager& m_sm;
    std::vector<ParseError> m_errors;

    // ── Token stream helpers ──────────────────────────
    const Token& peek(int ahead = 0) const;
    const Token& advance();
    bool         check(TokenKind k)  const;
    bool         match(TokenKind k);
    const Token& expect(TokenKind k, const char* msg);
    bool         at_end()            const;

    void error(const Token& tok, const std::string& msg);
    void synchronise(); // skip to next statement boundary

    // ── Statement parsers ─────────────────────────────
    std::optional<Stmt> parse_statement();
    std::unique_ptr<UnitDeclNode>    parse_unit_decl();
    std::unique_ptr<AssignNode>      parse_assign(std::string lhs_name,
                                                  SourceLocation lhs_loc,
                                                  std::optional<TokenKind> quantity);
    std::unique_ptr<IfNode>          parse_if();
    std::unique_ptr<WhileNode>       parse_while();
    std::unique_ptr<PrintNode>       parse_print();
    BlockNode                        parse_block();
    // Phase 7
    std::unique_ptr<FnDeclNode>      parse_fn_decl();
    std::unique_ptr<ReturnNode>      parse_return_stmt();
    std::unique_ptr<ArrayAssignNode> parse_array_assign(std::string arr_name,
                                                        SourceLocation arr_loc);
    // Structs
    std::unique_ptr<StructDeclNode>  parse_struct_decl();

    // ── Expression parser (Pratt) ─────────────────────
    // min_bp = minimum binding power for the current call
    Expr parse_expr(int min_bp = 0);
    Expr parse_unary();
    Expr parse_primary();

    // Pratt helpers
    static int  left_bp(TokenKind k);   // left binding power (0 = not an infix op)
    static int  right_bp(TokenKind k);  // right binding power for right-assoc ops
    static BinOp token_to_binop(TokenKind k);

    // ── rhs_expr: expr + optional unit annotation ─────
    // Returns {expr, unit_name_or_empty}
    std::pair<Expr, std::optional<std::string>> parse_rhs_expr();
};

} // namespace aura
