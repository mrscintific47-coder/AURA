#pragma once
// ============================================================
//  interval.hpp  —  Phase 6: Abstract interval domain
//
//  An AbstractVal represents the abstract value of a variable:
//
//    Bottom (⊥)   — unreachable / not yet seen
//    Interval     — [lo, hi] with optional excludes_zero flag
//    Top (⊤)      — unconstrained [-∞, +∞]
//
//  The excludes_zero flag is set by y != 0 branch refinement
//  to suppress false AURA-W-DIVZERO warnings on guarded code.
//
//  Spec §4.1–4.4.
// ============================================================

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>

namespace aura {

// ── Infinity sentinels ───────────────────────────────────────
inline constexpr double NEG_INF = -std::numeric_limits<double>::infinity();
inline constexpr double POS_INF =  std::numeric_limits<double>::infinity();

// ── AbstractVal ──────────────────────────────────────────────
struct AbstractVal {
    enum class Kind { Bottom, Interval, Top };

    Kind   kind          = Kind::Bottom;
    double lo            = 0.0;
    double hi            = 0.0;
    bool   excludes_zero = false; // only meaningful for Interval

    // ── Factories ──────────────────────────────────────
    static AbstractVal bottom() {
        AbstractVal v; v.kind = Kind::Bottom; return v;
    }
    static AbstractVal top() {
        AbstractVal v; v.kind = Kind::Top;
        v.lo = NEG_INF; v.hi = POS_INF;
        return v;
    }
    static AbstractVal interval(double lo, double hi,
                                 bool exc_zero = false) {
        AbstractVal v;
        v.kind          = Kind::Interval;
        v.lo            = lo;
        v.hi            = hi;
        v.excludes_zero = exc_zero;
        return v;
    }
    static AbstractVal constant(double c) {
        return interval(c, c, c != 0.0);
    }

    bool is_bottom()   const { return kind == Kind::Bottom; }
    bool is_top()      const { return kind == Kind::Top; }
    bool is_interval() const { return kind == Kind::Interval; }

    // Does the interval contain zero?
    bool contains_zero() const {
        if (is_bottom()) return false;
        if (excludes_zero) return false;
        return lo <= 0.0 && hi >= 0.0;
    }

    // ── Lattice join (⊔) §4.3 ────────────────────────
    // [a,b] ⊔ [c,d] = [min(a,c), max(b,d)]
    // excludes_zero preserved only if both exclude zero
    AbstractVal join(const AbstractVal& other) const {
        if (is_bottom()) return other;
        if (other.is_bottom()) return *this;
        if (is_top() || other.is_top()) return top();

        return interval(
            std::min(lo, other.lo),
            std::max(hi, other.hi),
            excludes_zero && other.excludes_zero
        );
    }

    // ── Widening (∇) §4.4 ────────────────────────────
    // After threshold iterations, unstable bounds jump to ±∞
    AbstractVal widen(const AbstractVal& prev) const {
        if (prev.is_bottom()) return *this;
        if (is_bottom())      return prev;
        double new_lo = (lo < prev.lo) ? NEG_INF : lo;
        double new_hi = (hi > prev.hi) ? POS_INF : hi;
        return interval(new_lo, new_hi, excludes_zero && prev.excludes_zero);
    }

    bool operator==(const AbstractVal& o) const {
        if (kind != o.kind) return false;
        if (is_bottom()) return true;
        if (is_top())    return true;
        return lo == o.lo && hi == o.hi && excludes_zero == o.excludes_zero;
    }
    bool operator!=(const AbstractVal& o) const { return !(*this == o); }

    std::string to_string() const;
};

// ── Transfer functions §4.2 ──────────────────────────────────

AbstractVal abs_add (const AbstractVal& a, const AbstractVal& b);
AbstractVal abs_sub (const AbstractVal& a, const AbstractVal& b);
AbstractVal abs_mul (const AbstractVal& a, const AbstractVal& b);
// Division: returns result interval (caller checks contains_zero)
AbstractVal abs_div (const AbstractVal& a, const AbstractVal& b);
AbstractVal abs_neg (const AbstractVal& a);
AbstractVal abs_sqrt(const AbstractVal& a);

// Branch refinement §4.3
// Refine `val` for the TRUE  branch of `val > k`
AbstractVal refine_gt (const AbstractVal& val, double k, bool is_int);
// Refine `val` for the FALSE branch of `val > k`
AbstractVal refine_not_gt(const AbstractVal& val, double k);
// Refine `val` for the TRUE  branch of `val >= k`
AbstractVal refine_gte(const AbstractVal& val, double k, bool is_int);
// Refine `val` for the FALSE branch of `val >= k`
AbstractVal refine_not_gte(const AbstractVal& val, double k);
// Refine for y != 0 (true branch → excludes_zero = true)
AbstractVal refine_neq_zero(const AbstractVal& val, bool true_branch);
// Refine for y == 0 (true branch → [0,0])
AbstractVal refine_eq_zero (const AbstractVal& val, bool true_branch);

} // namespace aura
