// ============================================================
//  dim_vec.cpp  —  Phase 4: DimVec helpers
// ============================================================

#include "dim_vec.hpp"
#include <sstream>

namespace aura {

// ── dim_to_string ────────────────────────────────────────────
std::string dim_to_string(const DimVec& d) {
    static const char* names[] = {"M","L","T","I","Θ","N","J"};
    std::ostringstream os;
    bool first = true;
    for (int i = 0; i < 7; ++i) {
        if (d[i] == 0) continue;
        if (!first) os << ' ';
        os << names[i];
        if (d[i] != 1) os << '^' << d[i];
        first = false;
    }
    if (first) os << "dimensionless";
    return os.str();
}

// ── dim_quantity_name ────────────────────────────────────────
const char* dim_quantity_name(const DimVec& d) {
    if (d == DIM_MASS)        return "mass";
    if (d == DIM_RESISTANCE)  return "resistance";
    if (d == DIM_TEMPERATURE) return "kelvin_temp";
    if (d == DIM_SPEED)       return "speed_of_light";
    if (d == DIM_TIME)        return "elapsed_time";
    return "";
}

} // namespace aura
