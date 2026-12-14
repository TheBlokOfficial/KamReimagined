# Project contract

## Project

- Goal, layout, conventions, language, prohibitions: [CLAUDE.md](../../CLAUDE.md)
- Modules and their dependencies: [overview.md](../../docs/architecture/overview.md)
- Building and running: [README.md](../../README.md); tools and manual check steps: [tools/README.md](../../tools/README.md)
- State of work: [status.md](../../docs/status.md); handover note: [docs/handoff.md](../../docs/handoff.md) (absent
  means nothing carries over)
- Behaviour reference: `D:\Projekty\kam_remake_ref`; game install with the frozen assets: `D:\Gry\KaM Remake Beta r16397`
- Conversation in Polish. The owner answers in text, so ask in the message, not with question widgets or answer buttons.

## Workflow

**Pipeline of a new mechanism** (gameplay, UI or infrastructure): research (`researcher`), design note comparing 2–3
variants with mature engines' practice, not only Remake, design review (`reviewer`), ADR, slices in
[status.md](../../docs/status.md), implementation (`implementer`), `doc-writer` when an API or a decision changed.

**Mapping.** Every implementation slice is mapped before it may head the queue, because unmeasured slices kept
returning `partial` before writing anything. The mapping writes verbatim excerpts with path and line range plus the
spec rows to `docs/recon/<area>-recon/`, measures the lines to read beyond them and to write, fills the row's size as
`read/write`, and splits the slice when it does not fit the agent's budget. The fit counts a fixed ~40k for building,
testing and fixing on top of the lines (trial, see `## Overrides`).

**Agents.** `sonnet` by default; `opus` for `sim` and save slices and the heaviest ones (a new mechanism or module).
A slice is small and stays in one subsystem.

**Briefs and returns.** A UI brief carries the lossless widget table from research (per visible widget: type, style,
background sprite or panel, font, colour, alignment, margins, anchors, position, size), and the implementer ticks every
row before `done`. A `partial` return's handover file is `docs/recon/<area>-recon/<slice>-handover.md`, committed on
the implementer's branch (a researcher writes into its note). Agent worktrees are removed once their branch is merged
or abandoned. A new agent worktree starts at an old commit, not at `main`'s tip, so every implementer brief says to
start with `git checkout -b <branch> main`.

**Bug fixes.** A fix return states, per bug, in a sentence or two of plain words, why the bug happened (the cause,
not the symptom) and why the fix removes that cause rather than covering it; the orchestrator passes it to the owner.

**Slice order.** First a thin end-to-end path visible in game, then slices that each deepen one part.

**Risk audit.** There is no code review or `test-writer` per slice: the owner checks the game, and bugs go to a fix
session. At the end of each phase or on request, a risk audit covers what the game does not show at once, from the
marker in `## Audyt` of `status.md` to `main`: every `sim` state field saved and hashed, determinism hazards
(hashed-container order, `float`, addresses), data parsers, a long determinism run on a real mission with a mid-game
save and load, open review fixes. One `reviewer` per risk, `test-writer` for missing critical tests, one `implementer`
per area for fixes, a full check, then the marker moves. Every end report states the unaudited scope.

## Overrides

context-budget: opus 150k, sonnet 150k

**Subagent budget (trial from 2026-12-07, needs Heliotrop ≥ 4.5.0).** Goal: as few `partial` returns as possible.
Review after a few sessions by how many slices still return `partial`; revert if it does not help. Sonnet raised to
150k on 2026-12-08 (owner: a precise brief does not degrade at this length; the fixed part alone is ~88k).

**Knowledge documents (trial from 2026-12-08).** Subsystem trees (D1–D9) are written only when work in the area
needs them, not ahead. Over the next code slices, note per slice whether the agent read a tree, its context use and
whether it returned `partial`; if the trees do not cut reading or `partial` returns, trim them to invariants,
deviations, gaps and tests. 2026-12-09, owner: no gain seen; the remaining trees (D3, D4, D7) left the queue
(backlog B-082) and no new tree is written ahead of a slice that needs it.

**Agent slots instead of fresh worktrees (trial from 2026-12-14, owner).** A fresh worktree builds from scratch
(~150 s cold plus queue waits), while a warm build dir rebuilds a one-file change in ~4 s. Implementers run either in
the main checkout (one at a time; the orchestrator commits nothing meanwhile) or in a persistent slot
(`D:\Projekty\KamReimagined-slotN`, prepared by the orchestrator with `tools/slot.ps1 -Slot N -Branch <branch>` before
the brief, which names the slot path as the agent's working directory), never with the Agent tool's worktree
isolation. `check.ps1` allows 3 concurrent builds, which replaces "at most two building agents" in `## Checks`. Review
after a few sessions by agent time per slice.

**Slice cuts.** Cut slices along topic seams that leave `main` green; size only decides whether a topic is cut further
along a seam. Small fixes in one module go to one agent together (owner, 2026-12-08: the fixed ~88k plus ~40k
build cost per agent outweighs the fix itself), within the budget.

## Checks

Every build and test run goes through `tools/check.ps1`, which queues runs machine-wide so parallel agents do not
freeze the owner's desktop; waiting in its queue is normal. The script blocks until its run ends: call it in the
foreground with the longest tool timeout (600000 ms); if the run may take longer, start it in the background and wait
for the completion notification. Never sleep, poll or tail its log while waiting.
While working, run only the area's tests (`-Filter`); run the full quick suite once, before `done`. At most two
building agents run at once, because a queue wait over 5 minutes expires a subagent's prompt cache; size slices as one
area per agent rather than many small ones. Done means a formatted, warning-free build, a green quick
suite, and the CLAUDE.md code and test rules met.

## Documents

Types, places, templates and rules, including session start and end, are in
[docs/documents.md](../../docs/documents.md). Owner in-game checks go in no document: the end report says what to
check, and silence means acceptance. Only a brief changes an ADR's status.

## User decisions

The owner decides the direction, the look, how mechanics work and the high-level architecture, and gets a
recommendation for each. The orchestrator decides alone only low-risk and cosmetic matters and lists them in the end
report. Where an open question has an answer consistent with Remake, that answer is the default without asking.

## Research and review

**Remake research.** Tag every finding **Observable** (visible to the player) or **Internal** (how Remake does it:
context, not spec). Cite `path:line`. Describe the r16397 behaviour and mark findings touched by a later changelog
entry. A hand-over of state visible on two things (a ware leaving hands and appearing in a house) gets its tick
sequence relative to the effect tick, so the implementation adds no stand tick.

**Design review.** Observable behaviour must be kept, and the review names what to pin with a test from the original's
numbers. An Internal choice from Remake stays only when it wins on determinism, modularity, testability, performance
and simplicity, and the design must scale without speculative generality; visible improvements need the owner's
approval (see Reference in CLAUDE.md).
