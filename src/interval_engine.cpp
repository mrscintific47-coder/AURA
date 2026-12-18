// ============================================================
//  interval_engine.cpp  —  Phase 6: Worklist fixed-point solver
// ============================================================

#include "interval_engine.hpp"

#include <algorithm>
#include <cassert>
#include <queue>
#include <sstream>

namespace aura {

// ── Quantity-constraint seed intervals (§3.3) ────────────────
// These seed the entry state for quantity-annotated variables.
static AbstractVal quantity_seed(TokenKind qty) {
    switch (qty) {
    case TokenKind::KwMass:
    case TokenKind::KwResistance:
    case TokenKind::KwKelvinTemp:
        // strictly positive: (0, +∞)
        return AbstractVal::interval(0.0, POS_INF, true);
    case TokenKind::KwElapsedTime:
        // non-negative: [0, +∞)
        return AbstractVal::interval(0.0, POS_INF, false);
    case TokenKind::KwSpeedOfLight:
        // fixed constant
        return AbstractVal::constant(299792458.0);
    default:
        return AbstractVal::top();
    }
}

// ── Constructor ─────────────────────────────────────────────
IntervalEngine::IntervalEngine(const SourceManager& sm,
                                const SymbolTable&   sym,
                                bool use_quantity_seeding)
    : m_sm(sm), m_sym(sym), m_use_quantity_seeding(use_quantity_seeding) {}

void IntervalEngine::warn(SourceLocation loc, const std::string& code,
                           const std::string& msg) {
    // Deduplicate: same code at same line:col is reported only once.
    auto key = std::make_tuple(code, loc.line, loc.col);
    if (m_warned.count(key)) return;
    m_warned.insert(key);
    m_warnings.push_back({loc, code, msg});
}

// ── state_at ─────────────────────────────────────────────────
const AbstractState& IntervalEngine::state_at(std::uint32_t id) const {
    static AbstractState empty;
    if (id < m_states.size()) return m_states[id];
    return empty;
}

// ── eval_operand ─────────────────────────────────────────────
AbstractVal IntervalEngine::eval_operand(const Operand& op,
                                          const AbstractState& st) const {
    switch (op.kind) {
    case Operand::Kind::IntConst:
        return AbstractVal::constant(static_cast<double>(op.ival));
    case Operand::Kind::FloatConst:
        return AbstractVal::constant(op.fval);
    case Operand::Kind::Var: {
        auto it = st.find(op.name);
        return (it != st.end()) ? it->second : AbstractVal::top();
    }
    }
    return AbstractVal::top();
}

// ── Safety checks ────────────────────────────────────────────
void IntervalEngine::check_div(const AbstractVal& divisor, SourceLocation loc) {
    if (divisor.is_bottom()) return;
    if (divisor.contains_zero()) {
        warn(loc, "AURA-W-DIVZERO",
             "possible division by zero; divisor interval " +
             divisor.to_string());
    }
}

void IntervalEngine::check_sqrt(const AbstractVal& arg, SourceLocation loc) {
    if (arg.is_bottom()) return;
    if (arg.lo < 0.0) {
        warn(loc, "AURA-W-NEG-SQRT",
             "possible sqrt() of negative value; argument interval " +
             arg.to_string());
    }
}

void IntervalEngine::check_nonfinite(double val, SourceLocation loc) {
    if (std::isnan(val)) {
        warn(loc, "AURA-W-NONFINITE",
             "float literal is NaN (not-a-number)");
    } else if (std::isinf(val)) {
        warn(loc, "AURA-W-NONFINITE",
             "float literal is infinite (IEEE-754 overflow)");
    }
}

void IntervalEngine::check_overflow(const AbstractVal& val, SourceLocation loc) {
    if (val.is_bottom() || val.is_top()) return;
    constexpr double INT_MIN_D = -2147483648.0;
    constexpr double INT_MAX_D =  2147483647.0;
    if (val.lo < INT_MIN_D || val.hi > INT_MAX_D) {
        warn(loc, "AURA-W-OVERFLOW",
             "possible int overflow; interval " + val.to_string());
    }
}

// ── apply_instr ──────────────────────────────────────────────
void IntervalEngine::apply_instr(const Instr& ins, AbstractState& st) {
    std::visit([&](const auto& i) {
        using T = std::decay_t<decltype(i)>;

        if constexpr (std::is_same_v<T, InstrAssign>) {
            st[i.dest] = eval_operand(i.src, st);
        }
        else if constexpr (std::is_same_v<T, InstrBinOp>) {
            AbstractVal lv = eval_operand(i.lhs, st);
            AbstractVal rv = eval_operand(i.rhs, st);
            AbstractVal result;

            switch (i.op) {
            case BinOp::Add:  result = abs_add(lv, rv); break;
            case BinOp::Sub:  result = abs_sub(lv, rv); break;
            case BinOp::Mul:  result = abs_mul(lv, rv); break;
            case BinOp::Div:
                result = abs_div(lv, rv);
                break;
            case BinOp::Pow:  result = AbstractVal::top(); break; // conservative
            // Comparisons: result is 0 or 1
            case BinOp::Eq: case BinOp::NEq:
            case BinOp::Lt: case BinOp::LtEq:
            case BinOp::Gt: case BinOp::GtEq:
                result = AbstractVal::interval(0.0, 1.0);
                break;
            case BinOp::And: case BinOp::Or:
                result = AbstractVal::interval(0.0, 1.0);
                break;
            }
            st[i.dest] = result;
        }
        else if constexpr (std::is_same_v<T, InstrUnaryOp>) {
            AbstractVal sv = eval_operand(i.src, st);
            if (i.op == UnaryOp::Neg)
                st[i.dest] = abs_neg(sv);
            else
                st[i.dest] = AbstractVal::interval(0.0, 1.0);
        }
        else if constexpr (std::is_same_v<T, InstrInput>) {
            // input(min, max) seeds a closed interval [min, max]
            AbstractVal base = AbstractVal::interval(i.min_val, i.max_val);
            // Phase 8 Mode B: narrow further with quantity constraint if present.
            if (m_use_quantity_seeding && i.quantity.has_value()) {
                AbstractVal qseed = quantity_seed(*i.quantity);
                // If quality seed is strictly positive, enforce excludes_zero.
                if (!qseed.is_top() && !qseed.is_bottom()) {
                    base.excludes_zero = qseed.excludes_zero;
                    // Also clamp lo to max(base.lo, qseed.lo) for stricter bound.
                    if (qseed.lo > base.lo) base.lo = qseed.lo;
                }
            }
            st[i.dest] = base;
        }
        else if constexpr (std::is_same_v<T, InstrCall>) {
            AbstractVal arg = eval_operand(i.arg, st);
            if (i.fn == BuiltinFn::Sqrt) {
                st[i.dest] = abs_sqrt(arg);
            } else {
                // sin / cos → [-1, 1]
                st[i.dest] = AbstractVal::interval(-1.0, 1.0);
            }
        }
        else if constexpr (std::is_same_v<T, InstrConvert>) {
            st[i.dest] = eval_operand(i.src, st);
        }
        else if constexpr (std::is_same_v<T, InstrPrint>) {
            // no state change
        }
        // Phase 7
        else if constexpr (std::is_same_v<T, InstrArrayDecl>) {
            m_array_sizes[i.name] = i.size;
            // no abstract state entry for the array itself
        }
        else if constexpr (std::is_same_v<T, InstrArrayRead>) {
            AbstractVal idx = eval_operand(i.idx, st);
            auto it = m_array_sizes.find(i.arr);
            if (it != m_array_sizes.end()) {
                check_bounds(idx, it->second, i.loc);
            }
            st[i.dest] = AbstractVal::top(); // element value is unconstrained
        }
        else if constexpr (std::is_same_v<T, InstrArrayWrite>) {
            AbstractVal idx = eval_operand(i.idx, st);
            auto it = m_array_sizes.find(i.arr);
            if (it != m_array_sizes.end()) {
                check_bounds(idx, it->second, i.loc);
            }
            // no dest — write has no return value
        }
    }, ins);
}

// ── check_bounds (Phase 7) ───────────────────────────────────
void IntervalEngine::check_bounds(const AbstractVal& idx,
                                   std::int64_t size, SourceLocation loc) {
    if (idx.is_bottom()) return;
    if (idx.is_top()) {
        warn(loc, "AURA-W-BOUNDS",
             "array index is unconstrained; possible out-of-bounds access");
        return;
    }
    if (idx.lo < 0.0) {
        warn(loc, "AURA-W-BOUNDS",
             "array index lower bound " + std::to_string(static_cast<std::int64_t>(idx.lo)) +
             " is below 0");
    }
    if (idx.hi >= static_cast<double>(size)) {
        warn(loc, "AURA-W-BOUNDS",
             "array index upper bound " + std::to_string(static_cast<std::int64_t>(idx.hi)) +
             " >= array length " + std::to_string(size));
    }
}

// ── apply_block ──────────────────────────────────────────────
AbstractState IntervalEngine::apply_block(const BasicBlock& bb,
                                           AbstractState state) {
    for (const auto& ins : bb.instrs)
        apply_instr(ins, state);
    return state;
}

// ── refine_state ─────────────────────────────────────────────
// Refine the abstract state along the true or false edge of
// a CondBranch whose condition operand is `cond`.
// We look at the last BinOp instruction that produced `cond`
// to find the comparison kind and operands.
AbstractState IntervalEngine::refine_state(
    const AbstractState& state,
    const Operand& cond,
    bool true_branch,
    const CFG& cfg,
    std::uint32_t block_id) const
{
    AbstractState refined = state;

    // The condition operand is a temp variable (e.g. t3).
    // Walk back through the block's instructions to find
    // the BinOp that produced it.
    if (!cond.is_var()) return refined;

    const BasicBlock& bb = cfg.blocks[block_id];
    for (auto it = bb.instrs.rbegin(); it != bb.instrs.rend(); ++it) {
        const auto* binop = std::get_if<InstrBinOp>(&(*it));
        if (!binop || binop->dest != cond.name) continue;

        // Found the comparison instruction
        // Determine which operand is a variable and what the bound is
        bool lhs_is_var = binop->lhs.is_var();
        bool rhs_is_var = binop->rhs.is_var();

        if (!lhs_is_var && !rhs_is_var) return refined; // both constants

        std::string var_name;
        double      bound;
        bool        var_on_left; // true: var op bound, false: bound op var

        if (lhs_is_var && !rhs_is_var) {
            var_name    = binop->lhs.name;
            bound       = binop->rhs.ival != 0 || binop->rhs.kind == Operand::Kind::IntConst
                          ? static_cast<double>(binop->rhs.ival)
                          : binop->rhs.fval;
            var_on_left = true;
        } else if (!lhs_is_var && rhs_is_var) {
            var_name    = binop->rhs.name;
            bound       = binop->lhs.ival != 0 || binop->lhs.kind == Operand::Kind::IntConst
                          ? static_cast<double>(binop->lhs.ival)
                          : binop->lhs.fval;
            var_on_left = false;
        } else {
            return refined; // both vars — skip for now
        }

        // Look up the current abstract value of the variable
        auto it2 = state.find(var_name);
        if (it2 == state.end()) return refined;
        AbstractVal cur = it2->second;

        switch (binop->op) {
        case BinOp::NEq:
            // y != 0
            if (bound == 0.0)
                refined[var_name] = refine_neq_zero(cur, true_branch);
            break;
        case BinOp::Eq:
            // y == 0
            if (bound == 0.0)
                refined[var_name] = refine_eq_zero(cur, true_branch);
            break;
        case BinOp::Gt:
            if (var_on_left)
                // var > bound
                refined[var_name] = true_branch
                    ? refine_gt(cur, bound, false)
                    : refine_not_gt(cur, bound);
            else
                // bound > var  ↔  var < bound
                refined[var_name] = true_branch
                    ? refine_not_gt(cur, bound - 1.0)  // var < bound → var <= bound-1
                    : refine_gte(cur, bound, false);    // false: var >= bound
            break;
        case BinOp::GtEq:
            if (var_on_left)
                refined[var_name] = true_branch
                    ? refine_gte(cur, bound, false)
                    : refine_not_gte(cur, bound);
            else
                refined[var_name] = true_branch
                    ? refine_not_gte(cur, bound + 1.0)
                    : refine_gte(cur, bound + 1.0, false);
            break;
        case BinOp::Lt:
            if (var_on_left)
                // var < bound  ↔  NOT (var >= bound)
                refined[var_name] = true_branch
                    ? refine_not_gte(cur, bound)
                    : refine_gte(cur, bound, false);
            else
                refined[var_name] = true_branch
                    ? refine_gt(cur, bound, false)
                    : refine_not_gt(cur, bound);
            break;
        case BinOp::LtEq:
            if (var_on_left)
                refined[var_name] = true_branch
                    ? refine_not_gt(cur, bound)
                    : refine_gt(cur, bound, false);
            else
                refined[var_name] = true_branch
                    ? refine_gte(cur, bound, false)
                    : refine_not_gte(cur, bound);
            break;
        default:
            break;
        }
        break; // only process the most recent comparison
    }
    return refined;
}

// ── seed_entry ───────────────────────────────────────────────
// Scan the CFG's entry block for InstrInput instructions and
// quantity-annotated variable constraints from the SymbolTable.
AbstractState IntervalEngine::seed_entry(const CFG& cfg) {
    AbstractState st;

    // Seed from SymbolTable quantity annotations (§3.3)
    for (const auto& [name, sym] : m_sym.units()) {
        (void)name; // unused
    }
    // Walk the entire CFG for InstrInput to seed bounds
    // (also handled inline in apply_instr — this pre-seeds entry)
    // Quantity constraints: seed every quantity-annotated variable
    // The SymbolTable doesn't expose its scope maps publicly,
    // so we rely on apply_instr to seed input() values during solving.

    return st;
}

// ── analyse ──────────────────────────────────────────────────
void IntervalEngine::analyse(const CFG& cfg) {
    if (cfg.blocks.empty()) return;

    std::size_t n = cfg.blocks.size();
    m_states.assign(n, AbstractState{});
    m_visit_count.assign(n, 0);

    // ── Worklist (BFS order) ──────────────────────────────────
    std::queue<std::uint32_t> worklist;
    for (std::uint32_t i = 0; i < n; ++i) worklist.push(i);

    while (!worklist.empty()) {
        std::uint32_t bid = worklist.front(); worklist.pop();
        const BasicBlock& bb = cfg.blocks[bid];

        // Gather incoming state: join all predecessor exit states.
        // For simplicity we propagate the stored entry state forward.
        AbstractState entry = m_states[bid];

        // Apply transfer functions to get exit state
        AbstractState exit_st = apply_block(bb, entry);

        // Propagate to successors
        if (std::holds_alternative<TermJump>(bb.term)) {
            std::uint32_t succ = std::get<TermJump>(bb.term).target;
            if (succ < n) {
                AbstractState new_succ = m_states[succ];
                AbstractState joined   = new_succ;

                // Merge exit_st into successor's entry
                for (auto& [k, v] : exit_st) {
                    auto it = joined.find(k);
                    if (it == joined.end()) {
                        joined[k] = v;
                    } else {
                        ++m_visit_count[succ];
                        if (m_visit_count[succ] > WIDEN_THRESHOLD)
                            joined[k] = v.widen(it->second);
                        else
                            joined[k] = it->second.join(v);
                    }
                }

                if (joined != m_states[succ]) {
                    m_states[succ] = joined;
                    worklist.push(succ);
                }
            }
        } else if (std::holds_alternative<TermCondBranch>(bb.term)) {
            const auto& cb = std::get<TermCondBranch>(bb.term);

            for (bool branch : {true, false}) {
                std::uint32_t succ = branch ? cb.true_bb : cb.false_bb;
                if (succ >= n) continue;

                AbstractState refined = refine_state(exit_st, cb.cond,
                                                      branch, cfg, bid);

                AbstractState new_succ = m_states[succ];
                AbstractState joined   = new_succ;

                for (auto& [k, v] : refined) {
                    auto it = joined.find(k);
                    if (it == joined.end()) {
                        joined[k] = v;
                    } else {
                        ++m_visit_count[succ];
                        if (m_visit_count[succ] > WIDEN_THRESHOLD)
                            joined[k] = v.widen(it->second);
                        else
                            joined[k] = it->second.join(v);
                    }
                }

                if (joined != m_states[succ]) {
                    m_states[succ] = joined;
                    worklist.push(succ);
                }
            }
        }
    }

    // ── Safety scan over all blocks with their final states ───
    // Re-simulate each block from its converged entry state,
    // accumulating intra-block state to get correct intervals
    // at each instruction point.
    for (std::uint32_t bid = 0; bid < n; ++bid) {
        AbstractState cur = m_states[bid];

        for (const auto& ins : cfg.blocks[bid].instrs) {
            // Run safety checks BEFORE updating state (pre-state)
            std::visit([&](const auto& i) {
                using T = std::decay_t<decltype(i)>;
                if constexpr (std::is_same_v<T, InstrAssign>) {
                    // Check for NaN/inf float literal assignments
                    if (i.src.kind == Operand::Kind::FloatConst) {
                        check_nonfinite(i.src.fval, i.loc);
                    }
                }
                else if constexpr (std::is_same_v<T, InstrBinOp>) {
                    // Check float literal operands for non-finite values
                    if (i.lhs.kind == Operand::Kind::FloatConst)
                        check_nonfinite(i.lhs.fval, i.loc);
                    if (i.rhs.kind == Operand::Kind::FloatConst)
                        check_nonfinite(i.rhs.fval, i.loc);
                    if (i.op == BinOp::Div) {
                        AbstractVal rv = eval_operand(i.rhs, cur);
                        check_div(rv, i.loc);  // real source location
                    }
                    // Overflow check: applies only to int-typed operations.
                    if (i.is_int && (i.op == BinOp::Mul ||
                                     i.op == BinOp::Add ||
                                     i.op == BinOp::Sub)) {
                        AbstractVal lv = eval_operand(i.lhs, cur);
                        AbstractVal rv = eval_operand(i.rhs, cur);
                        AbstractVal result;
                        if (i.op == BinOp::Mul) result = abs_mul(lv, rv);
                        else if (i.op == BinOp::Add) result = abs_add(lv, rv);
                        else result = abs_sub(lv, rv);
                        check_overflow(result, i.loc);  // real source location
                    }
                } else if constexpr (std::is_same_v<T, InstrCall>) {
                    if (i.fn == BuiltinFn::Sqrt) {
                        AbstractVal arg = eval_operand(i.arg, cur);
                        check_sqrt(arg, i.loc);  // real source location
                    }
                }
            }, ins);
            // Then advance the intra-block state
            apply_instr(ins, cur);
        }
    }
}

} // namespace aura
