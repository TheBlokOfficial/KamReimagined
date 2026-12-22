# ADR-0056: Module `gizmo`, debug layers over the map

- **Status:** Accepted (2026-12-22)
- **Date:** 2026-12-22
- **Decided by:** orchestrator; the module's purpose, hosts and layer order were set by the user (2026-12-21)

## Context
- The editor, the generator and AI work need to see passability, terrain data, routes and AI intent on the map.
- Such a view must not be able to change a match, and must not give an advantage in multiplayer.
- Design, interfaces and tests: [gizmo.md](../design/gizmo.md).

## Decision
- **A module `src/gizmo`** (`kr::gizmo`) on `core`, `data`, `sim` and `render`, gaining `ui` with its toggle panel and
  `ai` with the AI layers. Only `game` links it.
- **Layers read through const access and produce a neutral draw list** (a tile colour field, lines, marks, labels) whose
  types live in `render`; `render` does not know the module.
- **Hosts:** the editor always, a match only with `--gizmo` in a developer build, never in multiplayer.
- **A draw list is rebuilt only when its source changes.**

## Alternatives considered
- Extending `sim::PlayerView`: it would hand the omniscient data to AI code.
- A colour field only: cannot draw routes, grid or numbers. Primitives only: a whole-map tint is a quad per tile.
- Layers drawing with GL themselves: not testable without a context, and no reuse on the minimap.
- The code inside `game` (replays and AI tournaments would link all of `game`) or inside `render` (the layers need `ai`).
- A setting or menu entry to turn it on: a player would find it.
- A separate tool window, as in Remake.

## Consequences
- Layers are tested without a window.
- In lockstep every client holds the whole state, so the gate guards the shipped game, not a modified one.
- The AI layers need three new const accessors in `host`, `game` and `ai`.
