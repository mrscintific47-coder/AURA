# AURA Project — Handoff Notes
**Last updated:** Phase 7 complete
**Test suite:** 320/320 passing
**Git tag:** `phase-7-complete`
**Remote:** `git@github.com:mrscintific47-coder/AURA.git`

---

## What This Project Is

**PHYSIX** is a domain-specific language (`.phx` files) for college-level physics and mathematics.  
**AURA** is its C++20 compiler, static analyser, and tree-walking interpreter.

The central research question (Sem 6 IEEE paper):  
> *Does propagating physical quantity semantics (positivity constraints) into an abstract-interpretation interval engine significantly reduce false division-by-zero warnings without introducing false negatives?*

---

## Repository Layout

```
AURA/
├── PHYSIX_AURA_Project_Specification_v1.pdf   ← authoritative spec (READ THIS FIRST)
├── docs/
│   ├── grammar.ebnf       ← Phase 0 deliverable: formal PHYSIX grammar
│   └── spec.md            ← Markdown mirror of the spec (source of truth for Bob)
├── agent.md               ← strict engineering rules for Bob
├── AGENTS.md              ← IBM Bob workflow governance (Plan→Agent→Ask→commit)
├── HANDOFF.md             ← THIS FILE
├── CMakeLists.txt         ← CMake 3.20+, Catch2 v3 via FetchContent
├── include/               ← all public headers
├── src/                   ← all implementation files
└── tests/                 ← all Catch2 test files
```

---

## Build Instructions

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 4
cd build && ctest --output-on-failure
```

**Requirements:** GCC/Clang with C++20 support, CMake 3.20+.  
Catch2 v3 is fetched automatically — no manual install needed.

---

## CLI Commands (working as of Phase 5)

```bash
./build/aura check file.phx           # lex + parse + semantic + dim + interval check
./build/aura check --json file.phx    # same, JSON output for VS Code
./build/aura run   file.phx           # check then execute (tree-walking interpreter)
./build/aura cfg   file.phx           # emit Graphviz .dot CFG to stdout
```

---

## Phases Completed

### Phase 0 — Grammar ✅ `tag: phase-0-complete`
- `docs/grammar.ebnf` — formal EBNF for PHYSIX v1
- 10 hand-written `.phx` test programs (in test suite)
- Disambiguation notes D1–D8 (unit annotation scope, right-assoc `^`, etc.)

### Phase 1 — Lexer ✅ `tag: phase-1-complete`  40/40 tests
**Files:** `include/source_manager.hpp`, `include/token.hpp`, `include/lexer.hpp`  
`src/source_manager.cpp`, `src/lexer.cpp`  
**Tests:** `tests/test_lexer.cpp`

- `SourceManager`: loads `.phx` file or string, maps byte offset → 1-based `(line, col)`
- `Token` / `TokenKind`: 48 token kinds — all keywords, operators, punctuation, literals
- `Lexer::tokenise()`: single-pass eager lexer; `Error` tokens for unrecognised chars
- All 19 keywords (+ `true`/`false` reserved) recognised via hash map
- `INT_LITERAL` stored as `int64_t`, `FLOAT_LITERAL` as `double` (with `eE±` exponent)
- `//` line comments and whitespace silently discarded

### Phase 2 — Parser ✅ `tag: phase-2-complete`  97/97 tests
**Files:** `include/ast.hpp`, `include/parser.hpp`, `include/ast_printer.hpp`  
`src/ast.cpp`, `src/parser.cpp`, `src/ast_printer.cpp`  
**Tests:** `tests/test_parser.cpp`

- `Expr` variant: `IntLitExpr`, `FloatLitExpr`, `PiExpr`, `IdentExpr`, `BinaryExpr`, `UnaryExpr`, `CallExpr`, `ConvertExpr`, `InputExpr`
- `Stmt` variant: `UnitDeclNode`, `AssignNode`, `IfNode`, `WhileNode`, `PrintNode`, `ExprStmtNode`
- `ProgramNode`, `BlockNode`
- **Pratt parser** with full precedence table (||=10, &&=20, ==/!=30, comparisons=40, +/-=50, */÷=60, ^/**=70 right-assoc)
- `^` / `**` are right-associative (grammar D3)
- Unit annotation only at top-level `rhs_expr` (grammar D2)
- `input()` bounds must be numeric literals (grammar D5)
- `AssignNode::is_decl` promoted by semantic pass (grammar D1)
- Error recovery via `synchronise()` to `;` or `}`
- `AstPrinter`: S-expression output for tests

### Phase 3 — Semantic Pass ✅ `tag: phase-3-complete`  140/140 tests
**Files:** `include/symbol_table.hpp`, `include/semantic.hpp`  
`src/symbol_table.cpp`, `src/semantic.cpp`  
**Tests:** `tests/test_semantic.cpp`

- `SymbolTable`: scoped (push/pop for if/while blocks), innermost-first lookup
- `UnitEntry` registry: 7 SI base units + 12 derived units pre-registered:
  - Base: `kilogram`, `metre`, `second`, `ampere`, `kelvin`, `mole`, `candela`
  - Derived: `volt`, `ohm`, `newton`, `joule`, `watt`, `hertz`, `pascal`, `coulomb`, `farad`, `henry`, `radian`, `gram`
- `SemanticPass`:
  - First `IDENT = ...` → declaration (`is_decl = true`)
  - Subsequent → re-assignment (quantity annotation forbidden on re-assign)
  - Undefined variable → `AURA-E-SEMANTIC`
  - Unknown unit in annotation / `convert()` → error
  - `unit` decls validated and registered
  - `input(min, max)` with `min > max` → error
  - `ValueType` inference: literals→Int/Float, `pi`/`sqrt`/`input`→Float, mixed→Float

### Phase 4 — Dimension Checker ✅ `tag: phase-4-complete`  188/188 tests
**Files:** `include/dim_vec.hpp`, `include/dim_checker.hpp`  
`src/dim_vec.cpp`, `src/dim_checker.cpp`  
**Tests:** `tests/test_dim.cpp`

- `DimVec = std::array<int,7>` for SI exponent vector `[M, L, T, I, Θ, N, J]`
- Constant vectors: `DIM_MASS`, `DIM_LENGTH`, `DIM_TIME`, `DIM_CURRENT`, `DIM_TEMPERATURE`, `DIM_AMOUNT`, `DIM_LUMINOSITY`, `DIM_DIMENSIONLESS`, `DIM_RESISTANCE`, `DIM_SPEED`
- Algebra: `dim_add` (mul), `dim_sub` (div), `dim_scale` (pow), `dim_sqrt`, `dim_all_even`
- `DimChecker`: validates all 7 dimensional algebra rules (§3.2 spec):
  - `+`/`-`: identical DimVec required → `AURA-E-DIM-MISMATCH`
  - `*`: `dim_add`; `/`: `dim_sub`
  - `^ n`: `dim_scale` by integer literal
  - `sqrt`: all-even check + `dim_sqrt`
  - `sin`/`cos`: argument must be dimensionless
  - Comparisons: identical DimVec required
- Quantity annotations (§3.3) validated:
  - `mass` → `DIM_MASS {1,0,0,0,0,0,0}`
  - `resistance` → `{1,2,-3,-2,0,0,0}`
  - `kelvin_temp` → `DIM_TEMPERATURE {0,0,0,0,1,0,0}`
  - `speed_of_light` → `DIM_SPEED {0,1,-1,0,0,0,0}`
  - `elapsed_time` → `DIM_TIME {0,0,1,0,0,0,0}`
- User-declared units inherit base unit's DimVec via chain walk

### Phase 5 — CFG + Interpreter ✅ `tag: phase-5-complete`  231/231 tests
**Files:** `include/cfg.hpp`, `include/cfg_builder.hpp`, `include/interpreter.hpp`  
`src/cfg.cpp`, `src/cfg_builder.cpp`, `src/interpreter.cpp`  
**Tests:** `tests/test_interp.cpp`

- **CFG IR**: `Operand` (Var/IntConst/FloatConst), 7 `Instr` variants, 3 `Terminator` variants
- **CfgBuilder**: AST → CFG lowering
  - `if`: cond_bb → then_bb / (else_bb or merge_bb) → merge_bb
  - `while`: pre → loop_header → loop_body/loop_exit (back-edge body→header)
  - Expressions → 3-address instructions with fresh temporaries
- **cfg_to_dot()**: Graphviz `.dot` export with record labels + T/F edge labels
- **Interpreter**: tree-walking AST evaluator (`aura run`)
  - Scoped `Value` environment (stack of maps)
  - `Value` = Int (`int64_t`) or Float (`double`), with promotion rules
  - Short-circuit `&&` / `||`
  - `sqrt`, `sin`, `cos`, `pi` built-ins
  - `input(min, max)` with injectable `InputFn` supplier (testable)
  - Runtime division-by-zero detection
- **Full CLI** wired: `aura check`, `aura check --json`, `aura run`, `aura cfg`

### Phase 6 — Interval Engine ✅ `tag: phase-6-complete`  271/271 tests
**Files:** `include/interval.hpp`, `include/interval_engine.hpp`  
`src/interval.cpp`, `src/interval_engine.cpp`  
**Tests:** `tests/test_interval.cpp`

- **`AbstractVal`**: `Bottom ⊥` / `Interval [lo,hi] + excludes_zero` / `Top ⊤`
  - `contains_zero()`: false if `excludes_zero=true`
  - `join(⊔)`: `[min(a,c), max(b,d)]`, `excludes_zero` only if both set
  - `widen(∇)`: unstable bounds → `±∞` after threshold
- **Transfer functions**: `abs_add`, `abs_sub`, `abs_mul`, `abs_div`, `abs_neg`, `abs_sqrt`
  - `abs_div`: if divisor `contains_zero()` → returns `Top`; else endpoint quotient
- **Branch refinement**: `refine_gt`, `refine_gte`, `refine_neq_zero`, `refine_eq_zero`
  - `y != 0` true branch → `excludes_zero = true`
- **IntervalEngine**: BFS worklist fixed-point solver
  - `WIDEN_THRESHOLD = 3`
  - `input(min, max)` → `[min, max]`
  - Quantity seeding: `resistance`/`mass`/`kelvin_temp` → `(0,+∞)` with `excludes_zero=true`
  - Branch refinement on `CondBranch` edges
  - Safety scan (single-emission, no duplicates):
    - `AURA-W-DIVZERO`: `0 ∈ divisor && !excludes_zero`
    - `AURA-W-NEG-SQRT`: `lo < 0` in sqrt argument
    - `AURA-W-OVERFLOW`: structural (range check vs `[-2³¹, 2³¹-1]`)

**Key research result:** `V / R` with `R: resistance = input(10,1000) ohm` → **zero false DIVZERO warnings** because resistance is seeded `(0,+∞)` with `excludes_zero=true`. ✅

### Phase 7 — Functions & Arrays ✅ `tag: phase-7-complete`  320/320 tests
**New files:** `tests/test_phase7.cpp`
**Modified files:** `include/token.hpp`, `src/lexer.cpp`, `docs/grammar.ebnf`,
`include/ast.hpp`, `src/ast_printer.cpp`,
`include/parser.hpp`, `src/parser.cpp`,
`include/symbol_table.hpp`, `src/symbol_table.cpp`,
`include/semantic.hpp`, `src/semantic.cpp`,
`include/dim_checker.hpp`, `src/dim_checker.cpp`,
`include/cfg.hpp`, `src/cfg.cpp`, `include/cfg_builder.hpp`, `src/cfg_builder.cpp`,
`include/interpreter.hpp`, `src/interpreter.cpp`,
`include/interval_engine.hpp`, `src/interval_engine.cpp`,
`CMakeLists.txt`

**New tokens:** `KwReturn`, `KwArr`, `LBracket`, `RBracket`

**New AST nodes (6):**
- `FnDeclNode` (Stmt) — `fn name(params) { body }`
- `ReturnNode` (Stmt) — `return [expr] ;`
- `ArrayDeclNode` (Stmt) — `name = arr[N] ;` (N = positive INT_LITERAL)
- `ArrayAssignNode` (Stmt) — `name[idx] = rhs ;`
- `UserCallExpr` (Expr) — `name(args...)` user function call
- `ArrayIndexExpr` (Expr) — `name[idx]` array element read

**Symbol table additions:**
- `FunctionEntry` struct: `{name, params, body_ptr, decl_loc}`
- `SymbolTable::register_fn / lookup_fn`
- `Symbol::is_array`, `Symbol::array_size` fields

**Semantic rules enforced:**
- No self-recursion (direct); `return` only inside `fn` body
- Arity checking; function/variable name uniqueness
- Array size ≥ 1; array index/assign only on array variables

**CFG inlining strategy:**
- `FnDeclNode` → register body/params in `m_fn_bodies`/`m_fn_params` (no code emitted)
- `UserCallExpr` → inline callee with param assignments; placeholder-patch `TermJump` to real continuation block
- New instructions: `InstrArrayDecl`, `InstrArrayRead`, `InstrArrayWrite` (carry `SourceLocation`)

**Interpreter:**
- `Value::Kind::Array` with `elements: vector<Value>`
- `ReturnSignal` struct thrown/caught within `eval_user_call` (clean call-frame exit)
- Runtime bounds checking on array read/write → `AURA-E-RUNTIME`
- Constructor gains `const SymbolTable* sym_tbl` for function lookup

**Interval engine:**
- `InstrArrayDecl` → seeds `m_array_sizes[name] = size`
- `InstrArrayRead`/`InstrArrayWrite` → `check_bounds(idx_interval, size, loc)`
- `AURA-W-BOUNDS` emitted when `idx.lo < 0` or `idx.hi ≥ size`

---

## Phases Remaining

### Phase 9 — Polish & VS Code (NOT STARTED)

### Phase 8 — Dataset & Stretch (NOT STARTED)
- Curate 100–150 `.phx` test programs from physics lab practicals
- Run Mode A (baseline interval only) vs Mode B (+ quantity constraints)
- Record: false positives, false negatives, precision/recall, mean analysis time (ms)
- Optional: Bounded Reversibility Analyser (`x = x ^ key`, `x = x + k`, `x = x * k`)
  - `x * k` reversible iff `gcd(k, 2³²) = 1` (k is odd)

- `--json` diagnostics already working (Phase 5)
- Lightweight TypeScript VS Code extension (~100 lines):
  - `.phx` TextMate syntax highlighting
  - Invoke `aura check --json` on save → show squiggles
- Regression hardening: run full test suite + dataset programs

---

## Diagnostic Codes Reference

| Code | Severity | Phase | Condition |
|------|----------|-------|-----------|
| `AURA-E-PARSE` | Error | 2 | Syntax error |
| `AURA-E-SEMANTIC` | Error | 3 | Undefined var, bad quantity, duplicate unit |
| `AURA-E-DIM-MISMATCH` | Error | 4 | Incompatible dimensions in `+`/`-`/comparison |
| `AURA-W-DIVZERO` | Warning | 6 | Possible division by zero |
| `AURA-W-NEG-SQRT` | Warning | 6 | Possible sqrt of negative |
| `AURA-W-OVERFLOW` | Warning | 6 | int interval exceeds `[-2³¹, 2³¹-1]` |
| `AURA-W-BOUNDS` | Warning | 7 | Array index out of bounds |
| `AURA-E-RUNTIME` | Error | 5 | Runtime error (div-by-zero, sqrt of negative) |

---

## Key Architectural Decisions

1. **Single-file model** — no imports/modules in v1. All `.phx` code in one file.
2. **`AssignNode::is_decl`** — parser always produces `AssignNode`; semantic pass sets `is_decl=true` on first occurrence (grammar D1).
3. **`unit_annotation` scope** — only at top-level `rhs_expr` after `=`, not inside sub-expressions (grammar D2).
4. **`input()` bounds must be numeric literals** — not arbitrary expressions (grammar D5), so the interval engine always has concrete closed bounds.
5. **Interval engine on CFG** — the worklist solver operates on the CFG IR (not AST), with branch refinement on `CondBranch` terminators.
6. **`excludes_zero` flag** — the key mechanism for suppressing false DIVZERO warnings. Set by `y != 0` branch refinement AND by quantity constraints (resistance, mass, kelvin_temp).
7. **No SSA, no phi-nodes** — spec explicitly forbids them. Loops use back-edges + widening.
8. **No external runtime deps** — C++20 stdlib + CMake + Catch2 (fetched) only.
9. **No AI-generated compiler logic** — all analysis is deterministic C++.

---

## Git History Summary

```
phase-6-complete  feat(phase-6): interval engine — worklist + DIVZERO/NEG-SQRT
phase-5-complete  feat(phase-5): CFG builder, interpreter, full CLI
phase-4-complete  feat(phase-4): DimVec algebra and DimensionChecker
phase-3-complete  feat(phase-3): SymbolTable and SemanticPass
phase-2-complete  feat(phase-2): Parser, AST, AST pretty-printer
phase-1-complete  feat(phase-1): SourceManager and Lexer
phase-0-complete  docs(phase-0): initial project scaffold
```

---

## Rules for Next Model (from agent.md + AGENTS.md)

- **Language & Build:** C++20, CMake 3.20+, Catch2 v3 only
- **Source of truth:** `docs/spec.md` (and `PHYSIX_AURA_Project_Specification_v1.pdf`)
- **Scope discipline:** build ONLY the requested phase
- **Testing:** every pass needs Catch2 tests; never modify/delete a test to force it green
- **Ambiguity:** if `docs/spec.md` is unclear, stop and ask before writing code
- **Commits:** `feat(phase-N):`, `fix(phase-N):`, `test(phase-N):`, `docs(phase-N):`, `chore:`
- **Tags:** `git tag -a phase-N-complete -m "..."` after every phase passes `ctest`
- **Push:** `git push origin main --tags` after each tag
- **No AI-generated analysis** — all compiler logic must be deterministic C++
