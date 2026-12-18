#pragma once
// ============================================================
//  cfg_builder.hpp  —  Phase 5: AST → CFG lowering
// ============================================================

#include "cfg.hpp"
#include "ast.hpp"
#include "source_manager.hpp"
#include "symbol_table.hpp"

#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace aura {

class CfgBuilder {
public:
    // sym is optional — when nullptr, quantity seeding is skipped (Phase 8 Mode A).
    explicit CfgBuilder(const SourceManager& sm,
                        const SymbolTable*   sym = nullptr);

    // Lower an entire program into a CFG.
    CFG build(const ProgramNode& prog);

private:
    const SourceManager& m_sm;
    const SymbolTable*   m_sym = nullptr; // non-owning; may be null
    CFG*                 m_cfg = nullptr; // non-owning pointer to current CFG

    // Phase 7: registered function bodies and param names for inlining
    std::unordered_map<std::string, const BlockNode*>         m_fn_bodies;
    std::unordered_map<std::string, std::vector<std::string>> m_fn_params;
    // Phase 7: stack of (return_dest_var, continuation_block_id)
    std::vector<std::pair<std::string, std::uint32_t>> m_return_dest;

    // ── Statement lowering ───────────────────────────
    void lower_stmts(const std::vector<Stmt>& stmts);
    void lower_stmt(const Stmt& s);
    void lower_assign(const AssignNode& node);
    void lower_if(const IfNode& node);
    void lower_while(const WhileNode& node);
    void lower_print(const PrintNode& node);
    void lower_block(const BlockNode& block);
    // Phase 7
    void lower_fn_decl(const FnDeclNode& node);
    void lower_return(const ReturnNode& node);
    void lower_array_decl(const ArrayDeclNode& node);
    void lower_array_assign(const ArrayAssignNode& node);
    // Structs
    void lower_struct_assign(const StructAssignNode& node);

    // ── Expression lowering → returns Operand ────────
    Operand lower_expr(const Expr& e);
    // Phase 7
    Operand lower_user_call(const UserCallExpr& node);
    Operand lower_array_index(const ArrayIndexExpr& node);

    // Helpers
    void emit(Instr instr);
    std::string fresh();
};

} // namespace aura
