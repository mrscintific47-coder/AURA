# PHYSIX & AURA — Project Specification (v1)

> **Source of truth** for all PHYSIX language and AURA compiler behavior.
> The authoritative PDF is `PHYSIX_AURA_Project_Specification_v1.pdf`.
> This Markdown version is kept in sync for quick reference during development.

---

## 1. Names & Scope

| Attribute | Specification |
|-----------|---------------|
| Language | PHYSIX (`.phx` single-file programs) |
| Toolchain | AURA (`aura check`, `aura run`, `aura cfg`) |
| Stack | C++20, CMake 3.20+, Catch2 v3, Git |
| Core Modules | Dimension Checker, Quantity Constraint Engine, Interval Analyser, Tree-Walking Interpreter |
| Stretch Module | Bounded Reversibility Analyser (Phase 8, optional) |

---

## 2. PHYSIX Language

### 2.1 Types
- **`int`** — 32-bit signed integer `[-2147483648, 2147483647]`. Division truncates toward zero. Overflow → static warning.
- **`float`** — 64-bit IEEE-754 double. Used for physical measurements and trig.

### 2.2 Variables
- Implicitly typed on first assignment: `distance = 12 kilometre;`
- Explicitly annotated with a physical quantity: `R: resistance = input(10, 1000) ohm;`
- A variable's physical dimension **cannot change** after first assignment.

### 2.3 Operators
`+`, `-`, `*`, `/`, unary `-`, `^` / `**` (integer exponentiation, right-associative),
`==`, `!=`, `<`, `<=`, `>`, `>=`, `&&`, `||`, `!`

### 2.4 Control Flow
- `if (...) { ... } else { ... }`
- `while (...) { ... }`

### 2.5 Built-ins
- `print(expr)` — output a value
- `input(min, max)` — bounded runtime input, seeds interval `[min, max]`
- `sqrt(expr)`, `sin(expr)`, `cos(expr)` — math functions
- `pi` — constant
- `convert(expr, target_unit)` — explicit SI scale conversion

### 2.6 Unit Declarations
```
unit kilometre = 1000 metre;
unit minute    = 60 second;
```
Scale must be a positive numeric literal. Base must be a built-in SI unit or previously declared unit.

### 2.7 Quantity Annotations (Phase 3+)
Declared with `IDENT : quantity_name = ...`.  
Built-in quantity names: `mass`, `resistance`, `kelvin_temp`, `speed_of_light`, `elapsed_time`.

### 2.8 Functions & Arrays (Phase 7)
- `fn name(params) { ... }` — single-file user functions
- `arr[N]` — fixed-size arrays

---

## 3. Dimension Checker

### 3.1 Seven SI Base Dimensions

Each expression carries a 7-element integer exponent vector `[M, L, T, I, Θ, N, J]`:

| Index | Dimension | Symbol | Example vector |
|-------|-----------|--------|----------------|
| 0 | Mass | M | `(1,0,0,0,0,0,0)` |
| 1 | Length | L | `(0,1,0,0,0,0,0)` |
| 2 | Time | T | `(0,0,1,0,0,0,0)` |
| 3 | Electric current | I | `(0,0,0,1,0,0,0)` |
| 4 | Thermodynamic temperature | Θ | `(0,0,0,0,1,0,0)` |
| 5 | Amount of substance | N | `(0,0,0,0,0,1,0)` |
| 6 | Luminous intensity | J | `(0,0,0,0,0,0,1)` |

Dimensionless = `(0,0,0,0,0,0,0)`.

### 3.2 Dimensional Algebra

| Operation | Rule |
|-----------|------|
| `+` / `-` | Operands must have identical vectors. Result preserves vector. |
| `*` | Element-wise addition of vectors. |
| `/` | Element-wise subtraction (numerator − denominator). |
| `^ n` | Multiply every element by integer `n`. |
| `sqrt` | All exponents must be even; divide each by 2. |
| Comparisons | Operands must share identical vectors. |
| `sin` / `cos` | Argument must be dimensionless; returns dimensionless. |

### 3.3 Semantic Quantity Constraints

| Quantity | Dimension | Constraint |
|----------|-----------|------------|
| `mass` | M | `(0, +∞)` strictly positive |
| `resistance` | M L² T⁻³ I⁻² | `(0, +∞)` strictly positive |
| `kelvin_temp` | Θ | `(0, +∞)` strictly positive |
| `speed_of_light` | L T⁻¹ | fixed constant 299792458 m/s |
| `elapsed_time` | T | `[0, +∞)` non-negative |

---

## 4. Abstract Interpretation Engine

### 4.1 Domains
- **⊥** — unreachable
- **Interval `[a, b]`** with `excludes_zero` flag
- **⊤** — unconstrained `[-∞, +∞]`

### 4.2 Transfer Functions

| Op | Rule |
|----|------|
| `+` | `[a,b] + [c,d] = [a+c, b+d]` |
| `-` | `[a,b] - [c,d] = [a-d, b-c]` |
| `*` | `[min(ac,ad,bc,bd), max(ac,ad,bc,bd)]` |
| `/` | Check `0 ∈ divisor && !excludes_zero` → warn; else compute endpoint quotient |
| `sqrt` | Check `a < 0` → warn; else `[√a, √b]` |

### 4.3 Branch Refinement
- `x > k` → true: `[k+1, b]` (int) / `(k, b]` (float); false: `[a, k]`
- `y != 0` → true: set `excludes_zero = true`; false: `[0, 0]`

### 4.4 Widening
Bounds that expand across loop iterations jump to `−∞` / `+∞` after a fixed threshold (3 iterations).

### 4.5 Safety Checks & Diagnostic Codes

| Code | Condition |
|------|-----------|
| `AURA-W-DIVZERO` | `0 ∈ divisor interval && !excludes_zero` |
| `AURA-W-NEG-SQRT` | `sqrt(x)` where lower bound `< 0` |
| `AURA-W-OVERFLOW` | `int` interval exceeds `[-2³¹, 2³¹−1]` |
| `AURA-W-BOUNDS` | Array index below `0` or `≥ length` |
| `AURA-E-DIM-MISMATCH` | Incompatible dimension vectors on `+` / `-` / comparison |

---

## 5. Compiler Pipeline

```
.phx Source File
       │
       ▼
1. Source Manager   — loads file, maps byte offsets to line:col spans
       │
       ▼
2. Lexer            — produces token stream
       │
       ▼
3. Parser           — recursive-descent + Pratt, builds typed AST
       │
       ▼
4. Semantic Pass    — symbol table, scopes, type resolution
       │
       ▼
5. Dimension Pass   — SI vectors, unit scales, quantity constraints
       │
       ▼
6. CFG Lowering     — basic blocks + control-flow graph (Graphviz export)
       │
       ▼
7. Interval Engine  — worklist fixed-point solver + branch refinement
       │
       ▼
8. Diagnostics      — CLI or --json output  (`aura check`)
       │
       ▼
9. Interpreter      — tree-walking execution (`aura run`)
```

---

## 6. CLI Commands

| Command | Description |
|---------|-------------|
| `aura check file.phx` | Run front-end + Dimension Checker + Interval Analyser |
| `aura check --json file.phx` | Emit JSON diagnostics for VS Code |
| `aura run file.phx` | Static checks + execute if zero errors |
| `aura cfg file.phx` | Export CFG as Graphviz `.dot` file |

---

## 7. Phased Roadmap

| Phase | Focus | Key Deliverable |
|-------|-------|-----------------|
| 0 | Grammar | `docs/grammar.ebnf` + 10 hand-written `.phx` test programs |
| 1 | Lexer | Source manager, tokens, line/col spans + Catch2 tests |
| 2 | Parser | Recursive-descent + Pratt, AST printer + precedence tests |
| 3 | Semantics | Symbol table, scopes, duplicate/undefined checks |
| 4 | Dimension Checker | 7-int SI vector algebra, unit conversions, quantity rules |
| 5 | CFG + Interpreter | Basic-block CFG + `aura run` + `aura cfg` |
| 6 | Interval Engine | Worklist solver, widening, `aura check` |
| 7 | Functions & Arrays | Extended language + bounds tests |
| 8 | Dataset & Stretch | 100-150 `.phx` benchmarks, Mode A vs B evaluation |
| 9 | Polish & VS Code | `--json` diagnostics, VS Code extension, regression hardening |

---

## 8. Non-Goals (v1)

- No `import` / `include` / multi-file modules
- No LLVM backend, SSA, phi-nodes, or Qt6 GUI
- No Python runtime or external scripting
- No general theorem prover
- No AI-generated analysis — all diagnostics from deterministic C++
