# Session 157: documentation and workflow redesign plan

Organizational session, no game code. It audited the status documents, the `docs/` tree, the decision records and
the session procedure. The owner decided the direction below, and the next sessions carry it out.

**Findings.**

- **Status is spread over several places.**
  - The roadmap prose repeats the AI and events state three times. Its list numbering is broken, and the line about
    E6 is stale.
  - The ADR slice tables have no status column. ADR-0030 still says "Next: S0a".
  - Done and next live only in session notes and commit subjects.
  - Slice IDs drift between places: S1, S1a/S1b, S1b-3a.
- **`backlog.md`** has 35 free-form bullets with no IDs or dates. Some are about 100 sessions old.
- **`docs/design/`** holds 13 recon directories.
  - 12 belong to closed topics (phase 4, fog, minimap). The archiving rule should already have moved them.
  - `ai-recon/` and `enemy-ai-recon/` cover one topic.
- **Research and archive.** `research/kam-remake/README.md` indexes 103 of 114 notes. `archive/process/` is one
  dead experiment.
- **Handover notes** have no common structure, and about four are written per day.
- **No document describes how a subsystem works now.**
  - The ADRs are a decision log, a slice plan and an amendment ledger at once, and nobody updates them after the code
    lands.
  - The save version shows the problem: `sim.md` and ADR-0024 say 76, ADR-0029 says 83, and the code says 87
    (`world_save.hpp:20`).
  - `overview.md` dates from 2026-10-30, and its open questions were decided long ago. `docs/architecture/` links 6 of
    the 31 ADRs.
- **Slices return partial before writing anything.** The area they had to read was larger than their budget, and
  nothing measured it beforehand.

**Decisions (owner).**

1. `docs/status.md` (Polish) replaces `docs/roadmap.md`.
   - It is the only place for phase, stage and slice status and for the work queue.
   - `backlog.md` stays the pool of unscheduled items.
2. Slice lists live only in `status.md`. An ADR holds the decision and its reasons.
3. Superseded documents are deleted, not archived, because git keeps the history. This covers the handover notes
   beyond the newest five, the recon and reviews of closed topics, and all of `docs/archive/`.
4. Every document type has declared rules in the project: purpose, template, when to add, when to remove, size limit.
5. A handover note carries only what the next session needs and `status.md` does not hold. It is not a session
   summary: the work done is in `status.md` and `git log`.

**Plan.** P1, P2, P4 and P8 form the core of the change and go first. P3, P5 and P7 follow, and P6 is done one
subsystem at a time.

- **P1 Document map.** `docs/README.md` maps every document type. For each type it gives the place, purpose, language,
  template, when to add, when to remove and the size limit. The contract `## Documents` shrinks to a pointer to it.
- **P2 `status.md`.**
  - **Contents.**
    - Phases table (phase, scope, status ☐ ◐ ☑).
    - Stages table for the current phase (stage, ADR, slices done/total, status).
    - One slice table per active stage (#, goal, size, status, session, audit).
    - **Queue:** the ordered slice IDs. A session takes the first one and removes it when done.
    - **Audit:** one line with the review marker. The unaudited scope is the rows marked `·` in the audit column.
  - **No prose.** The sound and scripts paragraphs are product directions and move to `deviations.md`.
  - **Closing a stage.** The stage collapses to one row, and its slice table is removed.
  - **Migration.**
    - The slice tables of ADR-0029 to ADR-0032 move to `status.md`, with their done status taken from the session
      notes and git.
    - Each ADR keeps a pointer in place of its table.
    - Every link to `roadmap.md` is fixed, in CLAUDE.md, the contract, the backlog and the other documents.
- **P3 Backlog.** The bullets become a table: ID `B-NNN`, area, date added, one-line item, link. At every phase
  close the table is reviewed: a planned item moves to `status.md`, and an obsolete one is deleted.
- **P4 Handover notes.**
  - **Template:** In flight (unmerged branches, partial slices and their handover files), Traps (findings that would
    cost the next session time), Open decisions, Start with (the queue ID or an action). At most ~30 lines.
  - **Retention:** only the newest five notes stay in `docs/sessions/`. Older ones are deleted at session end.
- **P5 Cleanup.**
  - Delete `docs/archive/`, the recon and reviews of phase 4, fog and minimap, and the session notes beyond the
    newest five.
  - Merge `ai-recon/` into `enemy-ai-recon/`.
  - Move the active recon directories from `docs/design/` to `docs/recon/`, so that `design/` holds only design
    notes.
  - Complete `research/kam-remake/README.md` and rewrite it in English. Fix the outliers in note naming.
  - First repoint every live link into deleted files, including the contract's links to
    `archive/recon/code-quality-recon/`.
- **P6 Knowledge tree.**
  - **Index.** `docs/architecture/README.md` is the index, with one current-state document per subsystem (save, AI,
    fog, economy, combat, UI, content, audio, map). Each says how the subsystem works now and links to its ADRs,
    design notes and research.
  - **ADRs** are frozen. A change is a new ADR, or a "Changed by ADR-XXXX" line at the top of the amended one, and the
    ADR template is updated to match.
  - **Order:** save first (it settles the 76/83/87 versions), then AI, fog and the rest.
  - **Existing documents.** `overview.md` is brought up to date, and `game-map.md` is reconciled with what was built.
- **P7 Mapping and slice size.**
  - Research (what Remake does, leading to a design note or ADR) and mapping (where the change goes in our code,
    with excerpts) are separate kinds of slice.
  - **Every implementation slice is mapped first.**
    - The mapping measures the read area: the source lines the implementer must read beyond the pasted excerpts, and
      the expected lines to write.
    - It fills the size column of the slice row.
    - It splits the slice when the input would exceed ~50k tokens or the output would exceed the contract's line
      limits.
  - Only a mapped slice can stand at the head of the queue.
  - Subagent returns keep the contract format: at most 6 lines, and a partial return writes its file first.
- **P8 Contract.**
  - The document map becomes a pointer to `docs/README.md`.
  - The workflow changes for the mapping rule, the handover template and deletion in place of archiving.
  - `## Overrides` gets a main-context notice point of 160k, with the hard point kept at 200k. Why: the desktop app
    uses about 90k before the first message, and finishing past the notice point costs another 10-20k.

**Start with.** P1, P2, P4 and P8 in one organizational session.
