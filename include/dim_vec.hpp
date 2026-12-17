#pragma once
// ============================================================
//  dim_vec.hpp  —  Phase 4: SI dimensional exponent vector
//
//  A DimVec is a 7-element integer array [M, L, T, I, Θ, N, J]
//  representing the dimensional signature of any PHYSIX value.
//
//  Indices (§3.1 of spec):
//    0  M  Mass
//    1  L  Length
//    2  T  Time
//    3  I  Electric current
//    4  Θ  Thermodynamic temperature
//    5  N  Amount of substance
//    6  J  Luminous intensity
//
//  Dimensionless = all zeros.
// ============================================================

#include <array>
#include <string>

namespace aura {

using DimVec = std::array<int, 7>;

// ── Constant dimension vectors ────────────────────────────────
inline constexpr DimVec DIM_DIMENSIONLESS = {0,0,0,0,0,0,0};
inline constexpr DimVec DIM_MASS          = {1,0,0,0,0,0,0};
inline constexpr DimVec DIM_LENGTH        = {0,1,0,0,0,0,0};
inline constexpr DimVec DIM_TIME          = {0,0,1,0,0,0,0};
inline constexpr DimVec DIM_CURRENT       = {0,0,0,1,0,0,0};
inline constexpr DimVec DIM_TEMPERATURE   = {0,0,0,0,1,0,0};
inline constexpr DimVec DIM_AMOUNT        = {0,0,0,0,0,1,0};
inline constexpr DimVec DIM_LUMINOSITY    = {0,0,0,0,0,0,1};

// Derived dimensions used by quantity constraints (§3.3):
//   resistance: M L² T⁻³ I⁻²
inline constexpr DimVec DIM_RESISTANCE    = {1, 2,-3,-2, 0, 0, 0};
//   speed:      L T⁻¹
inline constexpr DimVec DIM_SPEED         = {0, 1,-1, 0, 0, 0, 0};

// ── Dimensional algebra operations ───────────────────────────

// Add (multiplication of physical quantities)
inline DimVec dim_add(const DimVec& a, const DimVec& b) {
    return {a[0]+b[0], a[1]+b[1], a[2]+b[2], a[3]+b[3],
            a[4]+b[4], a[5]+b[5], a[6]+b[6]};
}

// Subtract (division of physical quantities)
inline DimVec dim_sub(const DimVec& a, const DimVec& b) {
    return {a[0]-b[0], a[1]-b[1], a[2]-b[2], a[3]-b[3],
            a[4]-b[4], a[5]-b[5], a[6]-b[6]};
}

// Scale by integer n (integer exponentiation)
inline DimVec dim_scale(const DimVec& a, int n) {
    return {a[0]*n, a[1]*n, a[2]*n, a[3]*n,
            a[4]*n, a[5]*n, a[6]*n};
}

// Check whether all exponents are even (required for sqrt)
inline bool dim_all_even(const DimVec& a) {
    for (int x : a) if (x % 2 != 0) return false;
    return true;
}

// Halve each exponent (sqrt result)
inline DimVec dim_sqrt(const DimVec& a) {
    return {a[0]/2, a[1]/2, a[2]/2, a[3]/2,
            a[4]/2, a[5]/2, a[6]/2};
}

// ── Helpers ───────────────────────────────────────────────────

// Human-readable representation, e.g. "M^1 L^2 T^-3 I^-2"
// (omits zero exponents)
std::string dim_to_string(const DimVec& d);

// Return the token-kind name of the quantity whose expected
// dimension matches d, or "" if none.
const char* dim_quantity_name(const DimVec& d);

} // namespace aura
