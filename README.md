# AURA — The PHYSIX Compiler & Static Analyser

**AURA** is a C++20 compiler front-end and static analysis engine for **PHYSIX**, a domain-specific language for physics programs. It combines dimensional type checking, physics-aware quantity constraints, and abstract interpretation to detect runtime errors — division by zero, negative square roots, integer overflow, and array out-of-bounds — before a program ever runs.

---

## Features

| Capability | Description |
|---|---|
| **Lexer + Parser** | Recursive-descent + Pratt parser producing a fully-typed AST |
| **Dimension Checker** | 7-element SI vector algebra: catches `metre + second` at compile time |
| **Quantity Constraints** | `mass`, `resistance`, `kelvin_temp` etc. seeded as strictly positive intervals |
| **Interval Engine** | Worklist fixed-point solver with widening, branch refinement, and 5 diagnostic codes |
| **Interpreter** | Tree-walking `aura run` for immediate execution |
| **CFG Export** | `aura cfg` emits a Graphviz `.dot` control-flow graph |
| **JSON Diagnostics** | `aura check --json` for VS Code and CI integration |
| **VS Code Extension** | Syntax highlighting + live diagnostics in `vscode-aura/` |
| **97 Benchmarks** | Physics benchmark suite: Precision=1.0, Recall=1.0, F1=1.0 |

---

## Quick Start

### Prerequisites

- C++20 compiler (GCC 11+ or Clang 14+)
- CMake 3.20+
- Git (Catch2 is auto-fetched)

### Build

```bash
git clone https://github.com/mrscintific47-coder/AURA.git
cd AURA
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

The `aura` binary is at `build/aura`.

### Run Tests

```bash
ctest --test-dir build
# 322/322 tests pass
```

---

## Usage

```
aura check [--json] [--mode-a] <file.phx>   # static analysis
aura run   <file.phx>                        # run if no errors
aura cfg   <file.phx>                        # emit CFG as .dot
```

**Exit codes:** `0` = clean · `1` = errors · `2` = warnings only

**Example:**
```bash
aura check ohms_law.phx
# ohms_law.phx:3:9: AURA-W-DIVZERO: possible division by zero; divisor interval [0, 1000]

aura check --json ohms_law.phx
# [{"file":"ohms_law.phx","line":3,"col":9,"code":"AURA-W-DIVZERO","message":"..."}]
```

---

## VS Code Extension

The extension in `vscode-aura/` provides syntax highlighting and live diagnostics.

**Install (development):**
1. Install dependencies: `cd vscode-aura && npm install`
2. Compile: `npm run compile`
3. Press `F5` in VS Code to launch the Extension Development Host

**Configure** `aura.executablePath` in VS Code settings to point to your `aura` binary.

---

## Full Documentation

See [`docs/manual.md`](docs/manual.md) for the complete user manual covering the PHYSIX language, all diagnostic codes, the interval analysis algorithm, benchmark methodology, and the VS Code extension.

---

## Project Structure

```
AURA/
├── src/              C++ compiler source
├── include/          Public headers
├── tests/            Catch2 test suites (322 tests)
├── benchmarks/       97 .phx physics benchmarks
├── tools/            eval_runner CLI tool
├── vscode-aura/      VS Code extension
└── docs/             Spec, grammar EBNF, manual
```

## Diagnostic Codes

| Code | Trigger |
|------|---------|
| `AURA-E-PARSE` | Syntax error |
| `AURA-E-SEMANTIC` | Undefined variable, duplicate declaration |
| `AURA-E-DIM-MISMATCH` | Incompatible SI dimension vectors |
| `AURA-W-DIVZERO` | Divisor interval contains zero |
| `AURA-W-NEG-SQRT` | `sqrt()` argument interval has negative lower bound |
| `AURA-W-OVERFLOW` | Integer arithmetic result exceeds `[-2³¹, 2³¹−1]` |
| `AURA-W-BOUNDS` | Array index below `0` or `≥` array length |
