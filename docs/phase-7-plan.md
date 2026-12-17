# Phase 7 Plan — Functions & Arrays

**Goal:** Extend PHYSIX with user-defined functions (`fn`) and fixed-size arrays,
propagating them through every compiler pass and adding static `AURA-W-BOUNDS` checking.

**Spec refs:** §5.1 "Functions & Arrays (Phase 7)", §4.1 safety checks "Array Bounds"  
**Starting state:** Phase 6 complete — 271/271 tests passing.

---

## Locked Design Decisions

### D-A: Explicit `return expr;`
Implicit return (last-expression) is confusing in a language with side-effects and
statements. `return` is explicit, unambiguous, and mirrors every mainstream language.
A function without a `return` statement is **void** (callable only as `expr_stmt`).

### D-B: No recursion in Phase 7
The worklist interval solver has no call-graph abstraction. Recursion would cause
the CFG inliner to loop infinitely. Semantic pass emits `AURA-E-SEMANTIC` on direct
self-call. Mutual recursion is out of scope (single-file model already noted).

### D-C: Call-site CFG inlining
Functions are inlined at the call site (safe with no recursion + single-file model).
The interval engine sees individual instructions — no inter-procedural analysis needed.
This keeps the interval engine unchanged except for three new instruction types.

### D-D: `arr` is a reserved keyword (`KwArr`)
`name = arr[N];` with `arr` as a keyword is the clearest, least ambiguous syntax.
It cannot collide with variable names. This matches how other DSLs handle fixed-size
allocation (`zeros`, `array`, etc.).

### D-E: Array elements are `float`, dimensionless in Phase 7
Tracking per-element dimension vectors requires a separate dimension-array type system —
out of scope for Phase 7. All array elements are dimensionless scalars.
The read result (`data[i]`) is `DIM_DIMENSIONLESS`, `ValueType::Float`.

### D-F: `return` uses a C++ local exception (not a flag)
Propagating a return-value flag through `exec_stmts` / `exec_block` chains is fragile
and infects every call site. A small `ReturnSignal` struct thrown and caught within
`eval_user_call` is clean, contained, and standard practice in tree-walking interpreters.

---

## New Syntax (PHYSIX after Phase 7)

```physix
// ── User-defined function ──────────────────────────────────
fn kinetic_energy(m, v) {
    ke = 0.5 * m * v * v;
    return ke;
}

mass  = 2.0;
speed = 10.0;
energy = kinetic_energy(mass, speed);
print(energy);           // prints: 100

// ── Fixed-size array ──────────────────────────────────────
data    = arr[5];        // allocate 5 elements, all 0.0
data[0] = 9.8;
data[2] = 3.14;
print(data[0]);          // prints: 9.8

// ── AURA-W-BOUNDS example ─────────────────────────────────
i = input(0, 5);
x = data[i];             // AURA-W-BOUNDS: index [0,5] ≥ length 3
```

---

## Sub-Tasks

---

### ST-1 — Token & Grammar Extension
**Status:** `[ ] pending`

**Intent:**
Add `KwReturn`, `KwArr`, `LBracket`, `RBracket` to the token set and update
the EBNF grammar. `KwFn` already exists and needs no new token.

**Expected Outcomes:**
- `include/token.hpp` gains `KwReturn`, `KwArr`, `LBracket`, `RBracket`.
- `src/lexer.cpp` recognises `return`, `arr` as keywords and `[`, `]` as single-char tokens.
- `docs/grammar.ebnf` updated with new productions and disambiguation note D9.
- Existing 271 tests still pass (new tokens don't affect any existing code path yet).

**Todo List:**
1. Add `KwReturn`, `KwArr`, `LBracket`, `RBracket` to `TokenKind` enum in
   [`include/token.hpp`](../include/token.hpp) in their logical groups.
2. Add `"return" → KwReturn` and `"arr" → KwArr` to the keyword map in
   [`src/lexer.cpp`](../src/lexer.cpp).
3. Add `'[' → LBracket` and `']' → RBracket` in the single-char switch in `src/lexer.cpp`.
4. Update `src/lexer.cpp` `token_kind_name()` with the four new names.
5. Update `docs/grammar.ebnf`:
   - Add `fn_decl`, `return_stmt`, `array_decl`, `array_assign`, `array_index_expr`
     productions.
   - Add disambiguation note **D9**: `IDENT '['` at primary level → array index;
     `IDENT '('` → user function call; plain `IDENT` → variable reference.

**Relevant Context:**
- [`include/token.hpp`](../include/token.hpp) — `TokenKind` enum, keyword map comment.
- [`src/lexer.cpp`](../src/lexer.cpp) — `s_keywords` hash map, single-char dispatch switch.

---

### ST-2 — AST Extension
**Status:** `[ ] pending`

**Intent:**
Add six new AST node types (four Stmt, two Expr) without touching any existing node.
The `std::variant` nature of `Expr`/`Stmt` means additions are non-breaking;
visitor sites only need extending, not rewriting.

**New nodes:**

| Node | Kind | Members |
|------|------|---------|
| `FnDeclNode` | Stmt | `loc`, `name`, `params: vector<string>`, `body: BlockNode` |
| `ReturnNode` | Stmt | `loc`, `value: optional<Expr>` |
| `ArrayDeclNode` | Stmt | `loc`, `name`, `size: int64_t` |
| `ArrayAssignNode` | Stmt | `loc`, `name`, `index: Expr`, `value: Expr` |
| `UserCallExpr` | Expr | `loc`, `fn_name`, `args: vector<Expr>` |
| `ArrayIndexExpr` | Expr | `loc`, `name`, `index: Expr` |

**Expected Outcomes:**
- All six structs added to [`include/ast.hpp`](../include/ast.hpp).
- `Stmt` variant alias updated: `FnDeclNode`, `ReturnNode`, `ArrayDeclNode`, `ArrayAssignNode` added.
- `Expr` variant alias updated: `UserCallExpr`, `ArrayIndexExpr` added.
- `src/ast_printer.cpp` prints S-expressions for all six new node types (used by parser tests).

**Todo List:**
1. Add `FnDeclNode` struct to `include/ast.hpp`.
2. Add `ReturnNode` struct to `include/ast.hpp`.
3. Add `ArrayDeclNode` struct to `include/ast.hpp`.
4. Add `ArrayAssignNode` struct to `include/ast.hpp`.
5. Add `UserCallExpr` struct to `include/ast.hpp`.
6. Add `ArrayIndexExpr` struct to `include/ast.hpp`.
7. Update `Stmt` and `Expr` variant aliases to include all six new types.
8. Add S-expression printing cases to `src/ast_printer.cpp` for all six new types,
   following the exact same pattern as existing nodes.

**Relevant Context:**
- [`include/ast.hpp`](../include/ast.hpp) — existing variant aliases, node structs.
- [`src/ast_printer.cpp`](../src/ast_printer.cpp) — existing `std::visit` printing pattern to follow.

---

### ST-3 — Parser Extension
**Status:** `[ ] pending`

**Intent:**
Wire new tokens and AST nodes into the parser. All disambiguation happens by
lookahead (`peek(0)` / `peek(1)`) without backtracking.

**Key disambiguation logic:**

| Context | Lookahead | Action |
|---------|-----------|--------|
| Statement, `KwFn` | — | `parse_fn_decl()` |
| Statement, `KwReturn` | — | `parse_return()` |
| Statement, `Ident`, `peek(1)==LBracket` | — | `parse_array_assign()` |
| Statement, `Ident`, `peek(1)==Eq` | — | existing `parse_assign()` |
| Statement, `KwArr` | unreachable as stmt | error |
| Primary, `Ident`, `peek(1)==LParen` | — | `UserCallExpr` |
| Primary, `Ident`, `peek(1)==LBracket` | — | `ArrayIndexExpr` |
| Primary, `KwArr` | — | error (must appear in `name = arr[N];` form only) |

**Expected Outcomes:**
- `parse_statement()` correctly routes all 6 new statement forms.
- `parse_primary()` correctly routes `UserCallExpr` and `ArrayIndexExpr`.
- `parse_fn_decl()` parses `fn name(p1, p2, ...) { body }`.
- `parse_return()` parses `return [expr] ;`.
- `parse_array_assign()` parses `name[idx] = rhs ;`.
- `parse_assign()` gains a new branch: when `peek()` is `KwArr` → `ArrayDeclNode`
  (`name = arr[N];`).
- `synchronise()` gains `KwFn` and `KwReturn` as restart tokens.
- All 271 existing tests still pass.

**Todo List:**
1. Add `parse_fn_decl()`, `parse_return()`, `parse_array_assign()` to
   [`include/parser.hpp`](../include/parser.hpp) private section.
2. In `parse_statement()`: add `case KwFn:` → `parse_fn_decl()`.
3. In `parse_statement()`: add `case KwReturn:` → `parse_return()`.
4. In `parse_statement()` Ident branch: add `peek(1).kind == LBracket` check →
   `parse_array_assign()` before the existing `Eq` check.
5. In `parse_assign()` (or inline in `parse_statement()` Ident branch after `=`):
   if next token is `KwArr` → consume `arr`, `[`, int literal `N`, `]`, `;` →
   `ArrayDeclNode`.
6. Implement `parse_fn_decl()`: `fn` name `(` [param {`,` param}] `)` `{` block `}`.
7. Implement `parse_return()`: `return` [expr] `;`.
8. Implement `parse_array_assign()`: name `[` expr `]` `=` rhs_expr `;`.
9. In `parse_primary()` Ident case: check `peek(1)`:
   - `LParen` → consume name + `(` + comma-sep args + `)` → `UserCallExpr`.
   - `LBracket` → consume name + `[` + expr + `]` → `ArrayIndexExpr`.
   - otherwise → existing `IdentExpr`.
10. Add `KwFn`, `KwReturn` to `synchronise()` restart switch.

**Relevant Context:**
- [`src/parser.cpp`](../src/parser.cpp) — `parse_statement()` lines 95–164,
  `parse_primary()` lines 416–540, `synchronise()` lines 56–74.
- [`include/parser.hpp`](../include/parser.hpp) — class declaration.

---

### ST-4 — Symbol Table Extension
**Status:** `[ ] pending`

**Intent:**
Add `FunctionEntry` for function lookup and extend `Symbol` with array metadata,
using the exact same pattern as `UnitEntry` / `register_unit` / `lookup_unit`.

**Expected Outcomes:**
- `Symbol` gains `bool is_array = false` and `int64_t array_size = 0`.
- `FunctionEntry` struct added: `{ name, params: vector<string>, body: const BlockNode*, decl_loc }`.
- `SymbolTable` gains `register_fn()` and `lookup_fn()`.

**Todo List:**
1. Add `is_array` and `array_size` fields to `Symbol` struct in
   [`include/symbol_table.hpp`](../include/symbol_table.hpp).
2. Add `FunctionEntry` struct to `include/symbol_table.hpp`.
3. Add `bool register_fn(const FunctionEntry& fn)` to `SymbolTable` (returns false on duplicate).
4. Add `const FunctionEntry* lookup_fn(const std::string& name) const` to `SymbolTable`.
5. Add `m_functions: unordered_map<string, FunctionEntry>` private member.
6. Implement both methods in [`src/symbol_table.cpp`](../src/symbol_table.cpp),
   mirroring the `register_unit` / `lookup_unit` pattern exactly.

**Relevant Context:**
- [`include/symbol_table.hpp`](../include/symbol_table.hpp) — `UnitEntry`, `Symbol` structs.
- [`src/symbol_table.cpp`](../src/symbol_table.cpp) — `register_unit` / `lookup_unit` to mirror.

---

### ST-5 — Semantic Pass Extension
**Status:** `[ ] pending`

**Intent:**
Validate all Phase 7 constructs. The semantic pass is the enforcement layer for
all naming, arity, scope, and no-recursion rules.

**Rules to enforce:**

| Construct | Rule | Error code |
|-----------|------|------------|
| `FnDeclNode` | name ≠ existing variable or function | `AURA-E-SEMANTIC` |
| `FnDeclNode` | params are plain identifiers, unique within list | `AURA-E-SEMANTIC` |
| `ReturnNode` | only inside a function body | `AURA-E-SEMANTIC` |
| `UserCallExpr` | function must be declared | `AURA-E-SEMANTIC` |
| `UserCallExpr` | arg count == param count | `AURA-E-SEMANTIC` |
| `UserCallExpr` | call target ≠ currently-defining function (no recursion) | `AURA-E-SEMANTIC` |
| `ArrayDeclNode` | size ≥ 1 | `AURA-E-SEMANTIC` |
| `ArrayDeclNode` | name ≠ existing variable | `AURA-E-SEMANTIC` |
| `ArrayIndexExpr` / `ArrayAssignNode` | name must be an array | `AURA-E-SEMANTIC` |

**Expected Outcomes:**
- `visit_stmt` dispatches on all 4 new Stmt types.
- `visit_expr` dispatches on `UserCallExpr` and `ArrayIndexExpr`.
- All rules above produce correct `AURA-E-SEMANTIC` diagnostics.
- Existing 271 tests unaffected.

**Todo List:**
1. Add `m_in_function: bool` and `m_current_fn: string` private state to `SemanticPass`
   in [`include/semantic.hpp`](../include/semantic.hpp).
2. Add private method declarations: `visit_fn_decl`, `visit_return`,
   `visit_array_decl`, `visit_array_assign`, `visit_user_call`, `visit_array_index`.
3. Update `visit_stmt()` lambda to dispatch on `FnDeclNode`, `ReturnNode`,
   `ArrayDeclNode`, `ArrayAssignNode`.
4. Update `visit_expr()` to handle `UserCallExpr` and `ArrayIndexExpr`.
5. Implement `visit_fn_decl`: check name uniqueness, `register_fn`, push scope,
   bind params as `Symbol{Float}`, set `m_in_function=true` / `m_current_fn`,
   visit body, pop scope, clear flags.
6. Implement `visit_return`: emit error if `!m_in_function`; visit value expr if present.
7. Implement `visit_user_call`: `lookup_fn`, check arity, check `!= m_current_fn`,
   visit each arg expr.
8. Implement `visit_array_decl`: check name uniqueness, declare `Symbol{is_array=true,
   array_size=N, type=Float}`.
9. Implement `visit_array_assign`: verify name is array, visit index expr, visit rhs expr.
10. Implement `visit_array_index`: verify name is array, visit index expr; return `ValueType::Float`.

**Relevant Context:**
- [`include/semantic.hpp`](../include/semantic.hpp) / [`src/semantic.cpp`](../src/semantic.cpp).
- [`include/symbol_table.hpp`](../include/symbol_table.hpp) — updated `Symbol`, `FunctionEntry`.

---

### ST-6 — Dimension Checker Extension
**Status:** `[ ] pending`

**Intent:**
Extend `DimChecker` to handle the 4 new Stmt types and 2 new Expr types.
Per design decision D-E: arrays are dimensionless; function return type is dimensionless.

**Expected Outcomes:**
- `check_stmt` dispatches on `FnDeclNode`, `ReturnNode`, `ArrayDeclNode`, `ArrayAssignNode`.
- `check_expr` dispatches on `UserCallExpr` → `DIM_DIMENSIONLESS`,
  `ArrayIndexExpr` → `DIM_DIMENSIONLESS`.
- `check_fn_decl` visits function body (so `AURA-E-DIM-MISMATCH` is caught inside functions).
- `check_return` checks that the return expression is dimensionless (array/fn scope).
- Existing 271 dim tests unaffected.

**Todo List:**
1. Add private method declarations to [`include/dim_checker.hpp`](../include/dim_checker.hpp):
   `check_fn_decl`, `check_return`, `check_array_decl`, `check_array_assign`.
2. Update `check_stmt` `std::visit` lambda in [`src/dim_checker.cpp`](../src/dim_checker.cpp)
   to dispatch on the 4 new Stmt types.
3. Update `check_expr` `std::visit` lambda to dispatch on `UserCallExpr` and `ArrayIndexExpr`.
4. Implement `check_fn_decl`: visit body stmts (uses existing `check_stmts` helper).
5. Implement `check_return`: if value present, call `check_expr` on it.
6. Implement `check_array_decl`: no-op (no dimension to check on allocation).
7. Implement `check_array_assign`: check that rhs `check_expr` returns `DIM_DIMENSIONLESS`.
8. Implement `check_array_index` / `check_user_call` in `check_expr`: return `DIM_DIMENSIONLESS`.

**Relevant Context:**
- [`include/dim_checker.hpp`](../include/dim_checker.hpp) / [`src/dim_checker.cpp`](../src/dim_checker.cpp) —
  `check_stmt` and `check_expr` visitor lambda pattern to extend.

---

### ST-7 — CFG Builder Extension
**Status:** `[ ] pending`

**Intent:**
Add three new CFG instruction types for array operations and implement inline
function expansion in the CFG builder.

**New CFG instructions:**

```cpp
struct InstrArrayDecl  { std::string name; int64_t size; };
struct InstrArrayRead  { std::string dest; std::string arr; Operand idx; };
struct InstrArrayWrite { std::string arr;  Operand idx;    Operand val; };
```

**Function inlining strategy:**
- `FnDeclNode` at top-level: register the body pointer in a local map (no instructions emitted).
- `UserCallExpr` at a call site: bind argument operands to fresh tmp variables
  (one `InstrAssign` per param), recursively call `lower_stmts` on the body.
  `ReturnNode` → emit `InstrAssign dest = return_val` and jump to the continuation block.
  The continuation destination is stored in a stack (`m_return_dest`) pushed/popped per call.

**Expected Outcomes:**
- `include/cfg.hpp` gains `InstrArrayDecl`, `InstrArrayRead`, `InstrArrayWrite`.
- `using Instr` variant updated.
- `cfg_to_dot` stringifies all three new types.
- `lower_fn_decl` registers body; `lower_array_decl/assign/index` emit correct instructions.
- `lower_user_call` inlines the callee and returns the result `Operand`.
- `lower_return` assigns to the current return destination and jumps to continuation.

**Todo List:**
1. Add `InstrArrayDecl`, `InstrArrayRead`, `InstrArrayWrite` structs to
   [`include/cfg.hpp`](../include/cfg.hpp).
2. Update `using Instr` alias in `include/cfg.hpp` to include the three new types.
3. Update `cfg_to_dot()` in [`src/cfg.cpp`](../src/cfg.cpp) to handle new instruction types.
4. Add `m_fn_bodies: unordered_map<string, const BlockNode*>` private member to `CfgBuilder`.
5. Add `m_return_dest: vector<pair<string,uint32_t>>` stack (return var name + continuation block id).
6. Add `lower_fn_decl`, `lower_return`, `lower_array_decl`, `lower_array_assign` to
   [`include/cfg_builder.hpp`](../include/cfg_builder.hpp) / [`src/cfg_builder.cpp`](../src/cfg_builder.cpp).
7. Add `lower_user_call`, `lower_array_index` expression lowering methods.
8. Wire all 4 new Stmt and 2 new Expr types into `lower_stmt` and `lower_expr` dispatch lambdas.
9. Implement `lower_fn_decl`: store `body_ptr` in `m_fn_bodies`, emit no instructions.
10. Implement `lower_array_decl`: emit `InstrArrayDecl{name, size}`.
11. Implement `lower_array_index`: emit `InstrArrayRead{tmp, name, idx_op}`, return tmp operand.
12. Implement `lower_array_assign`: emit `InstrArrayWrite{name, idx_op, val_op}`.
13. Implement `lower_user_call`: look up body in `m_fn_bodies`; create a fresh tmp for
    return value; push `{tmp, continuation_bb}` onto `m_return_dest`; emit param assignments;
    call `lower_stmts(body)`; pop return dest; return `Operand::var(tmp)`.
14. Implement `lower_return`: get `m_return_dest.back()`; emit `InstrAssign{dest, src}`;
    emit `TermJump{continuation_bb}` on current block; call `m_cfg->new_block("after_return")`
    (unreachable block to satisfy builder invariants).

**Relevant Context:**
- [`include/cfg.hpp`](../include/cfg.hpp) — `Instr` variant, `cfg_to_dot` declaration.
- [`include/cfg_builder.hpp`](../include/cfg_builder.hpp) / [`src/cfg_builder.cpp`](../src/cfg_builder.cpp) —
  `lower_stmt`, `lower_expr` lambdas to extend, `emit()` / `fresh()` helpers.

---

### ST-8 — Interpreter Extension
**Status:** `[ ] pending`

**Intent:**
Execute user function calls (new call frame per invocation) and array operations.
Uses a `ReturnSignal` local exception for clean `return` propagation (design D-F).

**Value changes:** Add `Kind::Array` with `std::vector<Value> elements`.

**Expected Outcomes:**
- `Value` has `Kind::Array` and `std::vector<Value> elements`.
- `eval_user_call` pushes a fresh scope, binds params, executes body, catches `ReturnSignal`.
- Arrays are stored as `Value{Kind::Array, elements=vector<N zeros>}` in the env.
- `eval_array_index` performs runtime bounds check → `AURA-E-RUNTIME` on failure.
- `exec_array_assign` performs runtime bounds check → `AURA-E-RUNTIME` on failure.
- All 271 existing interpreter tests pass.

**Todo List:**
1. Add `Kind::Array` and `std::vector<Value> elements` to `Value` in
   [`include/interpreter.hpp`](../include/interpreter.hpp).
2. Add `static Value from_array(std::size_t size)` factory.
3. Add `struct ReturnSignal { Value val; };` just before `Interpreter` class declaration.
4. Add private method declarations: `exec_fn_decl`, `exec_return`,
   `exec_array_decl`, `exec_array_assign`, `eval_user_call`, `eval_array_index`.
5. Update `exec_stmt` lambda in [`src/interpreter.cpp`](../src/interpreter.cpp)
   to dispatch on `FnDeclNode`, `ReturnNode`, `ArrayDeclNode`, `ArrayAssignNode`.
6. Update `eval` lambda to dispatch on `UserCallExpr` and `ArrayIndexExpr`.
7. Implement `exec_fn_decl`: no-op (body already accessible via symbol table).
8. Implement `eval_user_call`: `lookup_fn`; push scope; bind each arg to param name;
   wrap `exec_stmts(body)` in try/catch `ReturnSignal`; pop scope; return signal value
   (or `Value::from_int(0)` for void).
9. Implement `exec_return`: throw `ReturnSignal{eval(node.value)}` (or
   `ReturnSignal{Value::from_int(0)}` if void).
10. Implement `exec_array_decl`: call `Value::from_array(N)` and `set_var(name, v)`.
11. Implement `eval_array_index`: `get_var(name)`; check `idx < 0 || idx >= size` →
    `error(..., "AURA-E-RUNTIME: array index out of bounds")`, return `0`; else return element.
12. Implement `exec_array_assign`: `get_var(name)` as array; check bounds; set element;
    `set_var(name, updated)`.

**Relevant Context:**
- [`include/interpreter.hpp`](../include/interpreter.hpp) / [`src/interpreter.cpp`](../src/interpreter.cpp).
- `get_var` / `set_var` / `push_scope` / `pop_scope` helpers (lines 49–67 of `interpreter.cpp`).

---

### ST-9 — Interval Engine Extension
**Status:** `[ ] pending`

**Intent:**
Add `AURA-W-BOUNDS` checking for array index intervals and handle the 3 new CFG
instruction types in the transfer function. No other changes needed (function inlining
means the engine sees individual instructions — it is fully transparent to functions).

**Expected Outcomes:**
- `apply_instr` handles `InstrArrayDecl`, `InstrArrayRead`, `InstrArrayWrite`.
- `AURA-W-BOUNDS` emitted with source location when `idx.lo < 0` or `idx.hi ≥ size`.
- Result of `InstrArrayRead` → `Top` (elements are unconstrained from the engine's perspective).
- Existing 271 interval tests unaffected.

**Todo List:**
1. Add `m_array_sizes: unordered_map<string, int64_t>` private member to `IntervalEngine`
   in [`include/interval_engine.hpp`](../include/interval_engine.hpp).
2. Add `check_bounds(const AbstractVal& idx, int64_t size, SourceLocation loc)` private helper.
3. In `apply_instr` in [`src/interval_engine.cpp`](../src/interval_engine.cpp):
   add branches for `InstrArrayDecl` (store size in `m_array_sizes`),
   `InstrArrayRead` (look up size, call `check_bounds`, set `state[dest] = Top`),
   `InstrArrayWrite` (look up size, call `check_bounds`).
4. Implement `check_bounds`: if `val` is `Bottom` → no warn; if `val` is interval and
   `lo < 0` → emit `AURA-W-BOUNDS "index lower bound N < 0"`;
   if `hi ≥ size` → emit `AURA-W-BOUNDS "index upper bound N ≥ length M"`.
5. Provide a source location: `InstrArrayRead`/`Write` need to carry a `SourceLocation`.
   Add `SourceLocation loc` field to `InstrArrayRead` and `InstrArrayWrite` structs
   (in `cfg.hpp`) so the interval engine can report the right source span.

**Relevant Context:**
- [`include/interval_engine.hpp`](../include/interval_engine.hpp) /
  [`src/interval_engine.cpp`](../src/interval_engine.cpp) — `apply_instr` method.
- [`include/interval.hpp`](../include/interval.hpp) — `AbstractVal`, `is_bottom`, `lo`, `hi`.

---

### ST-10 — Catch2 Test Suite
**Status:** `[ ] pending`

**Intent:**
Write `tests/test_phase7.cpp` covering all new language features and diagnostics.
Target: ≥ 50 new test cases on top of the existing 271.

**Coverage targets:**

| Category | Test scenarios |
|----------|---------------|
| Parser (S-expr) | `fn` decl, `return`, array decl, array assign, array index, user call |
| Semantic errors | wrong arg count, return outside fn, self-recursion, bad array name, size < 1 |
| Interpreter | fn returns correct value, void fn, multi-arg fn, array read/write, nested fn calls |
| Interval engine | `AURA-W-BOUNDS` triggered (index ≥ N), suppressed (index provably in range), `< 0` lower bound |
| Integration | fn using array index, physics formula as fn (kinetic energy, Ohm's law) |

**Expected Outcomes:**
- `tests/test_phase7.cpp` added.
- Registered in `CMakeLists.txt` as `test_phase7`.
- `ctest --output-on-failure` → 271 + N all green.

**Todo List:**
1. Create `tests/test_phase7.cpp` with `run_prog` and `run_ie` helpers (copy pattern from
   [`tests/test_interp.cpp`](../tests/test_interp.cpp) and
   [`tests/test_interval.cpp`](../tests/test_interval.cpp)).
2. Write parser S-expression tests for all 6 new node types.
3. Write semantic error tests for all 6 rules in ST-5.
4. Write interpreter execution tests.
5. Write interval engine `AURA-W-BOUNDS` tests (triggered and suppressed cases).
6. Write 2–3 integration tests using physics formulas.
7. Register in [`CMakeLists.txt`](../CMakeLists.txt):
   ```cmake
   add_executable(test_phase7 tests/test_phase7.cpp)
   target_link_libraries(test_phase7 PRIVATE aura_core Catch2::Catch2WithMain)
   catch_discover_tests(test_phase7)
   ```
8. Run `cmake --build build --parallel 4 && ctest --output-on-failure`.

**Relevant Context:**
- [`tests/test_interp.cpp`](../tests/test_interp.cpp) — `run_prog` helper to copy.
- [`tests/test_interval.cpp`](../tests/test_interval.cpp) — `IEResult` helper to copy.
- [`CMakeLists.txt`](../CMakeLists.txt) — lines 44–83, existing test registration pattern.

---

### ST-11 — HANDOFF.md Update, Commit & Tag
**Status:** `[ ] pending`

**Intent:**
Final housekeeping: document Phase 7 in `HANDOFF.md`, commit, tag, push.

**Todo List:**
1. Update [`HANDOFF.md`](../HANDOFF.md):
   - Add Phase 7 section (new files, test count, `AURA-W-BOUNDS` diagnostic).
   - Update "Phases Remaining" to show Phase 7 as complete.
   - Update test count.
2. `git add . && git commit -m "feat(phase-7): user functions, fixed arrays, AURA-W-BOUNDS"`.
3. `git tag -a phase-7-complete -m "Phase 7: Functions & Arrays complete"`.
4. `git push origin main --tags`.

---

## Implementation Order & Parallelism

```
ST-1  tokens & grammar
  │
  ▼
ST-2  AST nodes
  │
  ├──────────────┐
  ▼              ▼
ST-3 parser   ST-4 symbol table
  │              │
  └──────┬───────┘
         ▼
      ST-5 semantic
         │
         ▼
      ST-6 dim checker
         │
         ▼
      ST-7 CFG builder
         │
      ┌──┴──┐
      ▼     ▼
  ST-8    ST-9
interp   interval
      │     │
      └──┬──┘
         ▼
      ST-10 tests
         │
         ▼
      ST-11 commit
```

ST-3 and ST-4 are independent and can be done back-to-back quickly.
ST-8 and ST-9 are independent after ST-7 and can be developed in parallel.

---

## Diagnostic Codes Added in Phase 7

| Code | Severity | Condition |
|------|----------|-----------|
| `AURA-W-BOUNDS` | Warning | Array index interval extends below `0` or `≥ length` |
| `AURA-E-RUNTIME` | Error | Runtime array out-of-bounds (interpreter) |

(The `AURA-E-RUNTIME` code already existed from Phase 5 division-by-zero at runtime.)
