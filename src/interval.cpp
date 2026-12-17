// ============================================================
//  interval.cpp  —  Phase 6: Interval transfer functions
// ============================================================

#include "interval.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace aura {

// ── to_string ────────────────────────────────────────────────
std::string AbstractVal::to_string() const {
    if (is_bottom()) return "⊥";
    if (is_top())    return "⊤";
    std::ostringstream os;
    os << "[";
    if (lo == NEG_INF) os << "-∞"; else os << lo;
    os << ", ";
    if (hi == POS_INF) os << "+∞"; else os << hi;
    os << "]";
    if (excludes_zero) os << "\\{0}";
    return os.str();
}

// ── Helper: safe multiply avoiding inf*0 ─────────────────────
static double smul(double a, double b) {
    if ((a == 0.0 || b == 0.0) &&
        !std::isinf(a) && !std::isinf(b)) return 0.0;
    return a * b;
}

// ── Transfer functions ───────────────────────────────────────

// [a,b] + [c,d] = [a+c, b+d]
AbstractVal abs_add(const AbstractVal& a, const AbstractVal& b) {
    if (a.is_bottom() || b.is_bottom()) return AbstractVal::bottom();
    return AbstractVal::interval(a.lo + b.lo, a.hi + b.hi);
}

// [a,b] - [c,d] = [a-d, b-c]
AbstractVal abs_sub(const AbstractVal& a, const AbstractVal& b) {
    if (a.is_bottom() || b.is_bottom()) return AbstractVal::bottom();
    return AbstractVal::interval(a.lo - b.hi, a.hi - b.lo);
}

// [a,b] * [c,d] = [min(ac,ad,bc,bd), max(ac,ad,bc,bd)]
AbstractVal abs_mul(const AbstractVal& a, const AbstractVal& b) {
    if (a.is_bottom() || b.is_bottom()) return AbstractVal::bottom();
    double ac = smul(a.lo,b.lo), ad = smul(a.lo,b.hi);
    double bc = smul(a.hi,b.lo), bd = smul(a.hi,b.hi);
    return AbstractVal::interval(
        std::min({ac,ad,bc,bd}),
        std::max({ac,ad,bc,bd})
    );
}

// [a,b] / [c,d]: check for zero in divisor; compute endpoint quotient
AbstractVal abs_div(const AbstractVal& a, const AbstractVal& b) {
    if (a.is_bottom() || b.is_bottom()) return AbstractVal::bottom();
    // If divisor contains 0 and doesn't exclude it, result is ⊤
    if (b.contains_zero())
        return AbstractVal::top();
    // Safe division: endpoints
    auto safe_div = [](double x, double y) -> double {
        if (y == 0.0) return (x >= 0) ? POS_INF : NEG_INF;
        return x / y;
    };
    double alo=a.lo, ahi=a.hi, blo=b.lo, bhi=b.hi;
    double v1=safe_div(alo,blo), v2=safe_div(alo,bhi);
    double v3=safe_div(ahi,blo), v4=safe_div(ahi,bhi);
    return AbstractVal::interval(
        std::min({v1,v2,v3,v4}),
        std::max({v1,v2,v3,v4})
    );
}

// -[a,b] = [-b,-a]
AbstractVal abs_neg(const AbstractVal& a) {
    if (a.is_bottom()) return AbstractVal::bottom();
    if (a.is_top())    return AbstractVal::top();
    return AbstractVal::interval(-a.hi, -a.lo, a.excludes_zero);
}

// sqrt([a,b]): requires a >= 0
AbstractVal abs_sqrt(const AbstractVal& a) {
    if (a.is_bottom()) return AbstractVal::bottom();
    double lo = (a.lo < 0.0) ? 0.0 : std::sqrt(a.lo);
    double hi = (a.hi == POS_INF) ? POS_INF : std::sqrt(a.hi);
    return AbstractVal::interval(lo, hi);
}

// ── Branch refinement ────────────────────────────────────────

// TRUE branch of val > k (int: k+1; float: bump is epsilon)
AbstractVal refine_gt(const AbstractVal& val, double k, bool is_int) {
    if (val.is_bottom()) return val;
    double new_lo = is_int ? (k + 1.0) : k; // open bound for float
    if (val.hi < new_lo) return AbstractVal::bottom();
    return AbstractVal::interval(
        std::max(val.lo, new_lo), val.hi, val.excludes_zero
    );
}

// FALSE branch of val > k → val <= k
AbstractVal refine_not_gt(const AbstractVal& val, double k) {
    if (val.is_bottom()) return val;
    if (val.lo > k) return AbstractVal::bottom();
    return AbstractVal::interval(val.lo, std::min(val.hi, k),
                                  val.excludes_zero);
}

// TRUE branch of val >= k
AbstractVal refine_gte(const AbstractVal& val, double k, bool /*is_int*/) {
    if (val.is_bottom()) return val;
    if (val.hi < k) return AbstractVal::bottom();
    return AbstractVal::interval(
        std::max(val.lo, k), val.hi, val.excludes_zero
    );
}

// FALSE branch of val >= k → val < k (int: val <= k-1)
AbstractVal refine_not_gte(const AbstractVal& val, double k) {
    if (val.is_bottom()) return val;
    if (val.lo >= k) return AbstractVal::bottom();
    return AbstractVal::interval(val.lo, std::min(val.hi, k - 1.0),
                                  val.excludes_zero);
}

// y != 0:  true branch → excludes_zero = true
//          false branch → [0,0]
AbstractVal refine_neq_zero(const AbstractVal& val, bool true_branch) {
    if (val.is_bottom()) return val;
    if (true_branch) {
        AbstractVal r = val;
        r.excludes_zero = true;
        return r;
    }
    // false branch: y == 0
    return AbstractVal::interval(0.0, 0.0, false);
}

// y == 0:  true branch → [0,0]
//          false branch → excludes_zero = true
AbstractVal refine_eq_zero(const AbstractVal& val, bool true_branch) {
    return refine_neq_zero(val, !true_branch);
}

} // namespace aura
