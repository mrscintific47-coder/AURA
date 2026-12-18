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

#include <set>
#include <string>
#include <tuple>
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
                   const SymbolTable&   sym,
                   bool use_quantity_seeding = true);

    // Run the fixed-point analysis on a CFG.
    void analyse(const CFG& cfg);

    bool                               has_warnings() const { return !m_warnings.empty(); }
    const std::vector<IntervalWarning>& warnings()    const { return m_warnings; }

    // Abstract state at the entry of each block (after analysis)
    const AbstractState& state_at(std::uint32_t block_id) const;

    // Phase 8: Mode A (false) = baseline; Mode B (true) = quantity seeding.
    bool use_quantity_seeding() const { return m_use_quantity_seeding; }

private:
    const SourceManager& m_sm;
    const SymbolTable&   m_sym;
    bool                 m_use_quantity_seeding;

    std::vector<IntervalWarning> m_warnings;
    // Deduplication key: (code, line, col) so the same warning at the
    // same source location is never emitted twice across analysis passes.
    std::set<std::tuple<std::string,std::uint32_t,std::uint32_t>> m_warned;
    std::vector<AbstractState>   m_states;
    std::vector<int>             m_visit_count;
    // Phase 7: array sizes tracked by InstrArrayDecl
    std::unordered_map<std::string, std::int64_t> m_array_sizes;

    void warn(SourceLocation loc, const std::string& code,
              const std::string& msg);

    AbstractState seed_entry(const CFG& cfg);
    AbstractState apply_block(const BasicBlock& bb, AbstractState state);
    void apply_instr(const Instr& ins, AbstractState& state);
    AbstractVal eval_operand(const Operand& op, const AbstractState& state) const;

    void check_div       (const AbstractVal& divisor,  SourceLocation loc);
    void check_sqrt      (const AbstractVal& arg,       SourceLocation loc);
    void check_overflow  (const AbstractVal& val,       SourceLocation loc);
    void check_nonfinite (double val,                   SourceLocation loc);
    void check_bounds    (const AbstractVal& idx, std::int64_t size, SourceLocation loc); // Phase 7

    AbstractState refine_state(const AbstractState& state,
                                const Operand& cond,
                                bool true_branch,
                                const CFG& cfg,
                                std::uint32_t block_id) const;
};

} // namespace aura
