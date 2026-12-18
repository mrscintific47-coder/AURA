// ============================================================
//  parser.cpp  —  Phase 2: Recursive-descent + Pratt parser
// ============================================================

#include "parser.hpp"

#include <cassert>
#include <sstream>
#include <stdexcept>

namespace aura {

// ── Constructor ─────────────────────────────────────────────
Parser::Parser(std::vector<Token> tokens, const SourceManager& sm)
    : m_tokens(std::move(tokens)), m_pos(0), m_sm(sm) {}

// ============================================================
//  Token stream helpers
// ============================================================

const Token& Parser::peek(int ahead) const {
    std::size_t idx = m_pos + static_cast<std::size_t>(ahead);
    if (idx >= m_tokens.size()) return m_tokens.back(); // EOF sentinel
    return m_tokens[idx];
}

const Token& Parser::advance() {
    if (!at_end()) ++m_pos;
    return m_tokens[m_pos - 1];
}

bool Parser::check(TokenKind k) const {
    return peek().kind == k;
}

bool Parser::match(TokenKind k) {
    if (check(k)) { advance(); return true; }
    return false;
}

const Token& Parser::expect(TokenKind k, const char* msg) {
    if (check(k)) return advance();
    error(peek(), msg);
    return peek(); // return current (might be wrong kind, caller must handle)
}

bool Parser::at_end() const {
    return peek().kind == TokenKind::Eof;
}

void Parser::error(const Token& tok, const std::string& msg) {
    m_errors.push_back({tok.loc, msg});
}

// Skip tokens until we find a likely statement boundary.
void Parser::synchronise() {
    while (!at_end()) {
        // A semicolon ends the previous statement
        if (peek().kind == TokenKind::Semicolon) { advance(); return; }
        // A closing brace ends a block
        if (peek().kind == TokenKind::RBrace) return;
        // A keyword that starts a new statement
        switch (peek().kind) {
        case TokenKind::KwIf:
        case TokenKind::KwWhile:
        case TokenKind::KwPrint:
        case TokenKind::KwUnit:
        case TokenKind::KwFn:
        case TokenKind::KwReturn:
            return;
        default:
            break;
        }
        advance();
    }
}

// ============================================================
//  Top-level parse
// ============================================================

ProgramNode Parser::parse() {
    ProgramNode prog;
    while (!at_end()) {
        auto s = parse_statement();
        if (s.has_value()) {
            prog.stmts.push_back(std::move(*s));
        }
    }
    return prog;
}

// ============================================================
//  Statement parsers
// ============================================================

std::optional<Stmt> Parser::parse_statement() {
    const Token& t = peek();

    try {
        switch (t.kind) {
        case TokenKind::KwUnit:
            return Stmt{parse_unit_decl()};

        case TokenKind::KwStruct:
            return Stmt{parse_struct_decl()};

        case TokenKind::KwFn:
            return Stmt{parse_fn_decl()};

        case TokenKind::KwReturn:
            return Stmt{parse_return_stmt()};

        case TokenKind::KwIf:
            return Stmt{parse_if()};

        case TokenKind::KwWhile:
            return Stmt{parse_while()};

        case TokenKind::KwPrint:
            return Stmt{parse_print()};

        case TokenKind::Ident: {
            // Could be:
            //   IDENT "[" expr "]" "=" rhs_expr ";"  → array element assign  (D9)
            //   IDENT "=" rhs_expr ";"               → assignment / var_decl
            //   IDENT "=" "arr" "[" N "]" ";"        → array declaration
            //   IDENT ":" quantity "=" rhs_expr ";"  → annotated var_decl
            SourceLocation lhs_loc = t.loc;
            std::string    lhs_name = t.lexeme;

            // ── Struct field assignment: IDENT "." IDENT "=" ──
            if (peek(1).kind == TokenKind::Dot) {
                advance(); // consume IDENT (instance name)
                advance(); // consume '.'
                const Token& field_tok = expect(TokenKind::Ident,
                    "expected field name after '.'");
                expect(TokenKind::Eq, "expected '=' in field assignment");
                auto [rhs, unit_ann] = parse_rhs_expr();
                (void)unit_ann;
                expect(TokenKind::Semicolon, "expected ';' after field assignment");
                auto node       = std::make_unique<StructAssignNode>();
                node->loc      = lhs_loc;
                node->instance = lhs_name;
                node->field    = field_tok.lexeme;
                node->value    = std::move(rhs);
                return Stmt{std::move(node)};
            }

            // ── D9: array element assign: IDENT "[" ──────────
            if (peek(1).kind == TokenKind::LBracket) {
                advance(); // consume IDENT
                return Stmt{parse_array_assign(lhs_name, lhs_loc)};
            }

            advance(); // consume IDENT

            if (match(TokenKind::Colon)) {
                // Quantity-annotated form: R : resistance = ...
                const Token& qty_tok = peek();
                std::optional<TokenKind> qty;
                switch (qty_tok.kind) {
                case TokenKind::KwMass:
                case TokenKind::KwResistance:
                case TokenKind::KwKelvinTemp:
                case TokenKind::KwSpeedOfLight:
                case TokenKind::KwElapsedTime:
                    qty = qty_tok.kind;
                    advance();
                    break;
                default:
                    error(qty_tok, "expected a quantity name after ':'");
                    synchronise();
                    return std::nullopt;
                }
                expect(TokenKind::Eq, "expected '=' after quantity annotation");
                return Stmt{parse_assign(lhs_name, lhs_loc, qty)};
            }

            // Plain assignment / decl  (may be array allocation: name = arr[N];)
            expect(TokenKind::Eq, "expected '=' after identifier");

            // ── array allocation: name = arr[N]; ─────────────
            if (check(TokenKind::KwArr)) {
                SourceLocation arr_loc = peek().loc;
                advance(); // consume 'arr'
                expect(TokenKind::LBracket, "expected '[' after 'arr'");
                const Token& size_tok = peek();
                std::int64_t sz = 0;
                if (size_tok.kind == TokenKind::IntLiteral) {
                    sz = std::get<std::int64_t>(size_tok.value);
                    advance();
                } else {
                    error(size_tok, "array size must be an integer literal");
                    synchronise();
                    return std::nullopt;
                }
                expect(TokenKind::RBracket, "expected ']' after array size");
                expect(TokenKind::Semicolon, "expected ';' after array declaration");

                auto node  = std::make_unique<ArrayDeclNode>();
                node->loc  = lhs_loc;
                node->name = lhs_name;
                node->size = sz;
                return Stmt{std::move(node)};
            }

            return Stmt{parse_assign(lhs_name, lhs_loc, std::nullopt)};
        }

        default:
            // Expression statement (e.g. bare function call)
            {
                SourceLocation sloc = t.loc;
                Expr e = parse_expr();
                expect(TokenKind::Semicolon, "expected ';' after expression");
                auto node = std::make_unique<ExprStmtNode>();
                node->loc  = sloc;
                node->expr = std::move(e);
                return Stmt{std::move(node)};
            }
        }
    } catch (...) {
        // Errors already recorded; synchronise and continue
        synchronise();
        return std::nullopt;
    }
}

// ── unit_decl ────────────────────────────────────────────────
std::unique_ptr<UnitDeclNode> Parser::parse_unit_decl() {
    SourceLocation loc = peek().loc;
    expect(TokenKind::KwUnit, "expected 'unit'");

    const Token& name_tok = expect(TokenKind::Ident, "expected unit name after 'unit'");
    std::string name = name_tok.lexeme;

    expect(TokenKind::Eq, "expected '=' in unit declaration");

    // Scale: must be a numeric literal
    const Token& scale_tok = peek();
    double scale = 0.0;
    if (scale_tok.kind == TokenKind::IntLiteral) {
        scale = static_cast<double>(std::get<std::int64_t>(scale_tok.value));
        advance();
    } else if (scale_tok.kind == TokenKind::FloatLiteral) {
        scale = std::get<double>(scale_tok.value);
        advance();
    } else {
        error(scale_tok, "expected a numeric literal as unit scale");
        synchronise();
        return nullptr;
    }

    // base_unit: an IDENT
    const Token& base_tok = expect(TokenKind::Ident, "expected base unit name");
    std::string base = base_tok.lexeme;

    expect(TokenKind::Semicolon, "expected ';' after unit declaration");

    auto node = std::make_unique<UnitDeclNode>();
    node->loc       = loc;
    node->name      = std::move(name);
    node->scale     = scale;
    node->base_unit = std::move(base);
    return node;
}

// ── parse_assign ─────────────────────────────────────────────
// Called after the IDENT (and optional ": quantity") has been
// consumed and '=' has been consumed.
std::unique_ptr<AssignNode> Parser::parse_assign(
        std::string lhs_name, SourceLocation lhs_loc,
        std::optional<TokenKind> quantity)
{
    auto [rhs, unit_ann] = parse_rhs_expr();
    expect(TokenKind::Semicolon, "expected ';' after assignment");

    auto node = std::make_unique<AssignNode>();
    node->loc             = lhs_loc;
    node->lhs             = std::move(lhs_name);
    node->quantity        = quantity;
    node->rhs             = std::move(rhs);
    node->unit_annotation = std::move(unit_ann);
    return node;
}

// ── parse_if ─────────────────────────────────────────────────
std::unique_ptr<IfNode> Parser::parse_if() {
    SourceLocation loc = peek().loc;
    expect(TokenKind::KwIf, "expected 'if'");
    expect(TokenKind::LParen, "expected '(' after 'if'");
    Expr cond = parse_expr();
    expect(TokenKind::RParen, "expected ')' after condition");
    BlockNode then_block = parse_block();

    std::optional<BlockNode> else_block;
    if (match(TokenKind::KwElse)) {
        else_block = parse_block();
    }

    auto node = std::make_unique<IfNode>();
    node->loc        = loc;
    node->cond       = std::move(cond);
    node->then_block = std::move(then_block);
    node->else_block = std::move(else_block);
    return node;
}

// ── parse_while ──────────────────────────────────────────────
std::unique_ptr<WhileNode> Parser::parse_while() {
    SourceLocation loc = peek().loc;
    expect(TokenKind::KwWhile, "expected 'while'");
    expect(TokenKind::LParen, "expected '(' after 'while'");
    Expr cond = parse_expr();
    expect(TokenKind::RParen, "expected ')' after condition");
    BlockNode body = parse_block();

    auto node = std::make_unique<WhileNode>();
    node->loc  = loc;
    node->cond = std::move(cond);
    node->body = std::move(body);
    return node;
}

// ── parse_print ──────────────────────────────────────────────
std::unique_ptr<PrintNode> Parser::parse_print() {
    SourceLocation loc = peek().loc;
    expect(TokenKind::KwPrint, "expected 'print'");
    expect(TokenKind::LParen, "expected '(' after 'print'");
    Expr e = parse_expr();
    expect(TokenKind::RParen, "expected ')' after print argument");
    expect(TokenKind::Semicolon, "expected ';' after print statement");

    auto node = std::make_unique<PrintNode>();
    node->loc  = loc;
    node->expr = std::move(e);
    return node;
}

// ── parse_block ──────────────────────────────────────────────
BlockNode Parser::parse_block() {
    BlockNode b;
    b.loc = peek().loc;
    expect(TokenKind::LBrace, "expected '{' to begin block");
    while (!at_end() && !check(TokenKind::RBrace)) {
        auto s = parse_statement();
        if (s.has_value()) b.stmts.push_back(std::move(*s));
    }
    expect(TokenKind::RBrace, "expected '}' to close block");
    return b;
}

// ── parse_rhs_expr ───────────────────────────────────────────
// Grammar: rhs_expr ::= expression [ unit_annotation ]
// unit_annotation ::= IDENT  (only at statement level after '=')
//
// A unit annotation is an IDENT immediately after the expression
// ONLY at top-level rhs position (D2 in grammar notes).
std::pair<Expr, std::optional<std::string>> Parser::parse_rhs_expr() {
    Expr e = parse_expr();
    // A unit annotation is an IDENT that follows, but ONLY if the
    // next token is an IDENT and is NOT followed by an operator
    // that would make it an expression operand.
    // We allow it unconditionally here — the dimension checker
    // will validate whether it's a known unit.
    std::optional<std::string> unit_ann;
    if (check(TokenKind::Ident)) {
        unit_ann = peek().lexeme;
        advance();
    }
    return {std::move(e), std::move(unit_ann)};
}

// ============================================================
//  Pratt expression parser
// ============================================================

// Binding power table (left BP = 0 means not an infix operator)
//
// Precedence (from grammar.ebnf):
//   1. ||      left  bp 10
//   2. &&      left  bp 20
//   3. == !=   left  bp 30
//   4. < <= > >=  left  bp 40
//   5. + -     left  bp 50
//   6. * /     left  bp 60
//   7. ^ **    right bp 70 (right-assoc: left=70, right=71 would give left<right,
//               but we use left=71 and handle right-assoc in parse_expr)

int Parser::left_bp(TokenKind k) {
    switch (k) {
    case TokenKind::PipePipe:  return 10;
    case TokenKind::AmpAmp:    return 20;
    case TokenKind::EqEq:
    case TokenKind::BangEq:    return 30;
    case TokenKind::Lt:
    case TokenKind::LtEq:
    case TokenKind::Gt:
    case TokenKind::GtEq:      return 40;
    case TokenKind::Plus:
    case TokenKind::Minus:     return 50;
    case TokenKind::Star:
    case TokenKind::Slash:     return 60;
    case TokenKind::Caret:
    case TokenKind::StarStar:  return 70;
    default:                   return 0;
    }
}

// For right-associative ops: right BP = left BP (so we re-enter at same level)
int Parser::right_bp(TokenKind k) {
    if (k == TokenKind::Caret || k == TokenKind::StarStar)
        return 70; // same as left → right-assoc: recurse with min_bp = left_bp
    return left_bp(k) + 1; // left-assoc: recurse with min_bp = left_bp + 1
}

BinOp Parser::token_to_binop(TokenKind k) {
    switch (k) {
    case TokenKind::Plus:      return BinOp::Add;
    case TokenKind::Minus:     return BinOp::Sub;
    case TokenKind::Star:      return BinOp::Mul;
    case TokenKind::Slash:     return BinOp::Div;
    case TokenKind::Caret:
    case TokenKind::StarStar:  return BinOp::Pow;
    case TokenKind::EqEq:      return BinOp::Eq;
    case TokenKind::BangEq:    return BinOp::NEq;
    case TokenKind::Lt:        return BinOp::Lt;
    case TokenKind::LtEq:      return BinOp::LtEq;
    case TokenKind::Gt:        return BinOp::Gt;
    case TokenKind::GtEq:      return BinOp::GtEq;
    case TokenKind::AmpAmp:    return BinOp::And;
    case TokenKind::PipePipe:  return BinOp::Or;
    default:
        assert(false && "token_to_binop: not a binary operator");
        return BinOp::Add;
    }
}

// ── parse_expr (Pratt) ───────────────────────────────────────
Expr Parser::parse_expr(int min_bp) {
    Expr lhs = parse_unary();

    while (true) {
        int lbp = left_bp(peek().kind);
        if (lbp <= min_bp) break;

        const Token& op_tok = advance();
        BinOp op = token_to_binop(op_tok.kind);
        int   rbp = right_bp(op_tok.kind);

        Expr rhs = parse_expr(rbp);

        auto node  = std::make_unique<BinaryExpr>();
        node->loc  = op_tok.loc;
        node->op   = op;
        node->lhs  = std::move(lhs);
        node->rhs  = std::move(rhs);
        lhs = std::move(node);
    }
    return lhs;
}

// ── parse_unary ──────────────────────────────────────────────
Expr Parser::parse_unary() {
    if (check(TokenKind::Minus) || check(TokenKind::Bang)) {
        const Token& op_tok = advance();
        UnaryOp op = (op_tok.kind == TokenKind::Minus) ? UnaryOp::Neg : UnaryOp::Not;
        Expr operand = parse_unary(); // right-recursive for prefix ops

        auto node     = std::make_unique<UnaryExpr>();
        node->loc     = op_tok.loc;
        node->op      = op;
        node->operand = std::move(operand);
        return Expr{std::move(node)};
    }
    return parse_primary();
}

// ── parse_primary ────────────────────────────────────────────
Expr Parser::parse_primary() {
    const Token& t = peek();

    // Integer literal
    if (t.kind == TokenKind::IntLiteral) {
        advance();
        auto node  = std::make_unique<IntLitExpr>();
        node->loc  = t.loc;
        node->value = std::get<std::int64_t>(t.value);
        return Expr{std::move(node)};
    }

    // Float literal
    if (t.kind == TokenKind::FloatLiteral) {
        advance();
        auto node   = std::make_unique<FloatLitExpr>();
        node->loc   = t.loc;
        node->value = std::get<double>(t.value);
        return Expr{std::move(node)};
    }

    // Boolean literals: true → 1, false → 0
    if (t.kind == TokenKind::KwTrue || t.kind == TokenKind::KwFalse) {
        advance();
        auto node  = std::make_unique<BoolLitExpr>();
        node->loc  = t.loc;
        node->value = (t.kind == TokenKind::KwTrue);
        return Expr{std::move(node)};
    }

    // pi constant
    if (t.kind == TokenKind::KwPi) {
        advance();
        auto node = std::make_unique<PiExpr>();
        node->loc = t.loc;
        return Expr{std::move(node)};
    }

    // sqrt / sin / cos
    if (t.kind == TokenKind::KwSqrt ||
        t.kind == TokenKind::KwSin  ||
        t.kind == TokenKind::KwCos) {
        advance();
        BuiltinFn fn = (t.kind == TokenKind::KwSqrt) ? BuiltinFn::Sqrt
                     : (t.kind == TokenKind::KwSin)  ? BuiltinFn::Sin
                                                      : BuiltinFn::Cos;
        expect(TokenKind::LParen, "expected '(' after built-in function");
        Expr arg = parse_expr();
        expect(TokenKind::RParen, "expected ')' after function argument");

        auto node = std::make_unique<CallExpr>();
        node->loc = t.loc;
        node->fn  = fn;
        node->arg = std::move(arg);
        return Expr{std::move(node)};
    }

    // convert(expr, unit)
    if (t.kind == TokenKind::KwConvert) {
        advance();
        expect(TokenKind::LParen, "expected '(' after 'convert'");
        Expr inner = parse_expr();
        expect(TokenKind::Comma, "expected ',' in convert(expr, unit)");
        const Token& unit_tok = expect(TokenKind::Ident, "expected unit name in convert()");
        expect(TokenKind::RParen, "expected ')' after convert arguments");

        auto node = std::make_unique<ConvertExpr>();
        node->loc         = t.loc;
        node->expr        = std::move(inner);
        node->target_unit = unit_tok.lexeme;
        return Expr{std::move(node)};
    }

    // input(min, max)
    if (t.kind == TokenKind::KwInput) {
        advance();
        expect(TokenKind::LParen, "expected '(' after 'input'");

        // Helper: parse a signed numeric literal (optional '-' + number).
        // Returns true and sets val on success; false on failure.
        auto parse_bound = [&](double& val) -> bool {
            double sign = 1.0;
            if (check(TokenKind::Minus)) { advance(); sign = -1.0; }
            const Token& tok = peek();
            if (tok.kind == TokenKind::IntLiteral) {
                val = sign * static_cast<double>(std::get<std::int64_t>(tok.value));
                advance();
                return true;
            } else if (tok.kind == TokenKind::FloatLiteral) {
                val = sign * std::get<double>(tok.value);
                advance();
                return true;
            }
            return false;
        };

        // min — numeric literal, may be negative (e.g. Celsius temperatures)
        double min_val = 0.0, max_val = 0.0;
        if (!parse_bound(min_val)) {
            error(peek(), "input() min bound must be a numeric literal");
            synchronise();
            auto dummy = std::make_unique<InputExpr>();
            dummy->loc = t.loc;
            return Expr{std::move(dummy)};
        }

        expect(TokenKind::Comma, "expected ',' in input(min, max)");

        // max — numeric literal, may be negative
        if (!parse_bound(max_val)) {
            error(peek(), "input() max bound must be a numeric literal");
            synchronise();
            auto dummy = std::make_unique<InputExpr>();
            dummy->loc = t.loc;
            return Expr{std::move(dummy)};
        }

        expect(TokenKind::RParen, "expected ')' after input bounds");

        auto node     = std::make_unique<InputExpr>();
        node->loc     = t.loc;
        node->min_val = min_val;
        node->max_val = max_val;
        return Expr{std::move(node)};
    }

    // ── Phase 7: user call or array index (D9) ───────────────
    // IDENT '(' → UserCallExpr
    // IDENT '[' → ArrayIndexExpr
    // IDENT     → IdentExpr (existing)
    if (t.kind == TokenKind::Ident) {
        if (peek(1).kind == TokenKind::LParen) {
            // User function call: name(arg1, arg2, ...)
            advance(); // consume IDENT
            SourceLocation call_loc = t.loc;
            std::string fn_name = t.lexeme;
            advance(); // consume '('

            auto node = std::make_unique<UserCallExpr>();
            node->loc     = call_loc;
            node->fn_name = fn_name;

            if (!check(TokenKind::RParen)) {
                node->args.push_back(parse_expr());
                while (match(TokenKind::Comma)) {
                    node->args.push_back(parse_expr());
                }
            }
            expect(TokenKind::RParen, "expected ')' after function arguments");
            return Expr{std::move(node)};
        }

        if (peek(1).kind == TokenKind::LBracket) {
            // Array index read: name[idx]
            advance(); // consume IDENT
            SourceLocation idx_loc = t.loc;
            std::string arr_name = t.lexeme;
            advance(); // consume '['
            Expr idx = parse_expr();
            expect(TokenKind::RBracket, "expected ']' after array index");

            auto node  = std::make_unique<ArrayIndexExpr>();
            node->loc   = idx_loc;
            node->name  = arr_name;
            node->index = std::move(idx);
            return Expr{std::move(node)};
        }

        // Check for field access: IDENT '.' IDENT
        if (peek(1).kind == TokenKind::Dot) {
            advance(); // consume IDENT (instance)
            advance(); // consume '.'
            const Token& field_tok = expect(TokenKind::Ident,
                "expected field name after '.'");
            auto node      = std::make_unique<FieldAccessExpr>();
            node->loc      = t.loc;
            node->instance = t.lexeme;
            node->field    = field_tok.lexeme;
            return Expr{std::move(node)};
        }

        // Check for struct literal: IDENT '{' (struct initializer)
        if (peek(1).kind == TokenKind::LBrace) {
            // This is TypeName { field: expr, ... }
            // Peek(2) must be IDENT (a field name) or '}' to disambiguate from a block
            if (peek(2).kind == TokenKind::Ident || peek(2).kind == TokenKind::RBrace) {
                advance(); // consume type name IDENT
                advance(); // consume '{'
                auto node = std::make_unique<StructInstanceExpr>();
                node->loc       = t.loc;
                node->type_name = t.lexeme;
                while (!at_end() && !check(TokenKind::RBrace)) {
                    const Token& f = expect(TokenKind::Ident,
                        "expected field name in struct literal");
                    expect(TokenKind::Colon, "expected ':' after field name");
                    Expr val = parse_expr();
                    StructFieldInit fi;
                    fi.field = f.lexeme;
                    fi.value = std::move(val);
                    node->inits.push_back(std::move(fi));
                    if (!match(TokenKind::Comma)) break;
                }
                expect(TokenKind::RBrace, "expected '}' to close struct literal");
                return Expr{std::move(node)};
            }
        }

        // Plain identifier
        advance();
        auto node  = std::make_unique<IdentExpr>();
        node->loc  = t.loc;
        node->name = t.lexeme;
        return Expr{std::move(node)};
    }

    // Grouped expression
    if (t.kind == TokenKind::LParen) {
        advance();
        Expr inner = parse_expr();
        expect(TokenKind::RParen, "expected ')' to close grouped expression");
        return inner;
    }

    // Anything else is an error
    error(t, std::string("unexpected token '") + t.lexeme + "' in expression");
    // Return a dummy int literal so parsing can continue
    advance();
    auto dummy   = std::make_unique<IntLitExpr>();
    dummy->loc   = t.loc;
    dummy->value = 0;
    return Expr{std::move(dummy)};
}

// ── parse_fn_decl ────────────────────────────────────────────
// fn name ( [param {, param}] ) block
std::unique_ptr<FnDeclNode> Parser::parse_fn_decl() {
    SourceLocation loc = peek().loc;
    expect(TokenKind::KwFn, "expected 'fn'");

    const Token& name_tok = expect(TokenKind::Ident, "expected function name after 'fn'");
    std::string fn_name = name_tok.lexeme;

    expect(TokenKind::LParen, "expected '(' after function name");

    std::vector<std::string> params;
    if (!check(TokenKind::RParen)) {
        const Token& p1 = expect(TokenKind::Ident, "expected parameter name");
        params.push_back(p1.lexeme);
        while (match(TokenKind::Comma)) {
            const Token& pn = expect(TokenKind::Ident, "expected parameter name");
            params.push_back(pn.lexeme);
        }
    }
    expect(TokenKind::RParen, "expected ')' after parameter list");

    BlockNode body = parse_block();

    auto node    = std::make_unique<FnDeclNode>();
    node->loc    = loc;
    node->name   = std::move(fn_name);
    node->params = std::move(params);
    node->body   = std::move(body);
    return node;
}

// ── parse_return_stmt ────────────────────────────────────────
// return [expr] ;
std::unique_ptr<ReturnNode> Parser::parse_return_stmt() {
    SourceLocation loc = peek().loc;
    expect(TokenKind::KwReturn, "expected 'return'");

    std::optional<Expr> value;
    if (!check(TokenKind::Semicolon)) {
        value = parse_expr();
    }
    expect(TokenKind::Semicolon, "expected ';' after return statement");

    auto node  = std::make_unique<ReturnNode>();
    node->loc   = loc;
    node->value = std::move(value);
    return node;
}

// ── parse_array_assign ───────────────────────────────────────
// Called when IDENT '[' is detected at statement level.
// Parses: name[idx] = rhs_expr ;
std::unique_ptr<ArrayAssignNode> Parser::parse_array_assign(
        std::string arr_name, SourceLocation arr_loc)
{
    // IDENT already consumed by caller (advance() before call)
    expect(TokenKind::LBracket, "expected '[' in array assignment");
    Expr idx = parse_expr();
    expect(TokenKind::RBracket, "expected ']' after array index");
    expect(TokenKind::Eq, "expected '=' in array assignment");
    auto [rhs, unit_ann] = parse_rhs_expr();
    expect(TokenKind::Semicolon, "expected ';' after array assignment");

    auto node   = std::make_unique<ArrayAssignNode>();
    node->loc   = arr_loc;
    node->name  = std::move(arr_name);
    node->index = std::move(idx);
    node->value = std::move(rhs);
    return node;
}

// ── parse_struct_decl ────────────────────────────────────────
// struct name { field1, field2, ... } ;
std::unique_ptr<StructDeclNode> Parser::parse_struct_decl() {
    SourceLocation loc = peek().loc;
    expect(TokenKind::KwStruct, "expected 'struct'");

    const Token& name_tok = expect(TokenKind::Ident,
        "expected struct type name after 'struct'");
    std::string type_name = name_tok.lexeme;

    expect(TokenKind::LBrace, "expected '{' after struct name");

    std::vector<std::string> fields;
    while (!at_end() && !check(TokenKind::RBrace)) {
        const Token& f = expect(TokenKind::Ident, "expected field name in struct body");
        fields.push_back(f.lexeme);
        if (!match(TokenKind::Comma)) break;
    }

    expect(TokenKind::RBrace, "expected '}' to close struct body");
    expect(TokenKind::Semicolon, "expected ';' after struct declaration");

    if (fields.empty()) {
        m_errors.push_back({loc, "struct '" + type_name + "' must have at least one field"});
    }

    auto node    = std::make_unique<StructDeclNode>();
    node->loc    = loc;
    node->name   = std::move(type_name);
    node->fields = std::move(fields);
    return node;
}

} // namespace aura
