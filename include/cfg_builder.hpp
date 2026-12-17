#pragma once
// ============================================================
//  cfg_builder.hpp  —  Phase 5: AST → CFG lowering
// ============================================================

#include "cfg.hpp"
#include "ast.hpp"
#include "source_manager.hpp"

namespace aura {

class CfgBuilder {
public:
    explicit CfgBuilder(const SourceManager& sm);

    // Lower an entire program into a CFG.
    CFG build(const ProgramNode& prog);

private:
    const SourceManager& m_sm;
    CFG*                 m_cfg = nullptr; // non-owning pointer to current CFG

    // ── Statement lowering ───────────────────────────
    void lower_stmts(const std::vector<Stmt>& stmts);
    void lower_stmt(const Stmt& s);
    void lower_assign(const AssignNode& node);
    void lower_if(const IfNode& node);
    void lower_while(const WhileNode& node);
    void lower_print(const PrintNode& node);
    void lower_block(const BlockNode& block);

    // ── Expression lowering → returns Operand ────────
    // Emits instructions into the current block and
    // returns an Operand holding the result.
    Operand lower_expr(const Expr& e);

    // Helpers
    void emit(Instr instr);
    std::string fresh();
};

} // namespace aura
