# ADR-0050: Core phase before the editor, generator before the AI

- **Status:** Accepted (2026-12-21)
- **Changed by:** ADR-0054
- **Date:** 2026-12-21
- **Decided by:** user (owner, 2026-12-21)

## Context
- [ADR-0034](0034-roadmap-to-1-0.md) puts the own map format and the editor in phase 9 and the AI in phase 10, with the
  generator in phase 11 interleaved with the AI.
- The editor needs a clean `Shell`, `Application` and `World` first: a screen contract that hosts an editor screen, run
  paths out of `ApplicationOptions`, a `MatchLauncher`, and terrain behind one owner that the editor and the generator
  both mutate. The scope and the seams are in [core-split.md](../design/core-split.md).
- The owner moved the generator before the autonomous AI because the generator makes the maps the AI is tested and
  evaluated on.

## Decision
The core cleanup is its own phase 9, the generator comes before the autonomous AI, and the later phases move up by one
or two numbers. Everything else in ADR-0034 (scopes, reasons for the other parts of the order, "Later" items) stays.

| Phase | Scope | Version after closing |
|---|---|---|
| 9 Core | Cleanup of `Shell`, `Application` and `World` before the editor ([core-split.md](../design/core-split.md)) | none |
| 10 Editor v1 | Own map format with terrain layers, editor from the game panels, overlay module ([editor-generator.md](../design/editor-generator.md)) | 0.5 |
| 11 Map generator v1 | Generator of maps from the player layout down | 0.6 |
| 12 Autonomous AI v1 | Through `PlayerView`, AI-vs-AI tournaments, replays ([replays.md](../design/replays.md)) | 0.7 |
| 13 Campaigns | TSK/TPR campaigns, editor extensions, mission events; the paused classic-AI and mission-event stages resume | 0.8 |

The version column follows [ADR-0036](0036-version-numbering-to-1-0.md): the minor version goes to whichever phase
closes next. Phase 9 changes nothing for the player and closes without a version bump, so the editor takes 0.5, the
generator 0.6, the AI 0.7 and the campaigns 0.8; 0.9 stays the release candidate.

## Alternatives considered
None recorded; the owner decided the order directly.

## Consequences
- Phase numbers 9-13 in the live documents follow this table: `status.md`, `deviations.md`, `backlog.md`, the design
  notes. Frozen ADRs keep the old numbers and are read through this one.
- ADR-0034 gets a "Changed by" line; its text is unchanged. ADR-0036 needs no change.
- The AI and the replay viewer (phase 12) and the generator (phase 11) wait for the editor (phase 10) as before.
