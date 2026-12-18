#!/usr/bin/env bash
# Generates all Phase 8 benchmark .phx files
# Run once from the AURA root: bash benchmarks/make_benchmarks.sh
set -e
cd "$(dirname "$0")"

# ── MECHANICS ────────────────────────────────────────────────
cat > mechanics/01_velocity.phx << 'EOF'
// EXPECT: safe
// v = d / t  (t seeded [1,100] — strictly positive)
t: elapsed_time = input(1, 100) second;
d = input(0, 1000) metre;
v = d / t;
print(v);
EOF

cat > mechanics/02_velocity_divzero.phx << 'EOF'
// EXPECT: divzero
// t can be 0 when no quantity annotation
t = input(0, 100) second;
d = input(0, 1000) metre;
v = d / t;
print(v);
EOF

cat > mechanics/03_acceleration.phx << 'EOF'
// EXPECT: safe
// a = Δv / Δt (Δt > 0)
dt: elapsed_time = input(1, 50) second;
dv = input(-100, 100);
a = dv / dt;
print(a);
EOF

cat > mechanics/04_kinetic_energy.phx << 'EOF'
// EXPECT: safe
// KE = 0.5 * m * v^2
m: mass = input(1, 100) kilogram;
v = input(0, 50);
ke = m * v * v;
print(ke);
EOF

cat > mechanics/05_momentum.phx << 'EOF'
// EXPECT: safe
// p = m * v
m: mass = input(1, 100) kilogram;
v = input(-50, 50);
p = m * v;
print(p);
EOF

cat > mechanics/06_gravitational_pe.phx << 'EOF'
// EXPECT: safe
// PE = m * g * h
g = 9.81;
m: mass = input(1, 200) kilogram;
h = input(0, 100);
pe = m * g * h;
print(pe);
EOF

cat > mechanics/07_free_fall.phx << 'EOF'
// EXPECT: safe
// v = sqrt(2 * g * h)
g = 9.81;
h = input(0, 100);
arg = 2.0 * g * h;
v = sqrt(arg);
print(v);
EOF

cat > mechanics/08_free_fall_neg.phx << 'EOF'
// EXPECT: neg-sqrt
// v = sqrt(signed height — could be negative)
h = input(-10, 100);
arg = 2.0 * 9.81 * h;
v = sqrt(arg);
print(v);
EOF

cat > mechanics/09_projectile_range.phx << 'EOF'
// EXPECT: safe
// R = v0^2 * sin(2*theta) / g   (approximate: use 0 for sin)
v0 = input(1, 100);
g = 9.81;
angle = 0.0;
s = sin(angle);
range = v0 * v0 * s / g;
print(range);
EOF

cat > mechanics/10_centripetal.phx << 'EOF'
// EXPECT: safe
// a = v^2 / r  (r > 0)
r = input(1, 50);
v = input(0, 30);
a = v * v / r;
print(a);
EOF

cat > mechanics/11_centripetal_divzero.phx << 'EOF'
// EXPECT: divzero
// r might be 0
r = input(0, 50);
v = input(0, 30);
a = v * v / r;
print(a);
EOF

cat > mechanics/12_power.phx << 'EOF'
// EXPECT: safe
// P = W / t
w = input(0, 1000);
t: elapsed_time = input(1, 60) second;
p = w / t;
print(p);
EOF

cat > mechanics/13_density.phx << 'EOF'
// EXPECT: safe
// rho = m / V (V > 0)
m: mass = input(1, 1000) kilogram;
vol = input(1, 100);
rho = m / vol;
print(rho);
EOF

cat > mechanics/14_torque.phx << 'EOF'
// EXPECT: safe
// tau = F * r * sin(theta)
f = input(0, 500);
r = input(0, 10);
theta = 0.785398;
s = sin(theta);
tau = f * r * s;
print(tau);
EOF

cat > mechanics/15_work.phx << 'EOF'
// EXPECT: safe
// W = F * d * cos(theta)
f = input(0, 1000);
d = input(0, 100);
theta = 0.0;
c = cos(theta);
w = f * d * c;
print(w);
EOF

# ── THERMODYNAMICS ───────────────────────────────────────────
cat > thermodynamics/01_ideal_gas.phx << 'EOF'
// EXPECT: safe
// P = n * R * T / V  (T > 0, V > 0)
n = input(1, 10);
R_gas = 8.314;
T: kelvin_temp = input(100, 500) kelvin;
V = input(1, 100);
P = n * R_gas * T / V;
print(P);
EOF

cat > thermodynamics/02_ideal_gas_divzero.phx << 'EOF'
// EXPECT: divzero
// V might be 0
n = 1.0;
R_gas = 8.314;
T = input(100, 500);
V = input(0, 100);
P = n * R_gas * T / V;
print(P);
EOF

cat > thermodynamics/03_heat_capacity.phx << 'EOF'
// EXPECT: safe
// Q = m * c * dT
m: mass = input(1, 50) kilogram;
c_p = 4186.0;
dT = input(0, 100);
Q = m * c_p * dT;
print(Q);
EOF

cat > thermodynamics/04_thermal_efficiency.phx << 'EOF'
// EXPECT: safe
// eta = 1 - T_cold / T_hot  (T_hot > 0)
T_hot: kelvin_temp = input(500, 1000) kelvin;
T_cold: kelvin_temp = input(200, 400) kelvin;
eta = 1.0 - T_cold / T_hot;
print(eta);
EOF

cat > thermodynamics/05_thermal_efficiency_divzero.phx << 'EOF'
// EXPECT: divzero
// T_hot unguarded
T_hot = input(0, 1000);
T_cold = input(200, 400);
eta = 1.0 - T_cold / T_hot;
print(eta);
EOF

cat > thermodynamics/06_stefan_boltzmann.phx << 'EOF'
// EXPECT: safe
// P = sigma * A * T^4
sigma = 5.67e-8;
A = input(1, 10);
T: kelvin_temp = input(300, 6000) kelvin;
T2 = T * T;
T4 = T2 * T2;
P = sigma * A * T4;
print(P);
EOF

cat > thermodynamics/07_entropy.phx << 'EOF'
// EXPECT: safe
// dS = Q / T
Q = input(100, 10000);
T: kelvin_temp = input(100, 1000) kelvin;
dS = Q / T;
print(dS);
EOF

cat > thermodynamics/08_expansion_work.phx << 'EOF'
// EXPECT: safe
// W = P * dV (adiabatic expansion)
P = input(100000, 500000);
dV = input(0, 10);
W = P * dV;
print(W);
EOF

cat > thermodynamics/09_specific_heat_ratio.phx << 'EOF'
// EXPECT: safe
// gamma = Cp / Cv  (Cv > 0)
Cp = input(1, 100);
Cv = input(1, 50);
gamma = Cp / Cv;
print(gamma);
EOF

cat > thermodynamics/10_conduction.phx << 'EOF'
// EXPECT: safe
// Q = k * A * dT / L  (L > 0)
k = input(1, 500);
A = input(0, 10);
dT = input(0, 100);
L = input(1, 10);
Q = k * A * dT / L;
print(Q);
EOF

# ── ELECTROMAGNETISM ─────────────────────────────────────────
cat > electromagnetism/01_ohms_law.phx << 'EOF'
// EXPECT: safe
// I = V / R  (R > 0)
R: resistance = input(1, 1000) ohm;
V = input(0, 240);
I = V / R;
print(I);
EOF

cat > electromagnetism/02_ohms_law_divzero.phx << 'EOF'
// EXPECT: divzero
// R without quantity annotation
R = input(0, 1000);
V = input(0, 240);
I = V / R;
print(I);
EOF

cat > electromagnetism/03_power_dissipation.phx << 'EOF'
// EXPECT: safe
// P = I^2 * R
R: resistance = input(1, 1000) ohm;
I = input(0, 10);
P = I * I * R;
print(P);
EOF

cat > electromagnetism/04_capacitor_energy.phx << 'EOF'
// EXPECT: safe
// E = 0.5 * C * V^2
C = input(1, 1000);
V = input(0, 100);
E = C * V * V;
print(E);
EOF

cat > electromagnetism/05_magnetic_force.phx << 'EOF'
// EXPECT: safe
// F = q * v * B * sin(theta)
q = input(1, 100);
v = input(0, 1000);
B = input(0, 10);
theta = 1.5707963;
s = sin(theta);
F = q * v * B * s;
print(F);
EOF

cat > electromagnetism/06_faraday.phx << 'EOF'
// EXPECT: safe
// EMF = -N * dPhi / dt  (dt > 0)
N = input(1, 1000);
dPhi = input(-10, 10);
dt: elapsed_time = input(1, 100) second;
EMF = N * dPhi / dt;
print(EMF);
EOF

cat > electromagnetism/07_capacitor_charge.phx << 'EOF'
// EXPECT: safe
// Q = C * V
C = input(1, 1000);
V = input(0, 240);
Q = C * V;
print(Q);
EOF

cat > electromagnetism/08_biot_savart.phx << 'EOF'
// EXPECT: safe
// B = mu0 * I / (2 * pi * r)  (r > 0)
mu0 = 1.25663706e-6;
I = input(0, 100);
r = input(1, 100);
B = mu0 * I / (2.0 * pi * r);
print(B);
EOF

cat > electromagnetism/09_biot_savart_divzero.phx << 'EOF'
// EXPECT: divzero
// r can be 0
mu0 = 1.25663706e-6;
I = input(0, 100);
r = input(0, 100);
B = mu0 * I / (2.0 * pi * r);
print(B);
EOF

cat > electromagnetism/10_lc_resonance.phx << 'EOF'
// EXPECT: safe
// omega = 1 / sqrt(L * C)  (L,C > 0)
L = input(1, 1000);
C = input(1, 1000);
LC = L * C;
omega = 1.0 / sqrt(LC);
print(omega);
EOF

cat > electromagnetism/11_solenoid.phx << 'EOF'
// EXPECT: safe
// B = mu0 * n * I
mu0 = 1.25663706e-6;
n = input(100, 10000);
I = input(0, 50);
B = mu0 * n * I;
print(B);
EOF

cat > electromagnetism/12_electric_field.phx << 'EOF'
// EXPECT: safe
// E = k * q / r^2  (r > 0)
k = 8.99e9;
q = input(1, 100);
r = input(1, 100);
E = k * q / (r * r);
print(E);
EOF

# ── WAVES ─────────────────────────────────────────────────────
cat > waves/01_wave_speed.phx << 'EOF'
// EXPECT: safe
// v = f * lambda  (f > 0)
f = input(1, 10000);
lam = input(1, 1000);
v = f * lam;
print(v);
EOF

cat > waves/02_period.phx << 'EOF'
// EXPECT: safe
// T = 1 / f  (f > 0)
f = input(1, 10000);
T = 1.0 / f;
print(T);
EOF

cat > waves/03_period_divzero.phx << 'EOF'
// EXPECT: divzero
// f could be 0
f = input(0, 10000);
T = 1.0 / f;
print(T);
EOF

cat > waves/04_doppler.phx << 'EOF'
// EXPECT: safe
// f_obs = f_src * (v + v_obs) / (v + v_src)  (denominator > 0)
f_src = input(100, 10000);
v_sound = 343.0;
v_obs = input(0, 50);
v_src = input(0, 50);
num = v_sound + v_obs;
den = v_sound + v_src;
f_obs = f_src * num / den;
print(f_obs);
EOF

cat > waves/05_standing_wave.phx << 'EOF'
// EXPECT: safe
// lambda_n = 2L / n  (n > 0)
L = input(1, 10);
n = input(1, 10);
lam = 2.0 * L / n;
print(lam);
EOF

cat > waves/06_intensity.phx << 'EOF'
// EXPECT: safe
// I = P / (4 * pi * r^2)  (r > 0)
P = input(1, 1000);
r = input(1, 100);
area = 4.0 * pi * r * r;
intensity = P / area;
print(intensity);
EOF

cat > waves/07_intensity_divzero.phx << 'EOF'
// EXPECT: divzero
// r might be 0
P = input(1, 1000);
r = input(0, 100);
area = 4.0 * pi * r * r;
intensity = P / area;
print(intensity);
EOF

cat > waves/08_pendulum.phx << 'EOF'
// EXPECT: safe
// T = 2*pi*sqrt(L/g)
L = input(1, 10);
g = 9.81;
ratio = L / g;
T = 2.0 * pi * sqrt(ratio);
print(T);
EOF

cat > waves/09_spring_mass.phx << 'EOF'
// EXPECT: safe
// omega = sqrt(k/m)
k = input(1, 10000);
m: mass = input(1, 100) kilogram;
ratio = k / m;
omega = sqrt(ratio);
print(omega);
EOF

cat > waves/10_beats.phx << 'EOF'
// EXPECT: safe
// f_beat = |f1 - f2|
f1 = input(400, 500);
f2 = input(405, 510);
delta = f1 - f2;
print(delta);
EOF

# ── OPTICS ───────────────────────────────────────────────────
cat > optics/01_snells_law.phx << 'EOF'
// EXPECT: safe
// n1 * sin(t1) = n2 * sin(t2)   — compute refracted angle
n1 = input(1, 2);
theta1 = input(0, 1);
s1 = sin(theta1);
ratio = n1 * s1;
print(ratio);
EOF

cat > optics/02_thin_lens.phx << 'EOF'
// EXPECT: safe
// 1/f = 1/do + 1/di  — compute image distance
// Use 1/f - 1/do = 1/di  (f > 0, do > 0)
f = input(1, 100);
do_ = input(1, 1000);
inv_f = 1.0 / f;
inv_do = 1.0 / do_;
inv_di = inv_f - inv_do;
print(inv_di);
EOF

cat > optics/03_thin_lens_divzero.phx << 'EOF'
// EXPECT: divzero
// f or do may be 0
f = input(0, 100);
do_ = input(0, 1000);
inv_f = 1.0 / f;
print(inv_f);
EOF

cat > optics/04_magnification.phx << 'EOF'
// EXPECT: safe
// M = -di / do  (do > 0)
di = input(-100, 100);
do_ = input(1, 1000);
M = di / do_;
print(M);
EOF

cat > optics/05_bragg.phx << 'EOF'
// EXPECT: safe
// 2 * d * sin(theta) = n * lambda  — compute d
n = input(1, 5);
lam = input(1, 1000);
theta = input(0, 1);
s = sin(theta);
d = n * lam / (2.0 * s);
print(d);
EOF

cat > optics/06_diffraction.phx << 'EOF'
// EXPECT: safe
// y = m * lambda * L / d  (d > 0)
m = input(1, 10);
lam = 500.0;
L = input(100, 1000);
d = input(1, 10);
y = m * lam * L / d;
print(y);
EOF

# ── FLUID DYNAMICS ───────────────────────────────────────────
cat > fluid_dynamics/01_bernoulli.phx << 'EOF'
// EXPECT: safe
// P + 0.5*rho*v^2 + rho*g*h = const
// Compute dynamic pressure component
rho = input(1, 1000);
v = input(0, 100);
dp = rho * v * v;
print(dp);
EOF

cat > fluid_dynamics/02_flow_rate.phx << 'EOF'
// EXPECT: safe
// Q = A * v
A = input(1, 100);
v = input(0, 50);
Q = A * v;
print(Q);
EOF

cat > fluid_dynamics/03_reynolds.phx << 'EOF'
// EXPECT: safe
// Re = rho * v * L / mu  (mu > 0)
rho = input(1, 1000);
v = input(0, 100);
L = input(1, 100);
mu = input(1, 1000);
Re = rho * v * L / mu;
print(Re);
EOF

cat > fluid_dynamics/04_reynolds_divzero.phx << 'EOF'
// EXPECT: divzero
// mu unguarded
rho = input(1, 1000);
v = input(0, 100);
L = input(1, 100);
mu = input(0, 1000);
Re = rho * v * L / mu;
print(Re);
EOF

cat > fluid_dynamics/05_buoyancy.phx << 'EOF'
// EXPECT: safe
// F_b = rho * g * V
rho = input(1, 2000);
g = 9.81;
V = input(1, 1000);
Fb = rho * g * V;
print(Fb);
EOF

cat > fluid_dynamics/06_poiseuille.phx << 'EOF'
// EXPECT: safe
// Q = pi * r^4 * dP / (8 * mu * L)  (mu, L > 0)
r = input(1, 100);
dP = input(0, 100000);
mu = input(1, 1000);
L = input(1, 1000);
num = pi * r * r * r * r * dP;
den = 8.0 * mu * L;
Q = num / den;
print(Q);
EOF

# ── NUCLEAR ──────────────────────────────────────────────────
cat > nuclear/01_radioactive_decay.phx << 'EOF'
// EXPECT: safe
// N(t) = N0 * e^(-lambda*t)  — just compute lambda*t
lam = input(1, 100);
t: elapsed_time = input(0, 1000) second;
exponent = lam * t;
print(exponent);
EOF

cat > nuclear/02_half_life.phx << 'EOF'
// EXPECT: safe
// t_half = ln(2) / lambda  (lambda > 0)
lam = input(1, 1000);
ln2 = 0.693147;
t_half = ln2 / lam;
print(t_half);
EOF

cat > nuclear/03_half_life_divzero.phx << 'EOF'
// EXPECT: divzero
// lambda unguarded
lam = input(0, 1000);
ln2 = 0.693147;
t_half = ln2 / lam;
print(t_half);
EOF

cat > nuclear/04_binding_energy.phx << 'EOF'
// EXPECT: safe
// E = delta_m * c^2
delta_m: mass = input(1, 1000) kilogram;
c: speed_of_light = input(299792458, 299792458);
E = delta_m * c * c;
print(E);
EOF

cat > nuclear/05_activity.phx << 'EOF'
// EXPECT: safe
// A = lambda * N
lam = input(1, 1000);
N = input(1000, 1000000);
A = lam * N;
print(A);
EOF

# ── ARRAYS ───────────────────────────────────────────────────
cat > arrays/01_safe_array_read.phx << 'EOF'
// EXPECT: safe
// Fixed-size array, constant index
data = arr[10];
data[0] = 1.0;
x = data[0];
print(x);
EOF

cat > arrays/02_safe_array_bounded.phx << 'EOF'
// EXPECT: safe
// Index always in [0, 4]
data = arr[5];
i = input(0, 4);
data[i] = 42.0;
x = data[i];
print(x);
EOF

cat > arrays/03_array_oob.phx << 'EOF'
// EXPECT: bounds
// Index [0, 10] but array size 5
data = arr[5];
i = input(0, 10);
x = data[i];
print(x);
EOF

cat > arrays/04_array_neg_index.phx << 'EOF'
// EXPECT: bounds
// Index can go negative
data = arr[5];
i = input(-3, 4);
data[i] = 1.0;
print(i);
EOF

cat > arrays/05_array_accumulate.phx << 'EOF'
// EXPECT: safe
// Accumulate 5 samples
samples = arr[5];
samples[0] = input(0, 100);
samples[1] = input(0, 100);
samples[2] = input(0, 100);
samples[3] = input(0, 100);
samples[4] = input(0, 100);
sum = samples[0] + samples[1] + samples[2] + samples[3] + samples[4];
avg = sum / 5.0;
print(avg);
EOF

cat > arrays/06_temperature_array.phx << 'EOF'
// EXPECT: safe
// Store temperature measurements
temps = arr[3];
temps[0] = input(200, 500);
temps[1] = input(200, 500);
temps[2] = input(200, 500);
avg = (temps[0] + temps[1] + temps[2]) / 3.0;
print(avg);
EOF

cat > arrays/07_voltage_divider.phx << 'EOF'
// EXPECT: safe
// V_out = V_in * R2 / (R1 + R2)
R1: resistance = input(100, 10000) ohm;
R2: resistance = input(100, 10000) ohm;
V_in = input(1, 24);
denom = R1 + R2;
V_out = V_in * R2 / denom;
print(V_out);
EOF

cat > arrays/08_array_physics_samples.phx << 'EOF'
// EXPECT: safe
// 4 velocity samples, compute average
vels = arr[4];
vels[0] = input(0, 50);
vels[1] = input(0, 50);
vels[2] = input(0, 50);
vels[3] = input(0, 50);
sum = vels[0] + vels[1] + vels[2] + vels[3];
avg = sum / 4.0;
print(avg);
EOF

# ── FUNCTIONS ────────────────────────────────────────────────
cat > functions/01_kinetic_energy_fn.phx << 'EOF'
// EXPECT: safe
fn kinetic_energy(m, v) {
    ke = m * v * v;
    return ke;
}
mass_val: mass = input(1, 100) kilogram;
vel_val = input(0, 50);
result = kinetic_energy(mass_val, vel_val);
print(result);
EOF

cat > functions/02_ohms_fn.phx << 'EOF'
// EXPECT: safe
fn current(V, R) {
    I = V / R;
    return I;
}
R_val: resistance = input(10, 1000) ohm;
V_val = input(0, 240);
I_val = current(V_val, R_val);
print(I_val);
EOF

cat > functions/03_sqrt_fn.phx << 'EOF'
// EXPECT: safe
fn speed_from_ke(ke, m) {
    ratio = ke / m;
    v = sqrt(ratio);
    return v;
}
ke_val = input(0, 10000);
m_val: mass = input(1, 100) kilogram;
v_val = speed_from_ke(ke_val, m_val);
print(v_val);
EOF

cat > functions/04_period_fn.phx << 'EOF'
// EXPECT: safe
fn pendulum_period(L) {
    g = 9.81;
    ratio = L / g;
    T = 2.0 * pi * sqrt(ratio);
    return T;
}
L_val = input(1, 10);
T_val = pendulum_period(L_val);
print(T_val);
EOF

cat > functions/05_power_fn.phx << 'EOF'
// EXPECT: safe
fn electrical_power(V, R) {
    P = V * V / R;
    return P;
}
R_val: resistance = input(1, 1000) ohm;
V_val = input(0, 240);
P_val = electrical_power(V_val, R_val);
print(P_val);
EOF

# ── MIXED / INTEGRATION ──────────────────────────────────────
cat > mixed/01_circuit_analysis.phx << 'EOF'
// EXPECT: safe
// Series circuit: V = I * R_total  (all R > 0)
R1: resistance = input(10, 1000) ohm;
R2: resistance = input(10, 1000) ohm;
V = input(0, 240);
R_total = R1 + R2;
I = V / R_total;
P1 = I * I * R1;
P2 = I * I * R2;
print(P1);
print(P2);
EOF

cat > mixed/02_projectile_no_drag.phx << 'EOF'
// EXPECT: safe
// y = v0*t - 0.5*g*t^2  (no division)
v0 = input(0, 100);
g = 9.81;
t: elapsed_time = input(0, 20) second;
y = v0 * t - 0.5 * g * t * t;
print(y);
EOF

cat > mixed/03_thermal_resistance.phx << 'EOF'
// EXPECT: safe
// Q = dT / R_thermal  (R_thermal > 0)
R_th: resistance = input(1, 100) ohm;
dT = input(0, 1000);
Q = dT / R_th;
print(Q);
EOF

cat > mixed/04_wave_energy.phx << 'EOF'
// EXPECT: safe
// E = 0.5 * m * A^2 * omega^2
m: mass = input(1, 100) kilogram;
A = input(0, 10);
omega = input(1, 1000);
E = m * A * A * omega * omega;
print(E);
EOF

cat > mixed/05_relativistic_ke.phx << 'EOF'
// EXPECT: safe
// KE = (gamma - 1) * m * c^2  — just compute m * c^2
m: mass = input(1, 1000) kilogram;
c: speed_of_light = input(299792458, 299792458);
Erest = m * c * c;
print(Erest);
EOF

cat > mixed/06_escape_velocity.phx << 'EOF'
// EXPECT: safe
// v_e = sqrt(2*G*M/r)  (r > 0)
G = 6.674e-11;
M = input(1000000, 1000000000);
r = input(1000, 100000000);
arg = 2.0 * G * M / r;
v_e = sqrt(arg);
print(v_e);
EOF

cat > mixed/07_gravitational_field.phx << 'EOF'
// EXPECT: safe
// g_field = G * M / r^2  (r > 0)
G = 6.674e-11;
M = input(1e10, 1e30);
r = input(1000, 1e12);
g_field = G * M / (r * r);
print(g_field);
EOF

cat > mixed/08_simple_harmonic.phx << 'EOF'
// EXPECT: safe
// x = A * cos(omega * t)
A = input(0, 10);
omega = input(1, 100);
t: elapsed_time = input(0, 100) second;
phase = omega * t;
x = A * cos(phase);
print(x);
EOF

cat > mixed/09_charge_time.phx << 'EOF'
// EXPECT: safe
// tau = R * C  (R > 0)
R: resistance = input(100, 100000) ohm;
C = input(1, 10000);
tau = R * C;
print(tau);
EOF

cat > mixed/10_snell_refract.phx << 'EOF'
// EXPECT: safe
// r = arcsin(n1/n2 * sin(i))  — just compute n1*sin(i)
n1 = input(1, 2);
n2 = input(1, 3);
theta_i = input(0, 1);
s = sin(theta_i);
ratio = n1 / n2;
val = ratio * s;
print(val);
EOF

cat > mixed/11_force_spring.phx << 'EOF'
// EXPECT: safe
// F = -k * x
k = input(1, 10000);
x = input(-10, 10);
F = k * x;
print(F);
EOF

cat > mixed/12_gravitational_divzero.phx << 'EOF'
// EXPECT: divzero
// r might be 0
G = 6.674e-11;
M = input(1e10, 1e30);
r = input(0, 1e12);
g_field = G * M / (r * r);
print(g_field);
EOF

cat > mixed/13_overflow_int.phx << 'EOF'
// EXPECT: overflow
// Large integer multiplication may overflow
a = input(100000, 200000);
b = input(100000, 200000);
c = a * b;
print(c);
EOF

cat > mixed/14_neg_sqrt.phx << 'EOF'
// EXPECT: neg-sqrt
// Computing sqrt of possibly-negative expression
x = input(-10, 100);
y = sqrt(x);
print(y);
EOF

cat > mixed/15_branching_safe.phx << 'EOF'
// EXPECT: safe
// Branch guards the division
x = input(0, 100);
if (x != 0) {
    y = 10.0 / x;
    print(y);
}
EOF

cat > mixed/16_branching_divzero.phx << 'EOF'
// EXPECT: divzero
// Division outside the guard
x = input(0, 100);
y = 10.0 / x;
print(y);
EOF

cat > mixed/17_loop_sum.phx << 'EOF'
// EXPECT: safe
// Accumulate with bounded counter
counter = 0;
total = 0.0;
limit = input(1, 10);
n = 5;
total = total + n;
total = total + n;
total = total + n;
print(total);
EOF

cat > mixed/18_atmospheric_pressure.phx << 'EOF'
// EXPECT: safe
// P = P0 * exp(-h / H)  — approximate with linear
P0 = 101325.0;
h = input(0, 10000);
H = 8500.0;
ratio = h / H;
P_approx = P0 - ratio * P0;
print(P_approx);
EOF

cat > mixed/19_lens_maker.phx << 'EOF'
// EXPECT: safe
// 1/f = (n-1) * (1/R1 - 1/R2)  (R1, R2 > 0)
n_glass = input(1, 3);
R1 = input(1, 1000);
R2 = input(1, 1000);
factor = n_glass - 1.0;
inv_f = factor * (1.0 / R1 - 1.0 / R2);
print(inv_f);
EOF

cat > mixed/20_capacitor_divzero.phx << 'EOF'
// EXPECT: divzero
// C might be 0 when computing V = Q / C
Q = input(1, 1000);
C = input(0, 100);
V = Q / C;
print(V);
EOF

echo "All benchmark files written."
