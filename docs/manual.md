# AURA & PHYSIX — User Manual

> **Version 1.0** · C++20 · CMake 3.20+ · Catch2 v3

---

## Table of Contents

1. [Overview](#1-overview)
2. [Building AURA](#2-building-aura)
3. [CLI Reference](#3-cli-reference)
4. [The PHYSIX Language](#4-the-physix-language)
   - 4.1 [Types](#41-types)
   - 4.2 [Variables and Declarations](#42-variables-and-declarations)
   - 4.3 [Operators and Precedence](#43-operators-and-precedence)
   - 4.4 [Control Flow](#44-control-flow)
   - 4.5 [Built-in Functions](#45-built-in-functions)
   - 4.6 [Unit Declarations](#46-unit-declarations)
   - 4.7 [Quantity Annotations](#47-quantity-annotations)
   - 4.8 [Functions](#48-functions)
   - 4.9 [Arrays](#49-arrays)
   - 4.10 [Comments](#410-comments)
5. [Dimension Checking](#5-dimension-checking)
   - 5.1 [The Seven SI Base Dimensions](#51-the-seven-si-base-dimensions)
   - 5.2 [Dimensional Algebra](#52-dimensional-algebra)
   - 5.3 [Built-in Units](#53-built-in-units)
6. [Static Analysis — Interval Engine](#6-static-analysis--interval-engine)
   - 6.1 [Abstract Domains](#61-abstract-domains)
   - 6.2 [Transfer Functions](#62-transfer-functions)
   - 6.3 [Branch Refinement](#63-branch-refinement)
   - 6.4 [Widening](#64-widening)
   - 6.5 [Mode A vs Mode B](#65-mode-a-vs-mode-b)
7. [Diagnostic Codes Reference](#7-diagnostic-codes-reference)
8. [VS Code Extension](#8-vs-code-extension)
9. [Benchmark Suite & Evaluation](#9-benchmark-suite--evaluation)
10. [Compiler Pipeline Internals](#10-compiler-pipeline-internals)
11. [Complete PHYSIX Grammar (EBNF)](#11-complete-physix-grammar-ebnf)
12. [Worked Examples](#12-worked-examples)
13. [Limitations and Non-Goals](#13-limitations-and-non-goals)
14. [Project Layout](#14-project-layout)

---

## 1. Overview

**PHYSIX** is a statically-analysed programming language designed for physics
computations. Programs written in PHYSIX (`.phx` files) are processed by the
**AURA** toolchain, which:

1. Checks that your program is syntactically and semantically correct.
2. Verifies that physical dimensions are consistent — you cannot add metres to
   seconds any more than you can add apples to oranges.
3. Applies *abstract interpretation* (interval analysis) to detect potential
   runtime errors — division by zero, negative square roots, integer overflow,
   and array out-of-bounds accesses — **before the program runs**.
4. Runs the program (`aura run`) once all static checks pass.
5. Exports a Graphviz control-flow graph (`aura cfg`) for visualisation.

AURA is built entirely in **C++20** with no external runtime dependencies
(only CMake and Catch2 for the test suite).

### Key design goals

- **No false negatives** where possible: if AURA says a program is clean, it
  really is clean for the classes of errors it checks.
- **Physics-aware precision** (Mode B): annotating a variable as `resistance`
  or `mass` tells the analyser it is strictly positive, eliminating a large
  class of false DIVZERO warnings common in naïve interval analysers.
- **Exact source locations** on every diagnostic: errors and warnings report
  the precise line and column of the offending operator or call.

---

## 2. Building AURA

### Prerequisites

| Tool | Minimum version |
|------|----------------|
| GCC or Clang | GCC 11 / Clang 14 (C++20 support required) |
| CMake | 3.20 |
| Git | Any recent version (for Catch2 auto-fetch) |
| Internet access | Required on first build to fetch Catch2 v3.5.4 |

### Steps

```bash
# 1. Clone the repository
git clone https://github.com/mrscintific47-coder/AURA.git
cd AURA

# 2. Configure (Release mode recommended)
cmake -B build -DCMAKE_BUILD_TYPE=Release

# 3. Build everything (compiler + tests + eval_runner)
cmake --build build --parallel

# 4. Run the full test suite
ctest --test-dir build
# Expected: 322/322 tests passed
```

The `aura` binary is produced at `build/aura`.

Optionally, install it system-wide:

```bash
sudo cp build/aura /usr/local/bin/aura
```

---

## 3. CLI Reference

### `aura check`

```
aura check [OPTIONS] <file.phx>
```

Runs the full static analysis pipeline: lex → parse → semantic → dimension
check → interval analysis.

**Options:**

| Option | Description |
|--------|-------------|
| `--json` | Emit diagnostics as a JSON array to stdout (for IDE integration and CI) |
| `--mode-a` | Disable quantity seeding (baseline mode; produces more false-positive warnings) |

**Exit codes:**

| Code | Meaning |
|------|---------|
| `0` | No errors, no warnings — program is clean |
| `1` | One or more hard errors (parse / semantic / dimension) |
| `2` | No errors, but interval warnings were emitted |

**Human-readable output (default):**
```
ohms_law.phx:3:9: AURA-W-DIVZERO: possible division by zero; divisor interval [0, 1000]
ohms_law.phx: OK (with warnings)
```

**JSON output (`--json`):**
```json
[
  {
    "file": "ohms_law.phx",
    "line": 3,
    "col":  9,
    "code": "AURA-W-DIVZERO",
    "message": "possible division by zero; divisor interval [0, 1000]"
  }
]
```

An empty JSON array `[]` means the program is completely clean.

---

### `aura run`

```
aura run <file.phx>
```

Runs the full static analysis pipeline. If there are **zero errors** (warnings
are allowed), the interpreter executes the program and prints `print()` output
to stdout.

If errors are found, they are printed and the program is not executed.

**Example:**
```
$ aura run examples/velocity.phx
12.5
```

---

### `aura cfg`

```
aura cfg <file.phx>
```

Runs analysis and emits the **control-flow graph** in Graphviz DOT format to
stdout. Redirect to a file and render with `dot`:

```bash
aura cfg program.phx > program.dot
dot -Tpng program.dot -o program.png
```

---

## 4. The PHYSIX Language

PHYSIX programs are single `.phx` files. There is no module system or multi-file
compilation.

### 4.1 Types

PHYSIX has two numeric types. The type of a variable is inferred from its
first assignment.

| Type | Description | Range |
|------|-------------|-------|
| `int` | 32-bit signed integer | `[-2 147 483 648, 2 147 483 647]` |
| `float` | 64-bit IEEE-754 double | Full double range |

**Type inference rules:**
- Assigned from an integer literal → `int`.
- Assigned from a float literal, `input()`, arithmetic involving a `float`, or
  any function call → `float`.

A variable's type cannot change after its first assignment.

---

### 4.2 Variables and Declarations

The first assignment to a name is its **declaration**. Subsequent assignments
to the same name are **re-assignments** (the dimension must stay the same).

**Simple declaration:**
```
distance = 100;          // int
velocity = 9.81;         // float
```

**Declaration with unit annotation:**
```
distance = 100 metre;    // float, dimension = [0,1,0,0,0,0,0]
time     = 10.0 second;  // float, dimension = [0,0,1,0,0,0,0]
```

**Declaration with quantity annotation:**
```
R: resistance = input(1, 1000) ohm;
m: mass       = input(0.1, 100) kilogram;
T: kelvin_temp = input(273, 1000) kelvin;
```

A quantity annotation `name: quantity_name = ...` registers the variable as
having a specific physical meaning, enabling Mode B precision in the interval
analyser (see §6.5).

---

### 4.3 Operators and Precedence

Operators in order from **lowest** to **highest** precedence:

| Prec | Operator(s) | Associativity | Notes |
|------|------------|---------------|-------|
| 1 | `\|\|` | left | logical OR |
| 2 | `&&` | left | logical AND |
| 3 | `==` `!=` | left | equality |
| 4 | `<` `<=` `>` `>=` | left | comparison |
| 5 | `+` `-` | left | arithmetic |
| 6 | `*` `/` | left | arithmetic |
| 7 | `^` `**` | **right** | integer exponentiation |
| 8 | unary `-` `!` | right | prefix |
| 9 | `()` literals calls | — | primary |

**Exponentiation** (`^` or `**`) is right-associative and requires an integer
literal or simple expression on the right. `a ^ (b ^ c)` is valid; nested
`a ^ b ^ c` is a syntax error.

**Division** truncates toward zero for `int` operands (like C).

---

### 4.4 Control Flow

**If statement:**
```
if (condition) {
    // then-block
} else {
    // else-block (optional)
}
```

**While loop:**
```
while (condition) {
    // body
}
```

Conditions are any boolean-valued expression. `0` / `0.0` is false; any other
value is true.

---

### 4.5 Built-in Functions

| Call | Description | Dimension rule |
|------|-------------|---------------|
| `print(expr)` | Print value to stdout | No restriction |
| `input(min, max)` | Read a bounded value at runtime | Seeds interval `[min, max]` |
| `sqrt(expr)` | Square root | Argument must have all even SI exponents; result halves them |
| `sin(expr)` | Sine | Argument must be dimensionless; returns dimensionless |
| `cos(expr)` | Cosine | Argument must be dimensionless; returns dimensionless |
| `pi` | The constant π ≈ 3.14159… | Dimensionless |
| `convert(expr, unit)` | Explicit unit scale conversion | Preserves dimension |

**`input(min, max)` constraints:**
- `min` and `max` must be **numeric literals** (not expressions).
- Both must be non-negative integers or floats — negative literal bounds are
  not currently supported.
- The interval engine seeds the variable's abstract value as `[min, max]`.

**`convert(expr, unit)` example:**
```
d_km = input(1, 100) kilometre;
d_m  = convert(d_km, metre);    // scales by 1000
```

---

### 4.6 Unit Declarations

User-defined units can be declared as multiples of an existing unit:

```
unit kilometre  = 1000 metre;
unit centimetre = 0.01 metre;
unit minute     = 60 second;
unit hour       = 3600 second;
unit milligram  = 0.001 gram;
```

**Rules:**
- Scale must be a positive numeric literal.
- Base must be a built-in SI unit **or** a previously declared unit.
- Units must be declared before use.

---

### 4.7 Quantity Annotations

Five physical quantities can be annotated to enable physics-aware precision:

| Annotation | SI Dimension | Semantic constraint |
|-----------|-------------|---------------------|
| `mass` | M | Strictly positive: (0, +∞) |
| `resistance` | M L² T⁻³ I⁻² | Strictly positive: (0, +∞) |
| `kelvin_temp` | Θ | Strictly positive: (0, +∞) |
| `speed_of_light` | L T⁻¹ | Fixed constant 299 792 458 m/s |
| `elapsed_time` | T | Non-negative: [0, +∞) |

**Usage:**
```
R: resistance   = input(0, 1000) ohm;    // excludes zero — no DIVZERO
m: mass         = input(0, 100) kilogram; // excludes zero
T: kelvin_temp  = input(0, 500) kelvin;   // excludes zero
t: elapsed_time = input(0, 60) second;    // includes zero — DIVZERO may fire
c: speed_of_light = input(0, 400000000);  // fixed to 299792458 — nonzero
```

---

### 4.8 Functions

User-defined functions are declared with `fn`:

```
fn kinetic_energy(m, v) {
    ke = 0.5 * m * v * v;
    return ke;
}

mass = input(1, 100);
vel  = input(0, 50);
E    = kinetic_energy(mass, vel);
print(E);
```

**Rules:**
- Functions must be declared **before** use.
- Parameters are plain identifiers — no type annotation.
- `return expr;` returns a value. `return;` returns void.
- Functions are **inlined** by the CFG builder (no recursion support in v1).
- No recursion (detected and reported as a semantic error).

---

### 4.9 Arrays

Fixed-size arrays of floats:

```
data = arr[10];         // allocate 10 elements, all 0.0
data[0] = 9.81;         // write element
x = data[0];            // read element
```

**Rules:**
- Array size must be a positive integer literal.
- Index can be any expression (interval-checked for bounds).
- Reading an uninitialised element returns `0.0`.
- `AURA-W-BOUNDS` fires if the index interval overlaps `[0, N-1]`'s complement.

---

### 4.10 Comments

Only line comments are supported:

```
// This is a comment
x = 42; // inline comment
```

---

## 5. Dimension Checking

### 5.1 The Seven SI Base Dimensions

Every expression in PHYSIX carries a 7-element integer **dimension vector**
`[M, L, T, I, Θ, N, J]`:

| Index | Quantity | Symbol | Example unit |
|-------|----------|--------|-------------|
| 0 | Mass | M | kilogram |
| 1 | Length | L | metre |
| 2 | Time | T | second |
| 3 | Electric current | I | ampere |
| 4 | Thermodynamic temperature | Θ | kelvin |
| 5 | Amount of substance | N | mole |
| 6 | Luminous intensity | J | candela |

Dimensionless values carry `[0, 0, 0, 0, 0, 0, 0]`.

A velocity (m/s) has vector `[0, 1, -1, 0, 0, 0, 0]`.
A force (kg·m/s²) has vector `[1, 1, -2, 0, 0, 0, 0]`.

---

### 5.2 Dimensional Algebra

| Operation | Rule |
|-----------|------|
| `a + b` | Vectors must be **identical**; result preserves the vector |
| `a - b` | Vectors must be **identical**; result preserves the vector |
| `a * b` | Result vector = element-wise **sum** of operand vectors |
| `a / b` | Result vector = element-wise **difference** (a − b) |
| `a ^ n` | Result vector = each element of a multiplied by n |
| `sqrt(a)` | All exponents must be **even**; result divides each by 2 |
| `sin(a)` / `cos(a)` | Argument must be dimensionless; result is dimensionless |
| Comparisons | Operands must have **identical** vectors |

Violating any of these rules emits `AURA-E-DIM-MISMATCH`.

**Example of a dimension error:**
```
d = 100 metre;
t = 10 second;
x = d + t;         // AURA-E-DIM-MISMATCH: [0,1,0,...] vs [0,0,1,...]
```

**Example of correct dimensional arithmetic:**
```
d = input(1, 100) metre;
t = input(1, 10) second;
v = d / t;         // velocity: [0,1,-1,0,0,0,0]  OK
```

---

### 5.3 Built-in Units

| Unit | Dimension | SI factor |
|------|-----------|-----------|
| `metre` | L | 1 |
| `kilogram` | M | 1 |
| `second` | T | 1 |
| `ampere` | I | 1 |
| `kelvin` | Θ | 1 |
| `mole` | N | 1 |
| `candela` | J | 1 |
| `gram` | M | 0.001 |
| `ohm` | M L² T⁻³ I⁻² | 1 |
| `volt` | M L² T⁻³ I⁻¹ | 1 |
| `watt` | M L² T⁻³ | 1 |
| `joule` | M L² T⁻² | 1 |
| `newton` | M L T⁻² | 1 |
| `hertz` | T⁻¹ | 1 |
| `pascal` | M L⁻¹ T⁻² | 1 |

Additional derived units (farad, henry, tesla, etc.) are defined in the lexer and treated as compound SI vectors.

---

## 6. Static Analysis — Interval Engine

AURA's interval engine implements **abstract interpretation** using an interval
domain. It computes, for each variable at each program point, an interval
`[lo, hi]` that over-approximates all possible concrete values.

### 6.1 Abstract Domains

| Domain | Meaning |
|--------|---------|
| **⊥ (Bottom)** | Unreachable — variable has never been assigned |
| **[lo, hi]** | Variable is in the interval `[lo, hi]` |
| **⊤ (Top)** | Unconstrained: `[-∞, +∞]` |

Each interval also carries an `excludes_zero` flag: when set, the interval is
known to never equal zero even if `0 ∈ [lo, hi]`. This flag is set by:
- Branch refinement on `x != 0` (true branch).
- Mode B quantity seeding for `mass`, `resistance`, `kelvin_temp`.

---

### 6.2 Transfer Functions

| Operation | Rule |
|-----------|------|
| `[a,b] + [c,d]` | `[a+c, b+d]` |
| `[a,b] - [c,d]` | `[a-d, b-c]` |
| `[a,b] * [c,d]` | `[min(ac,ad,bc,bd), max(ac,ad,bc,bd)]` |
| `[a,b] / [c,d]` | Checks `0 ∈ [c,d] && !excludes_zero` → `AURA-W-DIVZERO`; else endpoint quotient |
| `sqrt([a,b])` | Checks `a < 0` → `AURA-W-NEG-SQRT`; else `[√a, √b]` |
| Comparison | Result is `[0, 1]` (boolean) |

Integer arithmetic results are additionally checked against `[-2³¹, 2³¹-1]`
when both operands are `int`-typed → `AURA-W-OVERFLOW`.

---

### 6.3 Branch Refinement

AURA refines abstract values along conditional branches. If the condition
involves a simple comparison `var op constant`:

| Condition (true branch) | Refinement |
|------------------------|------------|
| `x > k` | `x` refined to `(k, hi]` |
| `x >= k` | `x` refined to `[k, hi]` |
| `x < k` | `x` refined to `[lo, k)` |
| `x <= k` | `x` refined to `[lo, k]` |
| `x != 0` | `excludes_zero = true` |
| `x == 0` | `x` refined to `[0, 0]` |

**Example:** Guarding against division by zero:
```
x = input(0, 100);
if (x != 0) {
    y = 10.0 / x;    // safe — x.excludes_zero = true
    print(y);
}
```

---

### 6.4 Widening

To ensure termination on programs with loops, the engine applies **widening**
after a block has been visited more than `WIDEN_THRESHOLD = 3` times:

```
widen([a,b], [c,d]):
  new_lo = (a < c) ? -∞ : a
  new_hi = (b > d) ? +∞ : b
```

This jumps unstable bounds to ±∞, guaranteeing convergence in a bounded number
of steps.

---

### 6.5 Mode A vs Mode B

AURA operates in two modes, selectable via the `--mode-a` flag:

**Mode B (default — quantity seeding ON):**
- Variables annotated with `resistance`, `mass`, or `kelvin_temp` have their
  interval's `excludes_zero` flag set even if the `input()` lower bound is 0.
- Variables annotated with `speed_of_light` are seeded to the fixed constant
  299 792 458.
- Result: far fewer false-positive `AURA-W-DIVZERO` warnings on physically
  realistic programs.

**Mode A (`--mode-a` — baseline):**
- Quantity annotations are ignored during interval seeding.
- Pure interval arithmetic is used.
- Result: more warnings, but no additional knowledge is assumed.

**Comparison on the same program:**
```bash
# Mode B (default): resistance annotated — no warning
aura check ohms.phx
# ohms.phx: OK

# Mode A: no seeding — false positive
aura check --mode-a ohms.phx
# ohms.phx:3:9: AURA-W-DIVZERO: possible division by zero; divisor interval [0, 1000]
```

---

## 7. Diagnostic Codes Reference

### Errors (prefix `AURA-E-`) — program will not run

| Code | Phase | Description |
|------|-------|-------------|
| `AURA-E-PARSE` | Parser | Syntax error — unexpected token, missing semicolon, etc. |
| `AURA-E-SEMANTIC` | Semantic | Undefined variable, duplicate declaration, type error |
| `AURA-E-DIM-MISMATCH` | Dimension | Incompatible SI dimension vectors on `+`, `-`, or comparison |
| `AURA-E-RUNTIME` | Interpreter | Division by zero, type mismatch at runtime |

### Warnings (prefix `AURA-W-`) — program may run, but caution advised

| Code | Phase | Description | Example |
|------|-------|-------------|---------|
| `AURA-W-DIVZERO` | Interval | Divisor interval contains zero | `y = x / z` where `z ∈ [0, 100]` |
| `AURA-W-NEG-SQRT` | Interval | `sqrt()` argument has negative lower bound | `sqrt(x - 10)` where `x ∈ [0, 5]` |
| `AURA-W-OVERFLOW` | Interval | Integer arithmetic result exceeds `[-2³¹, 2³¹−1]` | `a = 100000; b = 200000; c = a * b` |
| `AURA-W-BOUNDS` | Interval | Array index below `0` or `≥ length` | `arr[5]` accessed with index `∈ [0, 10]` |

**Warning deduplication:** The same code at the same source location is
reported at most once, regardless of how many times the analyser visits that
instruction during the fixed-point iteration.

**Location format:** All diagnostics include `file:line:col` where `line` and
`col` are 1-based (matching most editors and IDEs).

---

## 8. VS Code Extension

The `vscode-aura/` directory contains a VS Code extension that provides:

- **Syntax highlighting** for `.phx` files (keywords, quantities, units, numbers, operators, comments).
- **Live diagnostics** — AURA warnings and errors appear as red/yellow underlines in the editor and in the **Problems** panel.

### Installation (development mode)

```bash
cd vscode-aura
npm install
npm run compile
```

Then press **F5** in VS Code to launch an Extension Development Host with the
extension loaded.

### Configuration

Open VS Code settings and search for `aura`:

| Setting | Default | Description |
|---------|---------|-------------|
| `aura.executablePath` | `"aura"` | Path to the AURA binary. Set to the full path if `aura` is not on your `PATH`, e.g. `/home/user/AURA/build/aura`. |
| `aura.enableLinting` | `true` | Run `aura check --json` on every save. Set to `false` to disable live linting. |

### How it works

On every **Save** (or **Open**) of a `.phx` file, the extension:
1. Runs `aura check --json <file>`.
2. Parses the JSON array of diagnostics.
3. Maps each diagnostic to a `vscode.Diagnostic`:
   - Codes starting with `AURA-E-` → **Error** (red squiggle).
   - Codes starting with `AURA-W-` → **Warning** (yellow squiggle).
4. Reports diagnostics in the **Problems** panel and inline.

---

## 9. Benchmark Suite & Evaluation

The `benchmarks/` directory contains **97 `.phx` programs** across 10 physics
domains:

| Domain | Programs | Unsafe |
|--------|---------|--------|
| Mechanics | 15 | 4 |
| Electromagnetism | 12 | 3 |
| Thermodynamics | 10 | 3 |
| Waves | 10 | 3 |
| Optics | 6 | 1 |
| Fluid dynamics | 6 | 1 |
| Nuclear | 5 | 2 |
| Arrays | 8 | 2 |
| Functions | 5 | 0 |
| Mixed | 20 | 7 |

Each benchmark has a ground-truth annotation on its first line:
```
// EXPECT: safe       — no warnings expected
// EXPECT: divzero    — AURA-W-DIVZERO expected
// EXPECT: neg-sqrt   — AURA-W-NEG-SQRT expected
// EXPECT: overflow   — AURA-W-OVERFLOW expected
// EXPECT: bounds     — AURA-W-BOUNDS expected
```

### Running the evaluation

```bash
./build/eval_runner benchmarks ./build/aura
```

**Output:** CSV rows per file + summary to stderr.

**Current results (Mode B):**

```
Files analyzed : 97
TP=19  FP=0  FN=0  TN=78
Precision=1.0   Recall=1.0   F1=1.0
```

---

## 10. Compiler Pipeline Internals

```
.phx file
    │
    ▼  SourceManager  — load file, map byte offsets to line:col
    │
    ▼  Lexer          — produces token stream (TokenKind + SourceLocation)
    │
    ▼  Parser         — recursive-descent + Pratt; builds typed AST
    │
    ▼  SemanticPass   — symbol table, scopes, type inference, duplicate checks
    │
    ▼  DimChecker     — 7-int SI vectors, unit scales, dimensional algebra
    │
    ▼  CfgBuilder     — lowers AST to basic-block CFG (3-address IR)
    │
    ▼  IntervalEngine — worklist fixed-point solver + branch refinement
    │
    ▼  Diagnostics    — CLI or --json output
    │
    ▼  Interpreter    — tree-walking execution (aura run only)
```

### Module summary

| Header | Source | Responsibility |
|--------|--------|---------------|
| `source_manager.hpp` | `source_manager.cpp` | File loading, byte-to-line:col mapping |
| `token.hpp` | — | `TokenKind` enum, `Token` struct |
| `lexer.hpp` | `lexer.cpp` | Tokenisation with line/col spans |
| `ast.hpp` | `ast.cpp` | AST node types (expressions + statements) |
| `parser.hpp` | `parser.cpp` | Recursive-descent + Pratt parser |
| `ast_printer.hpp` | `ast_printer.cpp` | Pretty-printing the AST |
| `symbol_table.hpp` | `symbol_table.cpp` | Variable + unit + function registries |
| `semantic.hpp` | `semantic.cpp` | Semantic analysis pass |
| `dim_vec.hpp` | `dim_vec.cpp` | 7-element SI dimension vector arithmetic |
| `dim_checker.hpp` | `dim_checker.cpp` | Dimension checking pass |
| `cfg.hpp` | `cfg.cpp` | CFG data structures, Graphviz export |
| `cfg_builder.hpp` | `cfg_builder.cpp` | AST → CFG lowering |
| `interval.hpp` | `interval.cpp` | `AbstractVal`, transfer functions, refinements |
| `interval_engine.hpp` | `interval_engine.cpp` | Worklist solver, safety checks |
| `interpreter.hpp` | `interpreter.cpp` | Tree-walking interpreter |

---

## 11. Complete PHYSIX Grammar (EBNF)

The authoritative grammar is in `docs/grammar.ebnf`. A condensed summary:

```ebnf
program       ::= { statement } EOF

statement     ::= unit_decl | fn_decl | var_decl | assignment
                | array_assign | if_stmt | while_stmt
                | print_stmt | return_stmt | expr_stmt

unit_decl     ::= "unit" IDENT "=" number IDENT ";"

var_decl      ::= IDENT ":" quantity_name "=" rhs_expr ";"
                | IDENT "=" rhs_expr ";"

rhs_expr      ::= expression [ IDENT ]   (* optional unit annotation *)

if_stmt       ::= "if" "(" expression ")" block [ "else" block ]
while_stmt    ::= "while" "(" expression ")" block
print_stmt    ::= "print" "(" expression ")" ";"
fn_decl       ::= "fn" IDENT "(" [ IDENT { "," IDENT } ] ")" block
return_stmt   ::= "return" [ expression ] ";"
array_decl    ::= IDENT "=" "arr" "[" INT_LITERAL "]" ";"
array_assign  ::= IDENT "[" expression "]" "=" rhs_expr ";"

expression    ::= logical_or
logical_or    ::= logical_and { "||" logical_and }
logical_and   ::= equality    { "&&" equality    }
equality      ::= relational  { ("==" | "!=") relational }
relational    ::= additive    { ("<" | "<=" | ">" | ">=") additive }
additive      ::= multiplicative { ("+" | "-") multiplicative }
multiplicative::= exponent    { ("*" | "/") exponent }
exponent      ::= unary [ ("^" | "**") unary ]
unary         ::= ("-" | "!") unary | primary

primary       ::= INT_LITERAL | FLOAT_LITERAL | "pi"
                | IDENT "(" args ")"   (* user function call *)
                | IDENT "[" expression "]"  (* array read *)
                | IDENT
                | "sqrt" "(" expression ")"
                | "sin"  "(" expression ")"
                | "cos"  "(" expression ")"
                | "convert" "(" expression "," IDENT ")"
                | "input" "(" number "," number ")"
                | "(" expression ")"

quantity_name ::= "mass" | "resistance" | "kelvin_temp"
                | "speed_of_light" | "elapsed_time"
```

---

## 12. Worked Examples

### Example 1 — Ohm's Law (Mode B eliminates false positive)

**Problem:** Compute current `I = V / R`. The resistance `R` is an input from
0 to 1000 Ω. Without Mode B, the analyser cannot know R > 0.

```physix
// ohms_law.phx
R: resistance = input(0, 1000) ohm;
V = input(0, 240);
I = V / R;
print(I);
```

```bash
$ aura check ohms_law.phx
ohms_law.phx: OK
```

The `: resistance` annotation seeds `R` as strictly positive — no DIVZERO.

```bash
$ aura check --mode-a ohms_law.phx
ohms_law.phx:3:9: AURA-W-DIVZERO: possible division by zero; divisor interval [0, 1000]
```

Without Mode B, the analyser sees `[0, 1000]` and fires.

---

### Example 2 — Free Fall (guards division)

```physix
// free_fall.phx
t = input(0, 100) second;
h = input(10, 1000) metre;
if (t != 0) {
    v = h / t;
    print(v);
}
```

```bash
$ aura check free_fall.phx
free_fall.phx: OK
```

The `t != 0` guard sets `excludes_zero = true` on the true branch.

---

### Example 3 — Unsafe sqrt

```physix
// unsafe_sqrt.phx
h = input(0, 5);
arg = h - 10.0;      // arg ∈ [-10, -5]
v   = sqrt(arg);     // AURA-W-NEG-SQRT fires
print(v);
```

```bash
$ aura check unsafe_sqrt.phx
unsafe_sqrt.phx:3:5: AURA-W-NEG-SQRT: possible sqrt() of negative value; argument interval [-10, -5]
unsafe_sqrt.phx: OK (with warnings)
```

---

### Example 4 — Integer overflow

```physix
// overflow.phx
a = 100000;
b = 200000;
c = a * b;         // [1e10, 4e10] — exceeds INT_MAX
print(c);
```

```bash
$ aura check overflow.phx
overflow.phx:3:7: AURA-W-OVERFLOW: possible int overflow; interval [1e+10, 4e+10]
overflow.phx: OK (with warnings)
```

---

### Example 5 — User function + array

```physix
// physics_fn.phx
fn kinetic_energy(m, v) {
    ke = 0.5 * m * v * v;
    return ke;
}

readings = arr[5];
i = input(0, 4);
readings[i] = input(1, 100);

m = input(1, 10) kilogram;
v = input(0, 50) metre;
E = kinetic_energy(m, v);
print(E);
```

```bash
$ aura check physics_fn.phx
physics_fn.phx: OK
```

---

### Example 6 — JSON output for CI

```bash
$ aura check --json program.phx
[
  {"file":"program.phx","line":5,"col":9,"code":"AURA-W-DIVZERO","message":"possible division by zero; divisor interval [0, 100]"},
  {"file":"program.phx","line":8,"col":7,"code":"AURA-W-NEG-SQRT","message":"possible sqrt() of negative value; argument interval [-5, 10]"}
]
```

An empty array `[]` means the program is completely clean — useful for CI
scripts that check `jq 'length == 0'`.

---

## 13. Limitations and Non-Goals (v1)

| Item | Status |
|------|--------|
| Multi-file programs (`import` / `include`) | Not supported |
| LLVM backend / native code generation | Not in scope |
| SSA form or phi-nodes | Not in scope |
| General theorem prover / SMT solver | Not in scope |
| Negative literal bounds in `input()` | Not supported (parse error) |
| Recursive functions | Detected and rejected (semantic error) |
| `true` / `false` boolean literals | Reserved but not yet implemented |
| Floating-point overflow (IEEE 754 inf) | Not checked (only `int` overflow) |
| Pointer / reference types | Not in the language |
| String type | Not in the language |

---

## 14. Project Layout

```
AURA/
│
├── src/                    C++ source files
│   ├── main.cpp            CLI entry point
│   ├── source_manager.cpp
│   ├── lexer.cpp
│   ├── ast.cpp
│   ├── parser.cpp
│   ├── ast_printer.cpp
│   ├── symbol_table.cpp
│   ├── semantic.cpp
│   ├── dim_vec.cpp
│   ├── dim_checker.cpp
│   ├── cfg.cpp
│   ├── cfg_builder.cpp
│   ├── interval.cpp
│   ├── interval_engine.cpp
│   └── interpreter.cpp
│
├── include/                Public headers (one per module)
│
├── tests/                  Catch2 test suites
│   ├── test_lexer.cpp      Lexer tests
│   ├── test_parser.cpp     Parser + AST tests
│   ├── test_semantic.cpp   Semantic pass tests
│   ├── test_dim.cpp        Dimension checker tests
│   ├── test_interp.cpp     Interpreter tests
│   ├── test_interval.cpp   Interval engine unit tests
│   ├── test_phase7.cpp     Functions & arrays tests
│   ├── test_phase8.cpp     Mode A/B + benchmark spot-checks
│   └── test_phase9.cpp     Regression hardening (33 tests)
│
├── benchmarks/             97 annotated .phx benchmark programs
│   ├── mechanics/          15 programs
│   ├── electromagnetism/   12 programs
│   ├── thermodynamics/     10 programs
│   ├── waves/              10 programs
│   ├── optics/             6 programs
│   ├── fluid_dynamics/     6 programs
│   ├── nuclear/            5 programs
│   ├── arrays/             8 programs
│   ├── functions/          5 programs
│   └── mixed/              20 programs
│
├── tools/
│   └── eval_runner.cpp     Batch evaluation tool (CSV + precision/recall)
│
├── vscode-aura/            VS Code extension
│   ├── src/extension.ts    Diagnostics provider
│   ├── syntaxes/           TextMate grammar
│   ├── package.json
│   └── tsconfig.json
│
├── docs/
│   ├── spec.md             Project specification
│   ├── grammar.ebnf        Formal EBNF grammar
│   └── manual.md           ← This file
│
├── CMakeLists.txt          Build system
├── README.md               Quick-start overview
└── AGENTS.md               Development workflow governance
```

---

*AURA & PHYSIX — built with C++20, CMake, and Catch2. No external runtime dependencies.*
