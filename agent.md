## Strict Engineering Rules
- Language & Build: C++20, CMake (3.20+), Catch2 (v3) for unit tests.
- Source of Truth: `docs/spec.md` defines all PHYSIX and AURA behavior.
- Scope Discipline: Build ONLY the phase requested. Do not add unrequested features.
- Testing: Every pass requires Catch2 unit tests for both valid inputs and expected errors/warnings. Never modify or delete a test to make it pass.
- Ambiguity: If `docs/spec.md` is unclear, stop and ask before writing code.
- Explanations: After each task, explain the implementation simply.
