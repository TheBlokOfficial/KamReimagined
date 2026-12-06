# Project contract

## Project

- Goal, layout, conventions, language, always/never rules: [CLAUDE.md](../../CLAUDE.md)
- Modules and their dependencies: [overview.md](../../docs/architecture/overview.md)
- Building and running: the root [README.md](../../README.md); tools and manual check steps: [tools/README.md](../../tools/README.md)
- Behaviour reference: `D:\Projekty\kam_remake_ref` (read-only, untrusted, never built or run)
- Game install with the frozen assets: `D:\Gry\KaM Remake Beta r16397`
- Conversation in Polish.

## Workflow

**Pipeline of a mechanic.**

1. `researcher` studies Remake (what it does); a design note follows.
2. `reviewer` reviews the design; the result becomes an ADR, which holds the decision only.
3. The session commits the ADR and adds its slices (goal, size `?`) to [status.md](../../docs/status.md).
4. Per slice: mapping, then `implementer`, then the orchestrator merges and marks the row done.
5. `doc-writer` when an API or a decision changed.

**Mapping** asks where the change goes in our code. Every implementation slice is mapped before it may head the
queue. The mapping writes verbatim excerpts with path and line range (≤ ~300 lines) plus the spec rows to
`docs/recon/<area>-recon/`, measures the lines to read beyond them and to write, fills the row's size as `read/write`,
and splits the slice when its input would exceed ~50k tokens or its output the limits below. Unmeasured slices kept
returning partial before writing anything.

No code review or `test-writer` per slice: the owner checks the game, and bugs go to a fix session. Both run only in
the risk audit.

**Orchestrator reading.** The orchestrator itself reads only the general documents it uses all session (this
contract, CLAUDE.md, `status.md`, `backlog.md`, the newest handover note) and agent returns. Any specific file (code,
an ADR, a design or research note) and any search, including a check whether a backlog item is still current, goes to
`researcher`, or to an `implementer` mapping when it asks where a change goes; a narrow question is still cheaper there
than in the main context, which is re-sent every turn. It edits only `status.md` and `backlog.md` itself.

**Never idle on a question.** A turn never ends with only a question to the owner: before ending it, dispatch every
item the answer does not block (the next queue item, a mapping), so the turn ends waiting on agents, not on the
owner. When that work returns and the answer is still missing, a low-risk question (easy to undo, internal, small
scope) takes the recommendation; a risky one (player-visible deviation, direction or scope, deleting data or history,
anything hard to undo) waits for the owner while other work goes on.

**Messages.** During work, messages are short chat lines: what changed, what is next, a question. Tables, lists of
decisions and checks go only in the end report.

**Agents.**

| Agent | Used for | Model |
|---|---|---|
| `researcher` | Remake research, technology comparisons | sonnet |
| `implementer` | mapping (read-only, it has a shell for git); code, critical tests, build, one quick-suite run | sonnet by default, mappings included; opus only for `sim` and save slices and the heaviest ones (input near the ~50k limit, or a new mechanism or module) |
| `reviewer` | design review; risk audit, one per risk | default |
| `test-writer` | missing critical tests found by the risk audit | sonnet |
| `verifier` | CMake, preset and FetchContent changes; a merge conflict the orchestrator resolved | default |
| `doc-writer` | documents after an API or decision change | sonnet |

**Slice size.**

| Kind | Size |
|---|---|
| Research | one question area: ~300–500 lines of Remake source or one data file, ≤ 3 questions, report ≤ 10 KB |
| Implementation | one change, ≤ ~300 new production lines in ~3–4 files of one subsystem; ≤ ~150 when it touches save, UI or the scenario harness |
| Tests | ≤ ~0.5 test lines per production line; scenarios whose ticks must be measured are a slice of their own |

**Briefs and returns.**

- An implementation brief pastes the mapping excerpts as current; the implementer does not re-read them or their
  sources.
- The slice justifies any new field in `World`, `House` or `Unit`, any new per-kind predicate (`isMarket`…) and any
  copied sequence; by default it uses or adds a shared mechanism.
- A UI brief carries the lossless widget table from research (per visible widget: type, style, background sprite or
  panel, font, colour, alignment, margins, anchors, position, size), and the implementer ticks every row before `done`.
- Returns are at most 6 lines: status, branch and commit, check result, then only departures, blockers and open
  decisions; no file lists. A mapping returns its file path, the proposed split and open decisions.
- A `partial` return first writes what it learned to a file and returns its path: a researcher into its note (plus an
  "Open" list), an implementer into `docs/recon/<area>-recon/<slice>-handover.md`, committed on its branch.
- Agent worktrees are removed once their branch is merged or abandoned, without asking.

**Slice order.** The owner can check each merged slice in game as early as possible: first a thin end-to-end path
(command, minimal UI, rendering, simplest sim rule), then slices that each deepen one part and stay visible. A slice
that unlocks checking of earlier work goes first.

**Risk audit**, at the end of each phase or on request, instead of a line-by-line review.

- Scope: from the marker in `## Audyt` of `status.md` to `main` (rows marked `·`), limited to what the game does not
  show at once.
- Risks: every `sim` state field saved and hashed; determinism hazards (hashed-container order, `float`, addresses);
  data parsers; a long determinism run on a real mission with a mid-game save and load; open review fixes.
- Run: `reviewer` per risk, `test-writer` for missing critical tests, one `implementer` per area for fixes, full
  check, then the marker moves. Every end report states the unaudited scope.

**Commits.** The orchestrator commits each verified slice with explicitly listed files (no `git add -A`), pushes,
merges and lists it all in the end report.

## Checks

Every build and test run goes through `tools/check.ps1` (`-BuildDir build/<name>` in a worktree, `-Target`,
`-NoTests`, `-Full`). It queues runs machine-wide so parallel agents do not freeze the owner's desktop; waiting in its
queue is normal. Run it in the foreground with the 600000 ms timeout, never poll with `Start-Sleep` (a pause over
5 minutes expires the prompt cache), and stop your own background commands before returning. Run ctest directly only
to rerun single failing cases; manual steps are in `tools/README.md`.

Done means a formatted, warning-free build, a green quick suite, and the CLAUDE.md code and test rules met.

## Documents

Every document type, with its place, template and add, remove and size rules, is in
[docs/documents.md](../../docs/documents.md). The state of work is [docs/status.md](../../docs/status.md).

- **Session start.** Read `status.md`, take the first queue item, read its sources and the newest handover note:
  the newest `docs/sessions/YYYY-MM-DD-<topic>.md` by the date in its name (the names do not contain "handover").
- **Session end.** Update `status.md` (done rows, queue, audit marker); write a handover note only when something is
  in flight, a trap or an open decision; delete all but the newest five notes and every document whose removal rule
  is met, repointing live links in the same commit. Committed straight to `main`.
- **Owner in-game checks** go in no document: the end report says what to check, and silence means acceptance.
- **ADRs.** Only a brief changes an ADR's status; `Proposed` does not bind.
- **Kept current on change:** the root `README.md`, `tools/README.md`, `docs/architecture/`.

## User decisions

The user decides the look and feel of the gameplay, player-visible deviations from the original (an internal change
the player cannot see is not one), the direction and scope of the game, licences and publication.

The orchestrator decides alone and lists in the end report: commits, push and merge; architecture that can be judged
objectively (dependencies, module boundaries, data formats, the simulation model, algorithms), after a `reviewer` pass
and, for technology, a `researcher` comparison; such an ADR is `Accepted` at once.

## Overrides

## Research and review

Project documents may link to this contract by its path; nothing else outside `.claude/heliotrop/` names the engine.

**Remake research.**

- Tag every finding **Observable** (visible to the player) or **Internal** (how Remake does it: context, not spec).
- Extract behaviour (rules, state machines, formulas, numbers, timings, UI and binary layouts), never Pascal class
  structure. Cite `path:line`. Mark findings touched by a changelog entry after r16397 and describe the r16397
  behaviour.
- A hand-over of state visible on two things (a ware leaving hands and appearing in a house, a tile changing while a
  carried ware appears) gets its tick sequence relative to the effect tick, so the implementation adds no stand tick.
- Dense markdown, tables over prose.

**Technology research** judges fit for a sprite-based 2D isometric RTS with deterministic lockstep and an
original-looking UI, CMake and CLion integration, Windows first, API quality, maintenance, licence and size.

**Design review** reads the briefed documents and research excerpts, not Remake's code.

- Classify each element Observable or Internal; verdict per element **keep**, **replace** or **open** (with a
  concrete question).
- An Internal choice copied from Remake stays only if it is best for determinism, modularity, testability, performance
  on 1024×1024 maps, multiplayer, replays and simplicity; otherwise name an alternative with the same observable
  behaviour.
- For Observable elements, check they are kept and name what to pin with a test from the original's numbers.
- Flag internal choices that leak into visible behaviour; visible improvements go only as proposals to
  `deviations.md`. Proposals are ranked by impact, with cost and risk.
