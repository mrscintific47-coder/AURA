#pragma once
// ============================================================
//  interval_engine.hpp  —  Phase 6: Worklist fixed-point solver
//
//  Operates on the CFG produced by CfgBuilder.
//  For each basic block, maintains an abstract state
//  (map: variable name → AbstractVal).
//
//  Algorithm:
//    1. Seed entry block with quantity constraints + input() bounds.
//    2. Push all blocks onto the worklist.
//    3. For each block: apply transfer functions; if outgoing
//       state changed, push successors onto the worklist.
//    4. Apply widening after WIDEN_THRESHOLD loop iterations.
//    5. After fixed point: scan for DIVZERO, NEG-SQRT, OVERFLOW.
//
//  Spec §7.2 – 7.5, §4.4.
// ============================================================

#include "cfg.hpp"
#include "interval.hpp"
#include "symbol_table.hpp"
#include "source_manager.hpp"

#include <string>
#include <unordered_map>
#include <vector>

namespace aura {

// ── AbstractState: variable name → AbstractVal ───────────────
using AbstractState = std::unordered_map<std::string, AbstractVal>;

// ── IntervalWarning ──────────────────────────────────────────
struct IntervalWarning {
    SourceLocation loc;
    std::string    code;    // e.g. "AURA-W-DIVZERO"
    std::string    message;
};

// ── IntervalEngine ───────────────────────────────────────────
class IntervalEngine {
public:
    // Widening threshold: after this many times a block is
    // re-processed, widen instead of join.
    static constexpr int WIDEN_THRESHOLD = 3;

    IntervalEngine(const SourceManager& sm,
                   const SymbolTable&   sym);

    // Run the fixed-point analysis on a CFG.
    void analyse(const CFG& cfg);

    bool                               has_warnings() const { return !m_warnings.empty(); }
    const std::vector<IntervalWarning>& warnings()    const { return m_warnings; }

    // Abstract state at the entry of each block (after analysis)
    const AbstractState& state_at(std::uint32_t block_id) const;

private:
    const SourceManager& m_sm;
    const SymbolTable&   m_sym;

    std::vector<IntervalWarning> m_warnings;

    // Per-block abstract state (at block ENTRY)
    std::vector<AbstractState> m_states;

    // How many times each block has been visited (for widening)
    std::vector<int> m_visit_count;

    void warn(SourceLocation loc, const std::string& code,
              const std::string& msg);

    // ── Seed entry state from quantity annotations + inputs ──
    AbstractState seed_entry(const CFG& cfg);

    // ── Transfer function: apply one block to its entry state ─
    // Returns the resulting state at block EXIT.
    AbstractState apply_block(const BasicBlock& bb,
                               AbstractState state);

    // ── Single-instruction transfer ──────────────────────────
    void apply_instr(const Instr& ins, AbstractState& state);

    // ── Expression evaluator → AbstractVal ───────────────────
    AbstractVal eval_operand(const Operand& op,
                              const AbstractState& state) const;

    // ── Safety checks ────────────────────────────────────────
    void check_div (const AbstractVal& divisor,  SourceLocation loc);
    void check_sqrt(const AbstractVal& arg,       SourceLocation loc);
    void check_overflow(const AbstractVal& val,   SourceLocation loc);

    // ── Branch refinement ────────────────────────────────────
    // Returns a copy of `state` refined for the given condition
    // along `true_branch` (true) or `false_branch` (false).
    AbstractState refine_state(const AbstractState& state,
                                const Operand& cond,
                                bool true_branch,
                                const CFG& cfg,
                                std::uint32_t block_id) const;
};

} // namespace aura
