# Documents

Every document type in `docs/` has a place, a purpose, a template and rules for when it is added and removed. A
document that fits no type here is not written until this map gets the type. Git keeps history, so a superseded
document is deleted, not archived. Language follows CLAUDE.md: everything is English except `direction.md`, `status.md`,
`design/deviations.md` and `design/strategy.md`, which are Polish because the owner reads and decides them.

**Style.** Documents are concise prose with bold run-in titles, like this one. Tables only for data that really is
tabular, bullets only for real lists.

**Finding a document.** Never list a directory of `docs/`: the names alone cost thousands of tokens. Search
[decisions/README.md](decisions/README.md) for a word of the topic to find an ADR,
[research/kam-remake/README.md](research/kam-remake/README.md) for Remake research, and use a content search with a
result limit for the rest. `CHANGELOG.md` is for players: it is not a source, and nobody reads it outside a release.

**Session end.** Update `status.md` (done rows, queue with the entry points of every row, audit marker); clear `direction.md` of decisions that meet its removal rule, in one edit, and name them in the end report; delete `handoff.md`, so a stale note is never
read as current; write it anew only when something is in flight, a trap or an open
decision; delete every document whose removal rule is met, repointing live links in the same commit. Committed
straight to `main`.

**Kept current on change.** The root `README.md`, `tools/README.md` and the high-level architecture documents
`architecture/overview.md`, `architecture/sim.md` (tick order, state ownership) and `architecture/saves.md` (save
format): a slice that changes what they state updates them, and the risk audit checks them against the code.

**No low-level code documentation.** Topical subsystem trees (maps of functions, call graphs and data layouts per
mechanism) are not kept: they go stale faster than they can be maintained. The knowledge lives in readable modular code
with self-explanatory comments, in the architecture documents above, in ADRs and in design notes. A short-lived note
bound to one purpose (a slice map, a handover, a diagnosis) is allowed under `recon/`; it is pinned to a commit and
never maintained.

## Map

Places are relative to `docs/` unless marked otherwise.

| Type | Place | Purpose | Add | Remove | Limit |
|---|---|---|---|---|---|
| Direction | `direction.md` | The only document that binds the direction: the goal, the current bet with its evidence, the owner's decisions, open hypotheses | exists once; changed only when the owner confirms it; details such as numbers go to the element's design, not here | a hypothesis when decided or refuted; a decision when a later one replaces it, or when it is carried out and stands in a design, an ADR or the code | one page |
| Status | `status.md` | The only place for phase, stage and slice status, the work queue and the audit marker | exists once | never | tables only, ~150 lines |
| Backlog | `backlog.md` | Noticed but unscheduled items | when something is noticed and not planned | see Backlog item below | ~40 items, one line each, sub-bullets for detail |
| Deviations | `design/deviations.md` | Player-visible deviations from Remake and product directions, proposed and decided | before any player-visible change | never; a rejected entry stays marked | one entry per deviation |
| Game | `design/game.md` | The prototype gameplay loop | exists once | never | |
| Architecture | `architecture/` (`README.md` index, `overview.md`, `sim.md`, `saves.md`) | How the code is built now: layers, modules and their allowed dependencies (`overview.md`), tick order and state ownership (`sim.md`), the save format (`saves.md`) | with a new high-level topic that is a contract, not a code map | when the code it describes is gone | kept current on change |
| Module guide | `/src/<module>/CLAUDE.md` (repo root) | How to extend one module: the steps, what may be changed, how to check it, traps met; no ideas and no history | when a module is extended piece by piece by agents that do not know the rest of it | when the module no longer grows that way | 60 lines |
| ADR | `decisions/NNNN-<topic>.md` | One decision and its reasons, from [0000-template.md](decisions/0000-template.md); index in [decisions/README.md](decisions/README.md) | when a design is reviewed and decided | never; an accepted ADR's content is frozen, a change is a new ADR and the old one only gets a line "Changed by ADR-XXXX" or "Superseded by ADR-XXXX" | no slice tables or progress (they go to `status.md`) |
| Design note | `design/<topic>.md` | The design of a mechanic, derived from research, input to the review and ADR | before the review of a mechanic | when the ADR supersedes it and nothing links to it for detail | |
| Design review | `design/reviews/<topic>-review.md` | The review of a design note | with the design review | when its topic closes | |
| Recon | `recon/<topic>-recon/` | Code maps (mapping slices) and diagnoses of an active topic, pinned to a commit and never updated | per mapping slice or diagnosis | the whole directory when its topic closes; a slice handover file after its merge | mapping file ≤ ~300 lines of excerpts |
| Remake research | `research/kam-remake/<topic>.md` | What Remake does, with `path:line` citations; index in [research/kam-remake/README.md](research/kam-remake/README.md) | per research slice | when wrong; never for age | ≤ 10 KB per note |
| Technology research | `research/tech-stack/<topic>.md` | Comparison of libraries or techniques before an ADR | before a technology ADR | never | |
| Workflow research | `research/agent-workflow/` | Measurements of agent work behind the workflow rules | when a workflow rule is measured | when the rule it backs is gone | |
| Changelog | `/CHANGELOG.md` (repo root) | Player-visible changes per release | exists once; the entry of a version is written at its release from the git history since the last tag, and nobody adds lines before that | never; entries stay | per version ~15 short lines under New, Changed and Fixed: what a player gains or notices, one line per feature, no intermediate states, no internals |
| Strategy | `design/strategy.md` | The owner's knowledge of how to play (counters, habits, mistakes), in Polish; each rule points to the fact it rests on; input to AI heuristics and map evaluation | exists once | never | |
| Handover note | `handoff.md` | Only what the next session will need and `status.md` does not hold; no session history, no recap of done work | at the end of a session that leaves work in flight, a trap or an open decision; otherwise no note at all | by the next session at its end | ~30 lines |

## Templates

**Status.** Three tables and an audit line. `## Fazy` (Faza, Zakres, Status). `## Faza N: etapy` for the current
phase (Etap, ADR, Plasterki done/total, Status). `## Plasterki`: one table of the queue (#, Etap, Cel, Wejście, Rozmiar, Status,
Sesja, Audyt) in order, so the first row not done is the next work; at most three rows, each serving the current bet in `direction.md`, changed only when that bet is decided or a row is done; a done row leaves the table at once (git keeps
it). `## Audyt`: the last review marker and the unaudited scope (everything from the marker to `main`, only
module names, at most four lines; git shows the rest). Status is empty
(not started), `w toku` or `✓`, centred (`:---:`). No prose beyond a line or two. When a stage closes, its rows leave
`## Plasterki` and only its stages row stays; when a phase closes, its stages table goes too.

**Slice row.** Cel is a headline of a few words that links to the slice's details (for the generator
[generator-slices.md](design/generator-slices.md)); the row itself holds none. Wejście holds the entry points: two to four paths, to code and notes, where the agent starts reading. Whoever adds the row writes them, because they know them then. Rozmiar is lines to read beyond any pasted excerpts and lines to write (`read/write`, e.g. `400/250`),
filled by the mapping slice or, for a slice the contract does not require to be mapped, by the orchestrator's estimate;
`?` before either. Only a sized slice may be the first row not done.

**Backlog item.** Under a `## <Area>` heading, one line `- **B-NNN** (YYYY-MM-DD) <one sentence>. [link]`, with ID never reused and a link to the report or test that shows it; detail the link does not hold goes in indented sub-bullets. An item leaves when it is planned (it moves to `status.md`), when it becomes obsolete, or in the commit that fixes it in passing. At every phase close, and at once when the list passes ~40 items, a review gives each item one verdict: plan, keep or delete; an item kept through two reviews and still unplanned is deleted (git keeps it).

**Handover note.** Four sections, each omitted when empty:

```markdown
# Session NNN handover: <topic>

**In flight.** Unmerged branches, partial slices and the paths of their handover files.

**Traps.** Findings that would cost the next session time: a wrong lead, a flaky test, a tool that misbehaves.

**Open decisions.** Questions for the owner, each with the recommendation.

**Start with.** The queue ID, or the action to take first.
```

It is not a session summary: work done is in `status.md` and `git log`.
