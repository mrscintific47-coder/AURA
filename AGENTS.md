# AGENTS.md — IBM Bob Workflow Governance

This file governs how IBM Bob (the AI assistant) participates in the PHYSIX/AURA
project. All compiler logic lives strictly in deterministic C++ code; Bob's role
is implementation, review, and documentation only.

---

## Modes & Their Roles

| Mode   | When to use |
|--------|-------------|
| **Plan**  | Before starting a phase — decompose requirements, identify edge cases, decide on data structures. No code yet. |
| **Agent** | During a phase — write C++ source, CMake, and Catch2 tests. |
| **Ask**   | After a phase — clarify spec ambiguities, review design decisions, discuss research tradeoffs. |

---

## Commit Convention

All commits follow [Conventional Commits](https://www.conventionalcommits.org/):

```
<type>(phase-N): <short description>

[optional body]
```

### Types

| Type     | Use for |
|----------|---------|
| `feat`   | New language/compiler feature |
| `fix`    | Bug fix in existing code |
| `test`   | Adding or fixing Catch2 tests |
| `docs`   | Documentation, spec, grammar updates |
| `chore`  | Build system, CMake, CI, tooling |
| `refactor` | Internal restructuring with no behavior change |

### Phase Tags

Each completed phase is tagged:

```
git tag -a phase-N-complete -m "Phase N: <name> complete"
```

| Tag                  | Phase |
|----------------------|-------|
| `phase-0-complete`   | Grammar (EBNF) |
| `phase-1-complete`   | Lexer |
| `phase-2-complete`   | Parser |
| `phase-3-complete`   | Semantics |
| `phase-4-complete`   | Dimension Checker |
| `phase-5-complete`   | CFG + Interpreter |
| `phase-6-complete`   | Interval Engine |
| `phase-7-complete`   | Functions & Arrays |
| `phase-8-complete`   | Dataset & Stretch |
| `phase-9-complete`   | Polish & VS Code |

---

## Workflow Per Phase

```
1. [Plan mode]   Review spec section → decompose → identify risks
2. [Agent mode]  Implement C++ source files
3. [Agent mode]  Write Catch2 tests (never delete/modify to force pass)
4. [Agent mode]  cmake --build + ctest → all tests green
5. [Ask mode]    Review, clarify, document
6. [git]         git add . && git commit -m "feat(phase-N): ..."
7. [git]         git tag -a phase-N-complete -m "Phase N complete"
8. [git]         git push && git push --tags
```

---

## Hard Rules

- **No AI-generated compiler logic** — all analysis must come from deterministic C++.
- **No external runtime dependencies** — C++20 stdlib + CMake + Catch2 only.
- **No skipping tests** — a phase is not complete until `ctest` is fully green.
- **No scope creep** — only build what the current phase requires.
- **Source of truth** — `docs/spec.md` (and `docs/grammar.ebnf` for Phase 0).
  When the spec is ambiguous, stop and ask before writing code.
