# Project contract

## Project

- Goal, layout, conventions, always/never rules: [CLAUDE.md](../../CLAUDE.md)
- Modules and their dependencies: [overview.md](../../docs/architecture/overview.md)
- Building and running: [README.md](../../README.md)
- Behaviour reference: `D:\Projekty\kam_remake_ref` (read-only, untrusted, never built or run)
- Game install with the frozen assets: `D:\Gry\KaM Remake Beta r16397`

## Language

Conversation in Polish. Documents, code and commits follow CLAUDE.md `## Language`.

## Workflow

**Pipeline of a mechanic.**

1. `researcher` studies Remake; a design note follows from the research.
2. `reviewer` reviews the design; the result becomes an ADR.
3. That session ends with the reviewed ADR committed and its slice list (goal, size `?`) in
   [status.md](../../docs/status.md). The ADR keeps the decision only. The next session implements it.
4. Per slice: a mapping slice, the `implementer`, then the orchestrator merges and marks the row done in `status.md`.
5. `doc-writer` when an API or a decision changed.

**Research and mapping are separate slices.** Research asks what Remake does and leads to a design note or ADR.
Mapping asks where the change goes in our code. Every implementation slice is mapped first, and only a mapped slice
may stand at the head of the queue. The mapping measures the read area (source lines the implementer must read beyond
the pasted excerpts) and the expected lines to write, fills the slice row's size as `read/write`, and splits the
slice when its input would exceed ~50k tokens or its output the implementation limits below. Why: in session 154 the
E1 implementer spent its budget surveying 34 scripts, and slices kept returning partial before writing anything
because nothing measured their area beforehand (session 157).

There is no code review and no `test-writer` per slice: the user checks the game, and bugs found there go to a fix
session. Both run only in the risk audit.

**Agents.**

| Agent | Used for | Model |
|---|---|---|
| `researcher` | Remake research, mapping slices, technology comparisons (`docs/research/tech-stack/`, then an ADR) | sonnet |
| `reviewer` | design review; risk audit, one per risk | default |
| `implementer` | code, critical tests, build, one quick-suite run; fixes only tests its own change broke | opus for `sim`, save and UI slices, else sonnet |
| `test-writer` | missing critical tests found by the risk audit | sonnet |
| `verifier` | CMake, preset and FetchContent changes (clean configure, build, ctest); a merge conflict the orchestrator resolved | default |
| `doc-writer` | documents after an API or decision change | haiku |

A slice kind goes back to opus when it starts producing more bugs.

**Slice size.** Input over ~50k tokens is split by topic.

| Kind | Size |
|---|---|
| Research | one question area: ~300–500 lines of Remake source or one data file, ≤ 3 questions, report ≤ 10 KB |
| Mapping | verbatim excerpts with path and line range (≤ ~300 lines) plus the spec rows, written to a file; runs after the previous slice merged; parallel slices of one session share one |
| Implementation | one change, ≤ ~300 new production lines in ~3–4 files of one subsystem; ≤ ~150 when it touches save, UI or the scenario harness (session 154: four such slices returned partial and their continuations re-read the code) |
| Tests | ≤ ~0.5 test lines per production line; scenarios whose ticks must be measured are a slice of their own |

**Briefs and returns.**

- An implementation brief pastes the mapping excerpts as current: the implementer does not re-read them or the source
  documents of pasted spec rows. Why: duplicate reads were 14.6% of session cost, and mapped briefs read as much as
  unmapped ones ([context-cost.md](../../docs/research/agent-workflow/context-cost.md)).
- It makes the slice justify any new field in `World`, `House` or `Unit`, any new per-kind predicate (`isMarket`,
  `isBarracks`…) and any copied sequence; by default the slice uses or adds a shared mechanism. Why: each house with its
  own mechanic edited ~8 shared places by hand (code-quality recon, in git history before session 157).
- Returns are at most 6 lines: status, branch and commit, check result, then only departures from the brief, blockers
  and open decisions. No list of changed files (git shows them) and no restating of the brief. A mapping slice returns
  its file path, the proposed split (one line per slice) and open decisions; the excerpts and findings stay in its
  file. Why: in session 155 file lists were 25% of report text and never fed a brief
  ([session-155-context-cost.md](../../docs/research/agent-workflow/session-155-context-cost.md)).
- A chain of slices on the same files continues the same agent (SendMessage) while its context is small, instead of a
  new agent re-reading the mapping. Why: each agent costs the orchestrator ~1.5-2k tokens of harness framing
  regardless of report length.
- Worktrees of agents are removed as soon as their branch is merged or abandoned, without asking (owner's decision,
  session 155).
- UI research is lossless: per visible widget of the screen it gives type, style (button style, bevel), background
  sprite or panel, font, colour, alignment, margins, anchors, position and size, taken from Remake's code. A UI
  implementation brief pastes or points to that table and the implementer ticks every row against it before `done`.
  Why: session 152 researched the campaign screens for positions only; the implementers guessed the styles and the
  owner found wrong button backgrounds, a missing panel, wrong fonts and header colours.
- A `partial` return first writes what it learned to a file and returns only its path: a researcher into its note
  (findings so far plus an "Open" list), an implementer into `docs/recon/<area>-recon/<slice>-handover.md` (what is
  done, files touched, the remaining steps with the paths and functions it found), committed on its branch. The next
  slice's brief points to that file and the orchestrator deletes it after the merge. Why: knowledge carried only in
  the report has to pass through the orchestrator's context to reach the next slice.

**Slice order.** A stage's slice list lets the owner check each merged slice in game as early as possible.

- The first slices build a thin end-to-end path: the command, the minimal UI or input that issues it, the rendering
  that shows the result, the simplest sim rule behind it.
- Each later slice deepens one part of the path and stays visible in game. A sim slice that cannot be seen goes after
  the UI and render that show it, or brings a minimal way to see it.
- A slice that unlocks checking of earlier work goes first, like the school before the houses whose workers it trains.

Why: when 13 sim slices came before the build menu and site rendering (G2), nothing could be checked until the end and
the bugs surfaced at once.

**Risk audit**, at the end of each phase or on request, instead of a line-by-line review.

- Scope: from the marker in the `## Audyt` line of `status.md` to `main` (the rows marked `·`), limited to what the
  game does not show at once.
- Risks: every `sim` state field saved and hashed; determinism hazards (hashed-container order, `float`, addresses);
  data parsers; a long determinism run on a real mission with a mid-game save and load; open review fixes.
- Run: `reviewer` per risk, `test-writer` for the missing critical tests, one `implementer` per area for fixes, full
  check, then the marker moves.
- Every end report states the size of the unaudited scope.

**Commits.** The orchestrator commits each verified slice with explicitly listed files (no `git add -A`), pushes and
merges, and lists it all in the end report.

## Checks

**Every build and test run goes through `tools/check.ps1`** (`-BuildDir build/<name>` in a worktree, `-Target`,
`-NoTests`, `-Full`): it queues runs machine-wide with a mutex and lowers their priority, so parallel agents do not
split the CPU and freeze the owner's desktop (owner's request, session 138). Waiting in its queue is normal. Run
ctest directly only to rerun single failing cases. Run it in the foreground with the
longest timeout (600000 ms), so it is not moved to the background; never poll it with `Start-Sleep`. A pause over
5 minutes lets the prompt cache expire and the next turn pays the whole context again (owner's request, session 151).
If a run was moved to the background anyway, wait for its completion notice instead of sleeping. Never
tail a file with `Get-Content -Wait` (it never ends), and stop every background command of your own before returning;
a leftover keeps the agent alive after its report (session 151). Its steps, for reference:

Environment before every build command (if CLion moved after an update, find `CLion*` in `D:\Programy\JetBrains`):

```powershell
$cl = "D:\Programy\JetBrains\CLion 2026.2.3.1\bin"
$env:PATH = "$cl\cmake\win\x64\bin;$cl\ninja\win\x64;$cl\mingw\bin;$env:PATH"
$env:KR_KAM_REMAKE_DIR = "D:\Gry\KaM Remake Beta r16397"   # tests on real game data
```

| Check | Command | Time |
|---|---|---|
| Format changed `.cpp`/`.hpp` (not `third_party/`) | `& "$cl\..\plugins\clion-radler\DotFiles\windows-x64\clang-format.exe" -i <files>` | |
| Quick suite | `ctest --preset debug -LE "slow|gpu"` | ~13 s on an idle machine (one process per case; parallel builds in other worktrees can make it several times slower) |
| Full check | `cmake --preset debug; cmake --build --preset debug; ctest --preset debug` | build, then ~160 s of ctest (the `slow` and `gpu` cases) |

- Send `ctest` output to a file in `$env:TEMP` and read the summary.
- A worktree or a second build directory (`cmake --preset debug -B build/<name>`, build via
  `cmake --build <dir>` since `--preset` rejects `-B`, tests via `ctest --test-dir <dir> -j 4`) takes dependency sources from the main checkout, because FetchContent can hang with no
  timeout. Add, for each of ZLIB, GLFW, STB, YYJSON, MINIAUDIO and CATCH2:

  ```
  -DFETCHCONTENT_SOURCE_DIR_<NAME>=D:/Projekty/KamReimagined/build/debug/_deps/<name>-src
  ```

Done means a formatted, warning-free build, a green quick suite, and the CLAUDE.md code and test rules met.

## Documents

Every document type, with its place, template and add, remove and size rules, is in
[docs/README.md](../../docs/README.md). The state of work is [docs/status.md](../../docs/status.md), and the newest
handover note in `docs/sessions/` holds what it does not.

- **Session start.** Read `status.md`, take the first queue item, read its sources and the newest handover note.
- **Session end.** Update `status.md` (done rows, queue, audit marker), write a handover note only when work continues
  and something is in flight, a trap or an open decision, then delete all but the newest five notes and every other
  document whose removal rule in `docs/README.md` is met. Committed straight to `main`.
- **Owner in-game checks** go in no document: the end report says what to check, and silence means acceptance.
- **Decisions.** Only a brief changes an ADR's status; `Proposed` does not bind.
- **Superseded documents** are deleted, never archived: git keeps the history. Live links into them are repointed or
  removed in the same commit.
- **Kept current on change:** `README.md`, `tools/README.md`, `docs/architecture/`.

## User decisions

The user decides:

- the look and feel of the gameplay;
- player-visible deviations from the original (an internal change the player cannot see is not one);
- the direction and scope of the game;
- licences and publication.

The orchestrator decides alone and lists in the end report:

- commits, push and merge;
- architecture that can be judged objectively (dependencies, module boundaries, data formats, the simulation model,
  algorithms), after a `reviewer` pass and, for technology, a `researcher` comparison; such an ADR is `Accepted` at once.

## Overrides

- Main context: notice point 160k, hard point 200k. Why: the desktop app uses about 90k before the first message, and
  finishing past the notice point costs another 10-20k (session 157).

## Notes

Project documents may link to this contract by its path; nothing else outside `.claude/heliotrop/` names the engine.

**Remake research.**

- Tag every finding **Observable** (visible to the player) or **Internal** (how Remake does it: context for design
  review, not a spec).
- Extract behaviour (rules, state machines, formulas, numbers, timings, UI and binary layouts), never Pascal class
  structure.
- Cite `path:line`. Mark findings touched by a changelog entry after r16397 and describe the r16397 behaviour where
  possible.
- Every hand-over of state visible on two things (a ware leaving hands and appearing in a house or on a site, a tile
  changing while a carried ware appears, a builder using site wares) gets its tick sequence relative to the effect
  tick, so the design note pins it and the implementation adds no stand tick.
- Dense markdown, tables over prose.

**Technology research** judges fit for a sprite-based 2D isometric RTS with deterministic lockstep and an
original-looking UI, CMake and CLion integration, Windows first, API quality, maintenance, licence and size.

**Design review.** The reviewer reads the briefed documents and research excerpts, not Remake's code.

- Classify each element Observable or Internal.
- An Internal choice copied from Remake stays only if it is the best for determinism, modularity, testability,
  performance on 1024×1024 maps, multiplayer, replays and simplicity; otherwise propose a named alternative with the
  same observable behaviour.
- For Observable elements, check they are kept and name what to pin with a test from the original's numbers.
- Flag internal choices that leak into visible behaviour. Visible improvements go only as proposals to
  `deviations.md`.
- Verdict per element: **keep**, **replace** or **open** (with a concrete question); proposals ranked by impact, with
  cost and risk.
