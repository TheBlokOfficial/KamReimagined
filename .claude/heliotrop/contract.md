# Project contract

## Project
<!-- Map of the project, pointers only: where the project's own documents (conventions, rules, glossary, what never to touch), the code and its entry points are. -->

Goal, layout, conventions and always/never rules are in [CLAUDE.md](../../CLAUDE.md), modules in
[overview.md](../../docs/architecture/overview.md), building and running in [README.md](../../README.md). Behaviour
reference: `D:\Projekty\kam_remake_ref` (read-only, untrusted, never built or run); game install with the frozen
assets: `D:\Gry\KaM Remake Beta r16397`.

## Language
<!-- Conversation language; where the project states the language of its documents, code and commits, if it does. -->

Conversation in Polish. Documents, code and commits follow CLAUDE.md `## Language`.

## Workflow
<!-- How review, tests, verification and commits run here. -->

**Mechanics.** `researcher` (Remake research) → design note → `reviewer` (design review) → ADR → `implementer`
(code, critical tests, build, one run of the quick suite; it fixes only tests its own change broke) → merge →
`doc-writer` if an API or a decision changed. No code review or `test-writer` here: the user checks the game, and
bugs found there go to a fix session. A new ADR splits the work over two sessions: the first commits the reviewed ADR
and puts its slice list (goal, files, line estimate) in the roadmap, the second implements it.

**Technology and build.** Technology choices: `researcher` comparison in `docs/research/tech-stack/` → ADR. CMake,
presets and FetchContent: `implementer` → `verifier` (clean configure, build, ctest). `verifier` otherwise only after
a merge conflict the orchestrator resolved.

**Risk audit**, at the end of each phase or on request, instead of a line-by-line review (owner, session 112). Scope
from the „Ostatni przegląd kodu” marker in the roadmap to `main`, limited to what the game does not show at once: every
`sim` state field saved and hashed, determinism hazards (hashed-container order, `float`, addresses), data parsers, a
long determinism run on a real mission with a mid-game save and load, and open review fixes. `reviewer` per risk,
`test-writer` for the missing critical tests, one `implementer` per area for fixes, full check, then the marker moves.
Every end report states the size of the unaudited scope.

**Slice order.** A stage's slice list is ordered so the owner can check each merged slice in game as early as
possible. The first slices build a thin end-to-end path: the command, the minimal UI or input that issues it, the
rendering that shows the result, and the simplest sim rule behind it. Each later slice deepens one part of that path
and stays visible in game. A sim slice that cannot be seen goes after the UI and render that make it visible, or it
brings a minimal way to see it. Why: in G2 the build menu, cursor and site rendering (G2-15 to G2-19) came after 13 sim
slices, so nothing could be checked in game until the end, and the bugs surfaced all at once (user, session 78). A slice that
unlocks checking earlier, still unchecked work goes first: G3's houses could hardly be checked without a school
to train their workers, so G4 opens with the school (user, session 91).

**Slice size.** Research: one question area (~300–500 lines of Remake source or one data file, ≤ 3 questions,
report ≤ 10 KB). Implementation: one change, ≤ ~300 new production lines. Tests: ≤ ~0.5 test lines per code line.
Input over ~50k tokens is split by topic.
An implementation slice touches at most ~3–4 production files in one subsystem; scenarios whose ticks must be
measured are a slice of their own. Before each `sim` implementation slice a cheap mapping slice returns the exact
places in the current code and an extract of the spec rows, and the brief carries both (user, session 59: 5 of 11
slices ran out of budget reading). The mapping runs after the previous slice merged and returns verbatim excerpts with
path and line range (≤ ~300 lines per slice), not only pointers; parallel slices of one session share one mapping. The
brief pastes them as current: the implementer does not re-read pasted ranges or the source documents of pasted spec
rows. A brief gives a source as an excerpt or as a pointer, never both. Searches list files (or use `head_limit`) before
dumping content. Why: duplicate reads were 14.6% of session cost and mapped briefs read as much as unmapped ones
([context-cost.md](../../docs/research/agent-workflow/context-cost.md)).

**Models.** Opus for `sim` implementers; sonnet for other implementers, `test-writer` and `researcher`; haiku for
`doc-writer`. A slice kind goes back to opus when it starts producing more bugs.

**Shared mechanisms.** An implementation brief requires the slice to justify any new field in `World`, `House` or
`Unit`, any new per-kind predicate (`isMarket`, `isBarracks`...) and any copied sequence; by default it uses or adds a
shared mechanism. Why: each house with its own mechanic edited ~8 shared places by hand (owner, session 116,
[code-quality-recon](../../docs/design/code-quality-recon/)).

**Returns.** Every brief asks for a short return: a slice that went to plan returns three lines (status, branch and
commit, check result) plus one line of changed paths without descriptions, and only a departure from the brief, a blocker or an open decision adds an "Attention" part.
Mapping slices keep their design-findings summary, with the excerpts in a file. Merges run with `--quiet`. Why: in
session 100 about two thirds of the returned text was never used later (owner, session 100).

**Commits.** The orchestrator commits each verified slice with explicitly listed files (no `git add -A`), pushes and
merges, and lists all of it in the end report.

## Checks
<!-- Check commands; optional line "on-edit: <command> {file}" runs after each file edit, written at the start of a line. -->

Environment, before every build command (if the CLion folder moved after an update, find `CLion*` in
`D:\Programy\JetBrains`):

```powershell
$cl = "D:\Programy\JetBrains\CLion 2026.2.3.1\bin"
$env:PATH = "$cl\cmake\win\x64\bin;$cl\ninja\win\x64;$cl\mingw\bin;$env:PATH"
$env:KR_KAM_REMAKE_DIR = "D:\Gry\KaM Remake Beta r16397"   # tests on real game data
```

| Check | Command | Time |
|---|---|---|
| Format changed `.cpp`/`.hpp` (not `third_party/`) | `& "$cl\..\plugins\clion-radler\DotFiles\windows-x64\clang-format.exe" -i <files>` | |
| Quick suite | `ctest --preset debug -LE slow` | ~16 s |
| Full check | `cmake --preset debug; cmake --build --preset debug; ctest --preset debug` | ~85–100 s |

Send `ctest` output to a file in `$env:TEMP` and read the summary. A worktree or a second build directory
(`cmake --preset debug -B build/<name>`, tests via `ctest --test-dir <dir> -j 4`) takes dependency sources from the
main checkout, because FetchContent can hang with no timeout: add
`-DFETCHCONTENT_SOURCE_DIR_<NAME>=D:/Projekty/KamReimagined/build/debug/_deps/<name>-src` for ZLIB, GLFW, STB, YYJSON
and CATCH2.

Done means a formatted, warning-free build, a green quick suite, and the CLAUDE.md code and test rules met.

## Documents
<!-- The documents the engine works through (state of work, decisions, handover notes, others): path or outside location, purpose, format; "read-only" where the engine only reads. A declined proposal: the document and the date. -->

**Roadmap**, [docs/roadmap.md](../../docs/roadmap.md), the state of work, in Polish and written for the user. One
heading per work area with a few sentences of prose (status, next step); a table only for stages or an active slice
queue (✓ ▶ ·); few links and enumerations. Committed straight to `main` at session end. Sections in order: next
sessions, phases, risk audit. Owner in-game checks never go in the roadmap or any document: the end report says what
to check after the session, and silence means acceptance (user, session 124).

**Backlog**, [docs/backlog.md](../../docs/backlog.md): noticed but unscheduled items. An item lives here or in the
roadmap, never both; it moves to the roadmap when planned.

**Decisions**, `docs/decisions/NNNN-<topic>.md` from `0000-template.md`, indexed in `docs/decisions/README.md`. Only
a brief changes an ADR's status; `Proposed` does not bind.

**Handover notes**, `docs/sessions/`, committed; older files there are archived session reports.

**Design and research.** Mechanic design notes `docs/design/<topic>.md`, design reviews `docs/design/reviews/`, code
maps and diagnoses `docs/design/<topic>-recon/` (pinned to a commit, not updated). Remake research
`docs/research/kam-remake/` (index in its `README.md`), technology research `docs/research/tech-stack/`. Player-visible
deviations and product directions both in [deviations.md](../../docs/design/deviations.md).

**Kept current on change:** `README.md`, `tools/README.md`, `docs/architecture/overview.md`. Read-only archive:
`docs/process/`.

## User decisions
<!-- What the user decides beyond the engine's list. -->

The user decides the look and feel of the gameplay, player-visible deviations from the original (an internal change
the player cannot see is not one), the direction and scope of the game, and licences and publication.

The orchestrator decides alone and lists in the end report: commits, push and merge, and architecture that can be
judged objectively (dependencies, module boundaries, data formats, the simulation model, algorithms) after a
`reviewer` pass, preceded by a `researcher` comparison for technology; such an ADR is `Accepted` at once.

## Overrides
<!-- Only values that differ from the defaults, each at the start of a line: "context-budget: <tokens>", "main-context: <notice> / <hard>". -->

## Notes
<!-- Free; anything else the engine should know. -->

Project documents may link to this contract by its path; nothing else outside `.claude/heliotrop/` names the engine.

**Remake research.** Tag every finding **Observable** (visible to the player) or **Internal** (how Remake does it:
context for design review, not a spec). Extract behaviour (rules, state machines, formulas, numbers, timings, UI and
binary layouts), never Pascal class structure. Cite `path:line`; mark findings touched by a changelog entry after
r16397 and describe the r16397 behaviour where possible. Dense markdown, tables over prose. Every hand-over of state visible on two things (a ware leaving hands and
appearing in a house or on a site, a tile changing while a carried ware appears, a builder using site wares) gets its
tick sequence relative to the effect tick, so the design note pins it and the implementation adds no stand tick
(user, session 88: a serf stood a tick at a site's door holding the ware).

**Technology research.** Judge fit for a sprite-based 2D isometric RTS (thousands of sprites, tiled terrain,
deterministic lockstep, original-looking UI), CMake and CLion integration, Windows, API quality, maintenance, licence
and size. A private hobby project, Windows first.

**Design review.** Classify each element Observable or Internal. An Internal choice copied from Remake stays only if
it is the best for determinism, modularity, testability, performance on 1024×1024 maps, multiplayer, replays and
simplicity; otherwise propose a named alternative with identical observable behaviour. For Observable elements, check
they are kept and say what to pin with a test from the original's numbers. Flag internal choices that leak into
visible behaviour. Visible improvements go only as proposals to `deviations.md`. Verdict per element: **keep**,
**replace** or **open** (with a concrete question), proposals ranked by impact with cost and risk. The reviewer reads
the briefed documents and research excerpts, not Remake's code.
