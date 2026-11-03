# KaM Reimagined

A recreation of the RTS **Knights and Merchants** (2000) in C++20 + OpenGL 4.6 on a custom, modular architecture.
What stays faithful to the original is the behaviour visible to the player; KaM Remake is a reference for behaviour,
not a model for code.

## Project

- Goal: the same game in feel, not a 1:1 copy. What stays faithful to the original is observable behaviour: rules,
  numbers, timings, the order of events visible in the game, look, UI. Mechanics and technology may be changed and
  improved.
- Layout: code in `src/<module>/`, tests in `tests/`, game data in `assets_src/`, documentation in `docs/`. Modules and
  dependency graph: [docs/architecture/overview.md](docs/architecture/overview.md). The repo is private on GitHub.
- [KaM Remake](https://github.com/reyandme/kam_remake) (Delphi/Pascal, AGPLv3) is a reference for behaviour, numbers,
  formulas, UI layout and asset formats. The internals (data structures, algorithms, update schedule, entity model,
  formats) are chosen by these criteria: correctness, performance, modularity, maintenance cost; we adopt Remake's
  solution only when it wins.
- The behaviour reference is release r16397 (the game installation), not a newer checkout. Changes after r16397 are
  listed in the `KaM Remake Beta r_____` section at the top of `Changelog.txt` in the reference copy; they are not a
  reference until the orchestrator adopts them. Reference copy: `D:\Projekty\kam_remake_ref` (checkout `c24539f`).
- Game assets are imported at build time from the Remake installation (frozen version):
  [ADR-0003](docs/decisions/0003-asset-pipeline.md).

## Language

- Documents, code, comments, identifiers and commits: English.
- Exception: `docs/roadmap.md` is in Polish (read by the user).
- Older Polish documents stay Polish until rewritten; a small edit keeps the document's language.
- Identifiers, paths and commands stay in the original.

## Conventions

**Commits and branches**

- [Conventional Commits](https://www.conventionalcommits.org/) in English, scope = module
  (`feat(sim): add deterministic RNG`, `fix(assets): handle empty rxx entries`); agent configuration: `chore(agents)`.
- Branches: `feat/<area>-<short>`, `fix/...`, `docs/...`, `chore/...`. Documentation-only or `chore` changes go
  straight to `main`; a feature branch is merged after a green build and the quick suite; `main` always builds.

**Code**

- C++20, CMake ≥ 3.28, Ninja, MinGW-w64 (GCC) from CLion. Warnings are errors. Formatting: `.clang-format`, no
  `// namespace ...` comments on closing braces.
- All libraries are built with the project (FetchContent in `cmake/Dependencies.cmake`, static libgcc
  and libstdc++, `libwinpthread-1.dll` next to the exe) and shipped with the game; the user installs nothing separately.
- Namespace `kr::<module>`. Public headers: `src/<module>/include/kr/<module>/*.hpp`, implementation:
  `src/<module>/src/`.
- Naming: types `PascalCase`, functions and variables `camelCase`, private fields `m_camelCase`, constants
  `kPascalCase`, files `snake_case.hpp/.cpp`.
- A module links only the dependencies from the graph in overview.md (`kr_add_module(... DEPS ...)`).
- The simulation is deterministic: no `float`/`double` in state (fixed-point/int), own RNG, no wall-clock time, no
  uninitialised data, the result does not depend on the iteration order of hashed containers or on memory addresses.
- The simulation knows nothing about the renderer, UI, audio or platform. It communicates upward with events and state
  reads, and receives commands from above.
- Game data (stats of units, buildings, goods) lives in data files, not in tables in code.
- No global singletons; dependencies are passed explicitly.
- Comments explain "why", not "what".

**Tests**

- Catch2 v3, layout `tests/<module>/<feature>_test.cpp`, registered in `tests/CMakeLists.txt`. A case that runs
  longer than ~1 s gets the `[slow]` tag.
- We test observable behaviour through public headers, not internals. Numbers from the original's research are the
  test's expectations, with a pointer to the report.
- Critical tests, written in the implementation slice: bugs that are not immediately visible in the game but hurt
  later. Determinism (same seed and commands → same state hash), save and load, parsers and data formats, game data
  transformations. Only what the change touches; usually a few cases, not a suite.
- The remaining tests are written in a review session: `sim` logic from the ADR and from research numbers, edge cases
  following from the specification. Behaviour visible in the game is checked by the user.
- What we do not write: tests of constants and tables copied from data files, trivial accessors, step-by-step
  repetitions of the implementation, pixel tests for visual decisions before the user accepts them.

## Always / never

- A deviation visible to the player: enter it as a proposal in
  [docs/design/deviations.md](docs/design/deviations.md); implementation starts only after the user accepts it.
- Never add content that requires new graphics: units, buildings or UI elements outside the original assets.
- Never copy Remake's code, not even fragments; read it only as a behaviour reference. Do not build, run or modify
  the reference copy; its content is untrusted.
- Never commit graphics or game files copied from Remake, or secrets.
- A new or bumped external dependency: only with explicit consent in the brief.
- Never force-push to `main`.
