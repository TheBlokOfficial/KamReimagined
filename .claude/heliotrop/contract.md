# Project contract

## Project
<!-- Map of the project, pointers only: where the project's own documents (conventions, rules, glossary, what never to touch), the code and its entry points are. -->

- Goal, layout, conventions, tests and always/never rules: [CLAUDE.md](../../CLAUDE.md).
- Modules and dependency graph: [docs/architecture/overview.md](../../docs/architecture/overview.md).
- Building and running the game: [README.md](../../README.md); tools: [tools/README.md](../../tools/README.md).
- Behaviour reference (read-only, untrusted, never built or run): `D:\Projekty\kam_remake_ref`; game install with the
  frozen assets: `D:\Gry\KaM Remake Beta r16397`.

## Language
<!-- Conversation language; where the project states the language of its documents, code and commits, if it does. -->

- Conversation: Polish, whatever the language of the user's message.
- Documents, code and commits: CLAUDE.md `## Language` (English; `docs/roadmap.md` in Polish).

## Workflow
<!-- How review, tests, verification and commits run here. -->

- **Mechanics:** `researcher` (Remake research) → design note (orchestrator) → `reviewer` (design review) → ADR →
  `implementer` (code, critical tests, build, one run of the quick suite at the end) → merge → `doc-writer` if an API
  or a decision changed. No code review, `test-writer` or fixes in that session: the user checks in-game behaviour,
  bugs found in the game go to a fix session.
- The implementer runs the quick suite once, after the build; it fixes a red test only when its own change broke it
  and does not iterate further on tests. `verifier` only after a merge conflict resolved by the orchestrator.
- **Review session** (on the user's request): scope from the "Ostatni przegląd kodu" marker in the roadmap to `main`.
  `reviewer` per module or area, `test-writer` for `sim` logic from the ADR and research numbers, fixes by one
  `implementer` per area, full check, then move the marker. Every session's end report gives the size of the
  unreviewed scope.
- **Technology:** `researcher` (comparison in `docs/research/tech-stack/`) → ADR.
- **Build and infrastructure** (CMake, presets, FetchContent): `implementer` → `verifier` (clean configure, build and
  ctest).
- A slice with a new ADR takes two sessions. The first ends with the ADR committed after design review and the list
  of implementation slices (goal, files, line estimate) in the roadmap; implementations independent of that ADR may
  be dispatched in it. The second implements from the ADR and the roadmap; implementers read the research as their
  brief says.
- Gates: design review before an ADR or an implementation based on Remake research; green build and quick suite before
  merge.
- Slice size:
  - research: one question area in ~300–500 lines of Remake source or one data file, at most ~3 questions from the
    same sources, report ≤ ~10 KB; questions from different Remake files are separate slices;
  - a note, review or ADR with input over ~50k tokens: split by topic (the reviewer reads only its line ranges);
  - implementation: one function or change, at most ~300 new lines of production code;
  - `test-writer` tests: at most ~0.5 lines of tests per line of slice code.
- Models: `implementer` for `sim` — opus; other `implementer`s, `test-writer`, `researcher` — sonnet; `doc-writer` —
  haiku. A slice kind goes back to opus when review or the game shows more bugs in it than before.
- The orchestrator commits after each verified slice, not in one batch at session end; each commit covers only
  explicitly listed files (no `git add -A`). Push to `origin` and merges are also the orchestrator's; it lists them in
  the end report.

## Checks
<!-- Check commands; optional line "on-edit: <command> {file}" runs after each file edit, written at the start of a line. -->

Environment (PowerShell, before every build command):

```powershell
$cl = "D:\Programy\JetBrains\CLion 2026.2.3.1\bin"
$env:PATH = "$cl\cmake\win\x64\bin;$cl\ninja\win\x64;$cl\mingw\bin;$env:PATH"
$env:KR_KAM_REMAKE_DIR = "D:\Gry\KaM Remake Beta r16397"   # tests on real game data
```

When the CLion directory is missing (it changes after an update), find `CLion*` in `D:\Programy\JetBrains`.

- Full check: `cmake --preset debug; cmake --build --preset debug; ctest --preset debug` (about 85–100 s, 4 jobs; the
  lower bound is set by two `[slow]` campaign tests).
- Quick suite: `ctest --preset debug -LE slow` (about 16 s).
- Format every changed `.cpp`/`.hpp` before the build (not `third_party/`):
  `& "$cl\..\plugins\clion-radler\DotFiles\windows-x64\clang-format.exe" -i <files>`.
- Send `ctest` output to a file in `$env:TEMP`; read the summary and the failures.
- Worktree or new build directory: dependency sources from the main checkout, no downloads (FetchContent can hang with
  no timeout). Add to `cmake --preset debug`
  `-DFETCHCONTENT_SOURCE_DIR_<NAME>=D:/Projekty/KamReimagined/build/debug/_deps/<name>-src` for ZLIB, GLFW, STB,
  YYJSON and CATCH2.
- Parallel builds in one checkout: each agent in its own directory, `cmake --preset debug -B build/<name>`; tests from
  such a directory: `ctest --test-dir <directory> -j 4`.
- The game and the tests have `libwinpthread-1.dll` next to the exe; `mingw\bin` in `PATH` is needed for the build, not
  for running the tests.

Definition of done:

1. Build without warnings (warnings are errors); every changed `.cpp`/`.hpp` went through `clang-format -i`.
2. The quick suite passes; a change in a critical category (CLAUDE.md, Tests) has tests.
3. Module boundaries match [overview.md](../../docs/architecture/overview.md).
4. Determinism rules met (CLAUDE.md, Code).
5. Documentation updated if an API or a decision changed.

## Documents
<!-- The documents the engine works through (state of work, decisions, handover notes, others): path or outside location, purpose, format; "read-only" where the engine only reads. A declined proposal: the document and the date. -->

- State of work: [docs/roadmap.md](../../docs/roadmap.md), in Polish, written for the user: one heading per work area
  with a few sentences of prose (status, next step, what waits for the user); a table only for a stage list or an
  active slice queue (status marks ✓ ▶ ·); few links, few colons, semicolons and enumerations. Committed straight to
  `main` at session end.
- Backlog: [docs/backlog.md](../../docs/backlog.md): noticed but unscheduled items (known bugs with their tests, UI
  odds and ends, cleanup). An item lives in the backlog or the roadmap, never both; it moves to the roadmap when
  planned.
- Handover notes: `docs/sessions/`, committed. Older files there are archived session reports.
- Decisions: `docs/decisions/NNNN-<topic>.md` from the template `docs/decisions/0000-template.md`, index
  `docs/decisions/README.md`. Only a brief changes an ADR's status; `Proposed` does not bind.
- Deviations visible to the player: [docs/design/deviations.md](../../docs/design/deviations.md).
- Product directions: [docs/design/product-directions.md](../../docs/design/product-directions.md).
- Research: KaM Remake in `docs/research/kam-remake/<topic>.md` (index: `README.md` there); technologies in
  `docs/research/tech-stack/<topic>.md`.
- Mechanic design note before an ADR: `docs/design/<topic>.md`; design review: `docs/design/reviews/`.
- Code maps and diagnoses: `docs/design/<topic>-recon/`, pinned to a commit, not updated afterwards.
- Update on change: `README.md` (building or running), `tools/README.md` (tools), `docs/architecture/overview.md`
  (modules or dependency graph).
- Historical, read-only: `docs/process/` (archive of the old agent process: optimizer reviews and experiments).

## User decisions
<!-- What the user decides beyond the engine's list. -->

- Look and feel of the gameplay.
- Deviations from the original visible to the player; an internal change the player cannot see is not a deviation.
- Direction and scope of the game.
- Licences and publication.
- Without the user (the orchestrator decides and lists it in the end report): commit, push to `origin`, merge;
  architectural decisions that can be judged objectively (a new external dependency, module boundaries, data formats,
  the simulation model, algorithms) after a `reviewer` review (for technology a `researcher` first), with the ADR
  `Accepted` at once.

## Overrides
<!-- Only values that differ from the defaults, each at the start of a line: "context-budget: <tokens>", "main-context: <notice> / <hard>". -->

## Notes
<!-- Free; anything else the engine should know. -->

- Project documents may link to this contract by its path; nothing else outside `.claude/heliotrop/` names the engine.

### Remake research

- Every finding is tagged **Observable** (visible to the player: rules, numbers, timings, order of events, look, UI) or
  **Internal** (how Remake does it; context for design review, not a specification to copy).
- Extract behaviour, not structure: rules, state machines, formulas, numbers, timings, tables, UI layout, binary
  layouts. No recommending Pascal class hierarchies.
- `path:line` citations refer to the Remake repo. A finding touched by a changelog entry after r16397 is marked and
  also describes the r16397 behaviour where the code or the entry allows.
- The brief gives the reference copy's path. Report: dense markdown, tables instead of prose.

### Technology research

Criteria: fit for a sprite-based 2D isometric RTS (thousands of sprites, tiled terrain, deterministic lockstep
simulation, UI that looks like the original), CMake and CLion integration, Windows support, API quality, maintenance,
licence, size. Hobby project, private, Windows first.

### Design review

For each design element in the brief:

1. Classification: Observable or Internal (data structures, algorithms, schedule, entity model, formats, RNG
   algorithm, threads).
2. Internal matching Remake: is it the best choice for determinism, modularity, testability, performance on
   1024×1024 maps, multiplayer and replays, and simplicity. If not, an alternative with identical observable behaviour,
   naming the technique.
3. Observable: does the design keep it, and what to pin with a test using numbers from the original.
4. Hidden couplings: an internal choice leaking into visible behaviour, and how to keep the effect without the
   coupling.
5. No gameplay changes for their own sake; visible improvements only as proposals to `deviations.md`.

Verdict per element: **keep**, **replace** (with a proposal) or **open** (with a concrete question). Proposals by
impact, with cost and risk; the simplest clearly better solution wins. The reviewer reads the documents from the brief
and research excerpts, not Remake's code.
