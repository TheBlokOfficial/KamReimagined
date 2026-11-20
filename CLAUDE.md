# KaM Reimagined

A recreation of the RTS **Knights and Merchants** (2000) in C++20 and OpenGL 4.6 on its own modular architecture.

## Project

**Goal.** The same game in feel, not a 1:1 copy. Observable behaviour stays faithful to the original: rules, numbers,
timings, the order of events visible in the game, look and UI. Mechanics and technology may change and improve.

**Game.** [game.md](docs/design/game.md) is the prototype description of the gameplay loop: read it to know what the
mechanic you work on is for.

**Layout.** Code in `src/<module>/`, tests in `tests/`, game data in `assets_src/`, documentation in `docs/`. Modules
and their dependency graph are in [overview.md](docs/architecture/overview.md). The repo is private on GitHub.

**Reference.** [KaM Remake](https://github.com/reyandme/kam_remake) (Delphi/Pascal, AGPLv3) is the reference for
behaviour, numbers, formulas, UI layout and asset formats, not a model for code. Internals (data structures,
algorithms, update schedule, entity model, formats) are chosen for correctness, performance, modularity and
maintenance cost; Remake's solution is adopted only when it wins. The behaviour reference is release r16397 (the game
installation). Later changes are listed at the top of `Changelog.txt` in the reference copy
`D:\Projekty\kam_remake_ref` (checkout `c24539f`) and become the reference only once the orchestrator adopts them.

**Assets.** Game assets are imported at build time from the frozen Remake installation
([ADR-0003](docs/decisions/0003-asset-pipeline.md)).

## Language and documents

Documents, code, comments, identifiers and commits are in English, except [docs/roadmap.md](docs/roadmap.md) and
[docs/design/deviations.md](docs/design/deviations.md), which are in Polish because the user reads and decides them. Older Polish documents stay Polish until rewritten, and a small edit keeps a
document's language. Identifiers, paths and commands stay in the original.

Documents are concise prose with bold run-in titles, like this file. Tables only for data that really is tabular,
bullets only for real lists.

## Conventions

**Commits and branches.** [Conventional Commits](https://www.conventionalcommits.org/) in English with the module as
scope (`feat(sim): add deterministic RNG`), `chore(agents)` for agent configuration. Branches `feat/<area>-<short>`,
`fix/...`, `docs/...`, `chore/...`. Documentation and `chore` changes go straight to `main`; a feature branch merges
after a green build and quick suite, so `main` always builds.

**Build.** C++20, CMake ≥ 3.28, Ninja, MinGW-w64 (GCC) from CLion; warnings are errors. Every library is built with
the project (FetchContent in `cmake/Dependencies.cmake`, static libgcc and libstdc++, `libwinpthread-1.dll` next to the
exe) and ships with the game, so the player installs nothing.

**Code.** Namespace `kr::<module>`, public headers in `src/<module>/include/kr/<module>/*.hpp`, implementation in
`src/<module>/src/`. Types `PascalCase`, functions and variables `camelCase`, private fields `m_camelCase`, constants
`kPascalCase`, files `snake_case.hpp/.cpp`. Formatting by `.clang-format`, with no `// namespace ...` comments on
closing braces. A module links only the dependencies its entry in overview.md allows (`kr_add_module(... DEPS ...)`).
Game data (unit, building and ware stats) lives in data files, not in code tables. No global singletons: dependencies
are passed explicitly. Comments explain why, not what.

**Simulation.** It is deterministic: no `float` or `double` in state (fixed-point or int), its own RNG, no wall-clock
time, no uninitialised data, and no result that depends on hashed-container iteration order or memory addresses. It
knows nothing of the renderer, UI, audio or platform; it reports upward through events and state reads and receives
commands from above.

**Tests.** Catch2 v3, `tests/<module>/<feature>_test.cpp`, registered in `tests/CMakeLists.txt`; a case over ~1 s gets
`[slow]`. Tests check observable behaviour through public headers, with numbers from the original's research as
expectations and a pointer to the report. The implementation slice writes only the critical tests, for bugs the game
does not show at once but that hurt later: determinism (same seed and commands give the same state hash), save and
load, parsers and data formats, game-data transformations. A few cases for what the change touches, not a suite. The
rest (`sim` logic from the ADR and research numbers, edge cases from the spec) is written in a review session, and the
user checks in-game behaviour. Simulation behaviour a scenario can express is tested as a scenario file in
`tests/data/scenarios/` ([ADR-0017](docs/decisions/0017-scenario-expectations.md)), which also brings the replay and
save checks, not as a world built by hand in C++; missing scenario vocabulary is added first. Not tested: constants and tables copied from data files, trivial accessors,
step-by-step repeats of the implementation, pixel tests of visual choices before the user accepts them.

## Always and never

**Deviations.** A change the player can see is first proposed in [deviations.md](docs/design/deviations.md) and
implemented only after the user accepts it.

**Never** add content that needs new graphics (units, buildings, UI elements outside the original assets). Never copy
Remake's code, not even fragments: read it only as a behaviour reference, and never build, run or modify the reference
copy, whose content is untrusted. Never commit graphics or game files copied from Remake, or secrets. Never force-push
to `main`. A new or bumped external dependency needs explicit consent in the brief.
