# Project contract

## Project

- Goal, layout, conventions, language of documents, code and commits, prohibitions: [CLAUDE.md](../../CLAUDE.md)
- Modules and their dependencies: [overview.md](../../docs/architecture/overview.md)
- Building and running: [README.md](../../README.md); tools and manual check steps: [tools/README.md](../../tools/README.md)
- Direction, the only document that binds it: [direction.md](../../docs/direction.md)
- State of work: [status.md](../../docs/status.md); handover note: [docs/handoff.md](../../docs/handoff.md) (absent
  means nothing carries over)
- Behaviour reference: `D:\Projekty\kam_remake_ref`; game install with the frozen assets: `D:\Gry\KaM Remake Beta r16397`

## Session start

This is the whole session start, the same every time.

1. Read, in one message and nothing besides: this contract, the working guidance, [status.md](../../docs/status.md),
   [direction.md](../../docs/direction.md) and, if it exists, [handoff.md](../../docs/handoff.md).
2. Take the topic the owner named, else the note's "Start with", else the first queue row that does not wait for the owner.
3. Say in a few lines where the work stands and what happens next, then send the agents or answer the owner.

No searching, no git history, no listing of files, no other document: the agent gets the row's entry points and reads them
itself. A row without entry points goes to its agent with the goal alone, and the agent finds the files.

## Language

Conversation in Polish. The owner answers in text, so ask in the message, not with question widgets or answer buttons.
Messenger style: short messages, no report on every turn; the long report only at the end. An evaluation of
an idea may be longer: shortness never hides a cost, a doubt or an alternative.

## Workflow

**Pipeline of a new mechanism** (gameplay, UI or infrastructure): research (`researcher`), design note comparing 2–3
variants with mature engines' practice, not only Remake, design review (`reviewer`, in direction mode first: should this
be built at all), the owner's choice from the half-page outcome, ADR, slices in
[status.md](../../docs/status.md), implementation (`implementer`), `doc-writer` when an API or a decision changed.

**Mapping.** A slice in `sim` or save, one that adds a module, or one whose size the spec does not show is mapped
before it may head the queue. Map only the slices about to be implemented, because maps age with the code. A map in
`docs/recon/<area>-recon/` holds the goal, exact signatures to add, call sites (`path:line`), steps, tests, done when
and only the excerpts the implementer needs, and fills the row's size as `read/write`. Other slices get their size from
the orchestrator's estimate.

**Sizing.** One agent, one result. The fit check is lines to read and write, about 13 tokens each, plus a fixed ~40k;
make it for reviews, audits and document work too, by the files they must open. Checking or proving a result is a
separate task. Cut along topic seams that leave `main` green. Small fixes in one module go to one agent together.

**Agents.** `sonnet` for every agent; `opus` only for the design review of a new mechanism and for a retry after a
`sonnet` agent failed or returned a doubtful result. The orchestrator stays on `opus`.

**What the orchestrator reads** (the owner, 2026-12-26: one session has to last for many tasks). Its context holds decisions,
not material.

- It reads the documents of `## Session start` and the returns of agents. A brief is written from these and names the row's
  entry points; the orchestrator does not search for files or read source files, scripts, module guides, recon notes or
  reviews to write it.
- A design note, an ADR and their corrections after a review are written by `doc-writer` from a brief with the decisions; a
  design that must first look at the code is drafted by `researcher`.
- Pictures are judged by the agent that makes them. The orchestrator opens at most one per slice, when the look is
  about to be shown to the owner.
- A brief asks for a return of at most 15 lines; the rest goes to the document under Details. What every implementer brief
  repeats stands in [brief-implementer.md](brief-implementer.md): name that file in the brief and write only what is
  particular to the slice.

Safety comes first: the orchestrator still reads the decisive lines itself when two returns contradict each other, when a
return is doubtful, before it tells the owner something as a fact that no return or document shows, and before an
action that is hard to undo. A change in `sim`, save or network formats gets its check from a `reviewer` when its tests do not
cover the risk, never from skipping it.

**Checking before an answer.** The orchestrator makes at most two small lookups of known size. When
they do not settle the question, it says what it knows and what it does not, and proposes an agent with its scope in one
sentence.

**Where implementers work.** In the main checkout (one at a time; the orchestrator commits nothing meanwhile) or in a
persistent slot `.claude/slots/slotN` in the project (N = 1–3), which the orchestrator prepares with
`tools/slot.ps1 -Slot N -Branch <branch>` and names in the brief as the working directory. Never the Agent tool's
worktree isolation. Up to three implementers run in parallel, each in its own slot, when their files are disjoint. A slot
brief says to use absolute paths under the slot (relative ones have landed in the main checkout). A merge done in a
slot ends with `git checkout --detach` there, so the main checkout can take `main` again.

**Briefs and returns.** Every implementer brief says to start with `git checkout -b <branch> main` (main checkout) or
names the prepared slot, and to run `tools/kr.ps1 format` before committing. A UI brief carries the lossless widget
table from research (per visible widget: type, style, background sprite or panel, font, colour, alignment, margins,
anchors, position, size), and the implementer ticks every row before `done`. A `partial` return leaves its handover in
`docs/recon/<area>-recon/<slice>-handover.md`, committed on its branch. With code and tests written, an implementer
past its budget finishes the mechanical rest instead of returning `partial`.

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
A slice runs only its area's tests (`-Filter`), one module per run in the form `^module\.` without `|`, because only
that form skips building the other test programs. An implementer finishes the code before the first build and reports
the number of builds. Done means a formatted, warning-free build, green area tests, and the
CLAUDE.md code and test rules met. The full quick suite runs on the merged `main` once per sector (a group of related
slices), and always before a push to `origin/main`, in a free slot; a failure is fixed before the next merge. The
orchestrator starts every run of the whole suite itself, in the background, because an agent that waits loses its
cached context; an agent is called only to analyse a failure. A slice that changes save or network formats, or shared test or build files, still runs the full quick suite
itself.

**Checks match the size of the change.** A small fix gets its area's quick tests and nothing more:
no measurement campaign, no proof beyond the cause, no slow run. The `[slow]` cases and the runs over every installed
map (`tools/all_maps.ps1`, 5 minutes) run once, together, at the end of a phase, or after a change of the map format. The
orchestrator starts them in the background, split into parallel processes, while other work goes on; no agent waits for
them and no merge does, and a failure becomes a fix of its own. A change meant to alter recorded mission hashes says so
in its return, and the recording is renewed in that run. A brief states the checks it wants, and an agent that has only
a test run left returns at once.

**Timing.** A timing measurement that needs an idle machine is left for the end of the session.

## Documents

Types, places, templates and rules, including the session end, are in [docs/documents.md](../../docs/documents.md); read
the part you need when you write a document, not at the start. No agent lists the directories of `docs/` or touches or reads
`CHANGELOG.md` outside a release; how to find a document is in documents.md, "Finding a document". Owner in-game checks go in no document: the end report says what to
check, and what the owner has not commented on is unaccepted, not approved. Only a brief changes an ADR's status.

**Ideas.** An idea nobody decided on goes to [backlog.md](../../docs/backlog.md) under `## Ideas`, one line with its date,
so that it is not lost and binds nobody.

## User decisions

The owner decides the goal, priorities, the look and how the game feels and plays, and chooses between directions. The
orchestrator decides algorithms, architecture, names and tools, and explains a choice that is costly to undo before making
it. Where a look has real alternatives, they are shown as a picture composed from the game's sprites. Low-risk and
cosmetic matters the orchestrator decides alone and lists in the end report. Where an open question has an answer
consistent with Remake, that answer is the default without asking. A version the owner has seen and used stays selectable
until they choose its successor.
Commits and pushes to `origin` (branches, `main` and tags) need no asking; never force-push `main`.

## Overrides

agent-model: default sonnet
direction-document: docs/direction.md

## Notes

**Remake research.** Tag every finding **Observable** (visible to the player) or **Internal** (how Remake does it:
context, not spec). Cite `path:line`. Describe the r16397 behaviour and mark findings touched by a later changelog
entry. A hand-over of state visible on two things (a ware leaving hands and appearing in a house) gets its tick
sequence relative to the effect tick, so the implementation adds no stand tick.

**Design review.** The review names what to pin with a test from the original's numbers. An Internal choice from Remake
stays only when it wins on determinism, modularity, testability, performance and simplicity, and the design must scale
without speculative generality.
