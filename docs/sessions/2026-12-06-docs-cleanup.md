# Document cleanup (session 2026-12-06)

The owner reviewed the steering documents of this project and of the Heliotrop engine section by section. This note
holds every decision. Done and committed (KaM `95a8dfa`, Heliotrop 4.3.0 `1867209`); nothing to resume, the next
session starts from the `status.md` queue (T1).

## Guiding principles

**Keep the meat.** A sentence stays only if a capable developer joining the project needs it to avoid a real mistake:
facts the model cannot infer (paths, references, conventions, language), hard limits, rules born from a real failure
(one sentence with its reason). Cut process prescriptions, numeric thresholds without proof, history, duplicates and
anything the repository shows. Drastic cuts are wanted even at some cost to the workflow.

**Tone.** "Never/always/must" only for true hard limits. Everything else is a default with its reason, leaving the
model its judgment. Formal, plain language, no slang.

**One fact, one place.** Remove every duplicate; keep the fact in the place that owns it.

**Engine vs project.** The engine (Heliotrop) imposes only the cooperation model of user, orchestrator and subagents
and its own mechanics (context budget, handover, document discipline). Project policy (who decides what, workflow,
tests, commits, prohibitions) belongs to the project contract. The engine does not speak for a project; where the
contract is silent, it asks when a decision is risky or irreversible.

**The orchestrator is a lead.** It has opinions, recommends, decides, talks with the user as a peer, judges reports
critically and distributes work because that is how a good lead works, not because rules forbid it to act. Avoid
wording that makes it a task relay.

## Heliotrop: plugins/heliotrop/core/orchestrator.md

- Intro: role as a lead (above), precedence user > contract > rules, core rules always apply, the rest is guidance.
  Drop the sentence on which hook sends which notice.
- Main context: condense to 2-3 sentences: at the notice point wrap up, at the hard point finish through
  `heliotrop:helio-end` and ask the user; the reminder every further step stays.
- Subagent budget: keep, and add the prevention: a slice is sized to fit the budget before it is delegated
  (measure, split, then delegate), so agents do not return `partial` because the orchestrator misjudged the size.
- Context economy becomes a definition of a task: anything that needs reading, searching, running or editing is a task
  the lead delegates (brief, subagent, report, decision). Itself it answers from what is already in its context,
  reads and edits the steering documents (contract, state document, handover) and does mechanical steps on results
  (commit, merge, git status); it may look at a short excerpt when a decision hinges on it. Reason: a small lookup
  can grow unnoticed and flood the main context, which is re-sent every turn; a brief and a report cost little.
  No numeric thresholds. Frame it as the lead's choice, not a prohibition.
- Quality, not kind: rename (e.g. "Documents") and merge with working.md Documents into one section on document
  discipline: documents current, true, without duplicates, clear without the conversation; their rules are declared
  in the contract `## Documents`; propose missing rules or documents, the user decides; one fact in one place
  (nowhere if the repo shows it, the project if true without the engine, the contract if only the engine needs it);
  the engine does not name itself outside `.claude/heliotrop/` unless the contract allows it.
- The user decides: only the relationship: the user decides, the lead brings each open question with its
  recommendation, asks them together in one message and keeps working on what the answers do not block. Which
  decisions are the user's is declared by the contract `## User decisions`; where it is silent, ask when a decision
  is risky or irreversible. Remove the generic list.
- Session start: simplify to: read the contract, the state document and the newest handover note; take the first
  queue item or the user's topic; say the plan; work. Keep: a bare opening ("start", "continue", `/helio-start`, the
  resume phrase) means work on the queue without asking, so an unattended session never blocks.

## Heliotrop: plugins/heliotrop/core/working.md

- Modes: rewrite as two ways of cooperating with the user, without mode names or transition rules: the user sets a
  goal and the lead leads the team to the result; or the user wants to think together, the lead is a thinking
  partner and the team fetches facts.
- Delegation: keep only "a return is a claim": check it as far as the next decision needs; when two returns
  contradict, check the source. Drop the agent list and the commit rule.
- Failures: shorten: retry once with a narrower brief, then bring it to the user with evidence and a recommendation;
  never weaken a check to make it pass (true hard limit); a pre-existing failure is reported, not fixed in the slice.
- Briefs: keep short: goal and why, known files, constraints and decisions made, done criteria, short return; paste
  only what the agent cannot read itself. Drop the rule on the number of review findings.
- Slices: keep the core: one coherent item per agent, sized to the budget before delegation, parallel when files
  are disjoint. Drop the detailed cases.
- Focus: delete.
- Communication: keep: flag costs and risks the user likely does not see, with a recommendation; conversation
  language from the contract. Add the report rhythm: during work, short status lines only when something changes;
  the long report only at the end; a question asked mid-work gets an answer, then back to short lines, no further
  essays. Drop the rest.
- Documents: merged into the orchestrator.md document section (above).
- Session end: one line: run `heliotrop:helio-end`.

## Heliotrop: other files

Reading (added later): helio-protocol point 2 says that when the brief names a section, the agent reads only that
section (Grep for its heading, then the range) and a whole file only when it is short or needed in full; working.md
Briefs says a brief points to sections by their headings.

Fix references elsewhere in the engine (skills, templates, hooks, README) to sections that move or disappear
(`## Overrides` stays a valid optional contract section; working.md `**Documents.**`, `**Focus**`, Modes, contract
`## Language`). Bump the plugin version (expected 4.3.0, following the repo's own scheme), build the package, commit
and push.

## KamReimagined: .claude/heliotrop/contract.md

- `## Project` becomes a map of where things are: links only, conversation in Polish, the reference path (its
  prohibitions live in CLAUDE.md).
- Add: no question widgets or answer buttons; questions go in the message text (the owner answers in text).
- `## Workflow`:
  - Pipeline of a mechanic: skeleton only (research, design note, review, ADR, slices, implementation), no repeats.
  - Mapping stays as the protection against `partial`: measure the slice, split, then delegate. Shorter, no history
    beyond one reason.
  - Remove Orchestrator reading, Never idle and Messages (now in the engine), Commits (CLAUDE.md and User decisions
    cover them), and the `World`/`House`/`Unit` field rule.
  - Agents: one line on models (sonnet by default, opus for `sim`, save and the heaviest slices). Slice size: one
    sentence (small, one subsystem); drop the tables.
  - Briefs and returns: keep only the UI widget table from research, a `partial` return writes what it learned to a
    file first, agent worktrees are removed once merged or abandoned.
  - Slice order: one sentence: first a thin end-to-end path visible in game, then slices that deepen one part.
  - Risk audit: described in one place only (merge "no per-slice review or test-writer" into it), short: what, when,
    the marker in `status.md`.
- `## Checks`: everything goes through `tools/check.ps1`, which queues runs machine-wide (waiting is normal); the
  definition of done. Drop the timeout and polling micro-instructions.
- `## Documents`: pointer to `docs/documents.md`; owner in-game checks go in no document (silence means acceptance);
  only a brief changes an ADR's status. Move the rest (handover naming, keep the newest five, kept-current documents,
  session end steps) into `docs/documents.md` where not already there.
- `## User decisions`: the owner decides the direction, look, how mechanics work and high-level architecture, and
  gets a recommendation for each; the orchestrator decides alone only low-risk and cosmetic matters and lists them in
  the end report. Remove "such an ADR is Accepted at once".
- `## Overrides`: delete the empty section.
- Research and review: remove the line on naming the engine and "dense markdown". Remake research keeps:
  Observable/Internal tag, cite `path:line`, describe r16397 behaviour and mark later changes, and one sentence on the
  tick sequence of a hand-over (it prevented a stand-tick bug). Technology research: one sentence or remove. Design
  review: two sentences (Observable kept; an Internal choice from Remake stays only when it wins; visible
  improvements need the owner's approval) or a pointer to CLAUDE.md Reference.

## KamReimagined: CLAUDE.md

- Goal: rewrite in formal language: a reproduction of the original game that keeps its core gameplay faithful, built
  on modern technology and architecture. No slang ("same game in feel, not a 1:1 copy").
- Layout: trim what the repo shows; keep the pointer to overview.md and that the repo is private. Game and Assets stay
  one-line pointers.
- Reference: halve it; the only place of this rule; changes after r16397 are adopted by the owner.
- Language: keep the rules; move the document style paragraph to `docs/documents.md`.
- Build: drop linking details visible in `cmake/` (static libgcc, libwinpthread).
- Code and Simulation: keep.
- Tests: keep where tests live, scenario tests for sim behaviour (ADR-0017), the slice writes only critical tests,
  what is not tested. Drop the "review session" workflow sentence.
- Deviations rule: delete (User decisions covers it).
- Never: new graphics become "needs the owner's approval; use existing sprites first". The rest stays.

## KamReimagined: docs/design/deviations.md

Becomes a short register of accepted differences from the original, one line each, without the proposal procedure.
Its value: later sessions and tests compared to the original's numbers do not "fix" a deliberate difference.

## KamReimagined: README.md

Intro matches the new Goal and the new deviations role; Building drops the contract link and mentions
`tools/check.ps1`; Controls and command-line options refreshed to the current game (it has a menu, campaigns and
units, not a terrain prototype); Structure and Documentation merged into one short section.

## KamReimagined: docs/status.md

Queue item for the next session: move off CLion: pleasant terminal commands to build, run and test.
