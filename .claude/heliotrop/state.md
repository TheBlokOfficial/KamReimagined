# Engine state

## Handover

Engine changes decided by the owner in KamReimagined session 157 (2026-12-06), for a session in
`D:\Projekty\Heliotrop`. The project side was carried out in session 158: document map `docs/documents.md`, state
document `docs/status.md`, contract `## Documents` and `## Workflow` (mapping). The 160k notice point is not set: the hook ignores
`## Overrides` for the context thresholds today, and the owner changes that in the engine.
The session 157 plan is in git (`7e57c2f`, `docs/sessions/2026-12-06-docs-workflow-plan.md`).

**Findings.**

- **The session-start hook output is clipped.**
  - The hook injects ~22 KB: about 10 KB of `core/orchestrator.md` plus the whole contract.
  - Claude Code keeps about 10k characters. It replaces the rest with a ~2 KB preview and a file path, so an agent
    that does not read the file never sees the contract.
  - The engine has no size check.
- **The session start is one sentence with undefined terms**: "continuing", "state of work", "newest handover",
  "focus is clear".
  - No rule picks the next work.
  - An unclear opening turns into a conversation, which blocks a session that runs unattended.
- **Delegation is guidance, not a Core rule.** Conversation mode sets no limit on the orchestrator's own reading, and
  an orchestrator was seen doing research itself.
- **`write-doc` and the 4.0 principle.** The skill has no lifecycle rules (growth, removal, retention). Under the 4.0
  principle that no structure is required, project documents grew into unbounded prose.

**Decided.**

- **H1 Hook size.**
  - The injection stays at ≤ ~8k characters: Core rules plus the start procedure.
  - Reading the contract by path is step 1 of the start.
  - A hook test asserts the size.
- **H2 Session procedure as steps.**
  - **Start:**
    1. Read the contract.
    2. Read the mapped state document.
    3. Take the first queue item and read its sources and the newest handover.
    4. Say the plan in one sentence.
    5. Work.
  - **Bare opening.** "Start", "continue" or the handover's resume phrase means build on the queue, not conversation.
  - **End:** a checklist driven by the project's document rules.
- **H3 Principle change** (owner, replaces 4.0's "no structure is required").
  - Every document the engine writes to has rules declared by the project: purpose, template, when to add, when to
    remove, size limit.
  - When rules are missing, the engine proposes them.
  - Default templates ship for a state document (status tables and a queue) and a handover note. The project's own
    templates win.
  - The uninstall test still holds.
- **H4 Delegation becomes a Core rule, in every mode, with a threshold.** A search over more than ~2 files, or more
  than ~200 lines of reading, goes to a researcher.
- **H5 Context thresholds stay absolute.** A project raises them through `## Overrides`; KamReimagined will set a
  notice point of 160k.
- **H6 Lifecycle rules in `write-doc`:** size limits, deleting finished items, retention by count rather than by
  days.
- **H7 Skill names do not collide with Claude Code built-ins.** `init` collides with the built-in `/init` (which
  writes a CLAUDE.md), so typing `/init` never reaches the engine. Rename every colliding skill to a unique name and
  check the others (`end`, `protocol`, `write-doc`) against the built-in command list.
- **H8 Upgrade path.** Decide whether this release changes the contract format.
  - If it does, the session-start hook says so in its notice, as it already does for 3.x, and setup migrates the
    contract.
  - If not, existing projects need no setup run.
  - The release notes say which case applies.
- **Handover content.** The handover note carries what the next session needs and the state document lacks: work in
  flight, traps, open decisions, first step. It is not a session summary.
