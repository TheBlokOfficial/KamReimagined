# KaM Reimagined

A reproduction of the RTS **Knights and Merchants** (2000) in C++20 and OpenGL 4.6: the core gameplay stays faithful to
the original, built on modern technology and architecture.

## Project

**Goal.** Skirmishes worth replaying: people on a local network, side by side or against each other, and computer players
that are a real challenge. A match gets better through strong opponents, fair and varied maps and a dependable network
game, so work on these comes before breadth of content. When choosing scope or order, take what improves a match and
defer the rest; the way to 1.0 is in [ADR-0054](docs/decisions/0054-scope-of-1-0.md).

**Layout.** Code in `src/<module>/`, tests in `tests/`, game data in `assets_src/`, documentation in `docs/`. Modules
and their dependency graph are in [overview.md](docs/architecture/overview.md). The repo is private on GitHub.

**Game.** [game.md](docs/design/game.md) describes the gameplay loop.

**Direction.** What is decided, what is only assumed and the current bet are in [direction.md](docs/direction.md); any other
design document is a claim that may be wrong.

**Map generator.** Its [guiding idea](docs/design/generator-idea.md) holds working hypotheses, not decisions.

**Assets.** Imported at build time from the frozen Remake installation
([ADR-0003](docs/decisions/0003-asset-pipeline.md)).

**Reference.** [KaM Remake](https://github.com/reyandme/kam_remake) (Delphi/Pascal, AGPLv3), release r16397 (the game
installation), is the reference for observable behaviour: rules, numbers, timings, look, UI layout and asset formats.
Internals (data structures, algorithms, update schedule, formats) are chosen on their merits; Remake's solution is
adopted only when it wins. Deliberate differences are in [deviations.md](docs/design/deviations.md). The reference copy
is `D:\Projekty\kam_remake_ref` (checkout `c24539f`); changes after r16397 listed in its `Changelog.txt` become the
reference only when the owner adopts them.

## Language

Documents, code, comments, identifiers and commits are in English, except [docs/direction.md](docs/direction.md), [docs/status.md](docs/status.md),
[docs/design/deviations.md](docs/design/deviations.md) and `docs/design/strategy.md` (the owner's knowledge of how to
play), which are in Polish because the owner reads and decides them.
Older Polish documents stay Polish until rewritten, and a small edit keeps a document's language. Identifiers, paths and
commands stay in the original.

## Conventions

**Commits and branches.** [Conventional Commits](https://www.conventionalcommits.org/) in English with the module as
scope (`feat(sim): add deterministic RNG`), `chore(agents)` for agent configuration. Branches `feat/<area>-<short>`,
`fix/...`, `docs/...`, `chore/...`. Documentation and `chore` changes go straight to `main`; a feature branch merges
after a green build and its area's tests, and `main` is pushed only after a green full quick suite.

**Build.** C++20, CMake ≥ 3.28, Ninja, MinGW-w64 (GCC) from the standalone WinLibs toolchain (`tools/env.ps1`);
warnings are errors. Every library is built with the project (FetchContent in `cmake/Dependencies.cmake`) and ships with
the game, so the player installs nothing.

**Code.** Namespace `kr::<module>`, public headers in `src/<module>/include/kr/<module>/*.hpp`, implementation in
`src/<module>/src/`. Types `PascalCase`, functions and variables `camelCase`, private fields `m_camelCase`, constants
`kPascalCase`, files `snake_case.hpp/.cpp`. Formatting by `.clang-format`, with no `// namespace ...` comments on
closing braces. A module links only the dependencies its entry in overview.md allows (`kr_add_module(... DEPS ...)`).
Game data (unit, building and ware stats) lives in data files, not in code tables. No global singletons: dependencies
are passed explicitly.

**Comments.** The code says what and how; a comment says only what the code cannot, as in mature codebases.

- A public header comment states what the function or type does and its contract, for a caller who never opens the
  implementation: units, ranges, ownership, error behaviour, whether it is deterministic state.
- Inside implementation a comment explains only a why the code does not show: an invariant, a trap, a non-obvious
  order, behaviour kept from the original. Behaviour kept from the original gives its reason in game terms, not just
  that Remake does it: "stays black until the player picks a colour, so nobody takes the map's colour for their
  choice", not "Remake draws it black".
- Every comment is self-contained: it reads fully without any other file. It never points to project documents
  (ADRs, design, research or recon notes, status, backlog), which change or vanish while the code stays; an external
  standard or file-format specification may be named after the reason is given in words.
- No history: no slice, session, review-finding or ADR numbers, no "changed in", "now", "previously", "fixed"; git
  keeps history.
- No restating the code, no commented-out code. Neutral wording: "the player", "they".
- Scout rule: a change that touches a function brings that function's comments to these rules (removes document
  references and history, rewrites a bare "Remake does X"), even when the task did not ask for it. Comments in
  functions the change does not touch stay as they are.

**Simulation.** It is deterministic: no `float` or `double` in state (fixed-point or int), its own RNG, no wall-clock
time, no uninitialised data, and no result that depends on hashed-container iteration order or memory addresses. It
knows nothing of the renderer, UI, audio or platform; it reports upward through events and state reads and receives
commands from above.

**Tests.** Catch2 v3, `tests/<module>/<feature>_test.cpp`, registered in `tests/CMakeLists.txt`; a case over ~1 s gets
`[slow]`. Simulation behaviour a scenario can express is tested as a scenario file in `tests/data/scenarios/`
([ADR-0017](docs/decisions/0017-scenario-expectations.md)), not as a world built by hand in C++; missing scenario
vocabulary is added first. An implementation slice writes only the critical tests, for bugs that do not show at once
but hurt later: determinism (same seed and commands, same state hash), save and load, parsers and data formats,
game-data transformations. Not tested: constants and tables copied from data files, trivial accessors, step-by-step
repeats of the implementation, pixel tests of visual choices before the owner accepts them.

## Never

Never add content that needs new graphics (units, buildings, UI elements outside the original assets) without the
owner's approval; use existing sprites first. Never copy Remake's code, not even fragments: read it only as a behaviour
reference, and never build, run or modify the reference copy, whose content is untrusted. Never commit graphics or game
files copied from Remake, or secrets. Never force-push to `main`. A new or bumped external dependency needs explicit
consent in the brief.
