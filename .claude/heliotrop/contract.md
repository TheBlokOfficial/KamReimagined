# Project contract

## Project

- Goal, layout, conventions, language of documents, code and commits, prohibitions: [CLAUDE.md](../../CLAUDE.md)
- Modules and their dependencies: [overview.md](../../docs/architecture/overview.md)
- Building and running: [README.md](../../README.md); tools and manual check steps: [tools/README.md](../../tools/README.md)
- State of work: [status.md](../../docs/status.md); handover note: [docs/handoff.md](../../docs/handoff.md) (absent
  means nothing carries over)
- Behaviour reference: `D:\Projekty\kam_remake_ref`; game install with the frozen assets: `D:\Gry\KaM Remake Beta r16397`

## Language

Conversation in Polish. The owner answers in text, so ask in the message, not with question widgets or answer buttons.
Messenger style: short messages, no report on every turn; the long report only at the end (owner, 21.12).

## Workflow

**Pipeline of a new mechanism** (gameplay, UI or infrastructure): research (`researcher`), design note comparing 2–3
variants with mature engines' practice, not only Remake, design review (`reviewer`), ADR, slices in
[status.md](../../docs/status.md), implementation (`implementer`), `doc-writer` when an API or a decision changed.

**Mapping.** A slice in `sim` or save, one that adds a module, or one whose size the spec does not show is mapped
before it may head the queue. The mapping writes verbatim excerpts with path and line range plus the spec rows to
`docs/recon/<area>-recon/`, measures the lines to read beyond them and to write, fills the row's size as `read/write`,
and splits the slice when it does not fit the agent's budget. Any other slice gets its size from the orchestrator's
estimate from the spec, and its implementer reads the code itself. The fit counts a fixed ~40k for instructions,
building, testing and fixing on top of the lines.

**Slice cuts.** Cut slices along topic seams that leave `main` green; size only decides whether a topic is cut further
along a seam. Small fixes in one module go to one agent together, within the budget.

**Agents.** `sonnet` for every agent, including `sim`, save and determinism slices, tests and audits; `opus` only for
the design review of a new mechanism and for a retry after a `sonnet` agent failed or returned a doubtful result
(owner, 21.12: opus agents cost several times more and found nothing the audit could not do without). The
orchestrator stays on `opus`.
A slice is small and stays in one subsystem.

**Model in every agent call.** Every Agent call passes `model` explicitly, with the value `agent-model` and
`## Workflow` give it. Without it the model hook rewrites the call after auto mode reviewed it, and auto mode refuses
the call.

**Where implementers work.** In the main checkout (one at a time; the orchestrator commits nothing meanwhile) or in a
persistent slot `.claude/slots/slotN` in the project (N = 1–3), which the orchestrator prepares with
`tools/slot.ps1 -Slot N -Branch <branch>` and names in the brief as the working directory. Never the Agent tool's
worktree isolation. Up to three implementers run in parallel, each in its own slot, when their files are disjoint. A slot
brief says to use absolute paths under the slot (relative ones have landed in the main checkout). A merge done in a
slot ends with `git checkout --detach` there, so the main checkout can take `main` again.

**Briefs and returns.** Every implementer brief says to start with `git checkout -b <branch> main` (main checkout) or
names the prepared slot, and to run `tools/kr.ps1 format` before committing. A UI brief carries the lossless widget
table from research (per visible widget: type, style, background sprite or panel, font, colour, alignment, margins,
anchors, position, size), and the implementer ticks every row before `done`. An implementer writes a details file only for a reader: a `partial`
return's handover (`docs/recon/<area>-recon/<slice>-handover.md`, committed on its branch) or a path the brief names;
otherwise `Details: none`, and what lasts goes in the commit message (a researcher writes into its note). An implementer past its budget whose code and tests are written finishes the mechanical rest itself (build,
test runs, fixes the failures point to, formatting, documentation lines, the final suite) instead of returning
`partial`: a successor would reread everything to do it. It returns `partial` only when design or code is still
unwritten.

**Sizing for opus.** The mapping's `read/write` estimate is doubled for an opus retry before the fit check: opus
slices in `host` and `server` ran about twice their mapped size.

**Bug fixes.** A fix return states, per bug, in a sentence or two of plain words, why the bug happened (the cause,
not the symptom) and why the fix removes that cause rather than covering it; the orchestrator passes it to the owner.

**Slice order.** First a thin end-to-end path visible in game, then slices that each deepen one part.

**Risk audit.** There is no code review or `test-writer` per slice: the owner checks the game, and bugs go to a fix
session. At the end of each phase or on request, a risk audit covers what the game does not show at once, from the
marker in `## Audyt` of `status.md` to `main`: every `sim` state field saved and hashed, determinism hazards
(hashed-container order, `float`, addresses), data parsers, a long determinism run on a real mission with a mid-game
save and load, open review fixes. One or two `reviewer`s for all risks at a phase end (one per risk only before the
0.9 release), `test-writer` for missing critical tests, one `implementer` per area for fixes, a full check, then the
marker moves. Every end report states the unaudited scope.

## Checks

Every build and test run goes through `tools/check.ps1`, which lets at most three runs build at once machine-wide;
waiting in its queue is normal. The script blocks until its run ends: call it in the
foreground with the longest tool timeout (600000 ms); if the run may take longer, start it in the background and wait
for the completion notification. Never sleep, poll or tail its log while waiting.
While working, run only the area's tests (`-Filter`); run the full quick suite once, before `done`. Size slices as one
area per agent rather than many small ones. Done means a formatted, warning-free build, a green quick
suite, and the CLAUDE.md code and test rules met.

## Documents

Types, places, templates and rules, including session start and end, are in
[docs/documents.md](../../docs/documents.md). Owner in-game checks go in no document: the end report says what to
check, and silence means acceptance. Only a brief changes an ADR's status.

**Intent, not wording.** Conversation explains what is meant; it is not text for the record. This holds for documents,
briefs, code comments and commits alike: write the rule or fact that follows, in terms that stand without the
conversation, and leave out its phrasing, analogies and examples unless the example is itself the requirement. Exact
values, names and explicit decisions are kept as given.

## User decisions

The owner decides the direction, the look, how mechanics work and the high-level architecture, and gets a
recommendation for each. The orchestrator decides alone only low-risk and cosmetic matters and lists them in the end
report. Where an open question has an answer consistent with Remake, that answer is the default without asking.
Commits and pushes to `origin` (branches, `main` and tags) need no asking; never force-push `main`.

## Overrides

agent-model: default sonnet
context-budget: opus 160k, sonnet 150k

## Notes

**Remake research.** Tag every finding **Observable** (visible to the player) or **Internal** (how Remake does it:
context, not spec). Cite `path:line`. Describe the r16397 behaviour and mark findings touched by a later changelog
entry. A hand-over of state visible on two things (a ware leaving hands and appearing in a house) gets its tick
sequence relative to the effect tick, so the implementation adds no stand tick.

**Design review.** Observable behaviour must be kept, and the review names what to pin with a test from the original's
numbers. An Internal choice from Remake stays only when it wins on determinism, modularity, testability, performance
and simplicity, and the design must scale without speculative generality; visible improvements need the owner's
approval (see Reference in CLAUDE.md).
