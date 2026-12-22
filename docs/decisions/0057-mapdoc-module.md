# ADR-0057: Module `mapdoc`, the map document behind the editor

- **Status:** Accepted (2026-12-22)
- **Date:** 2026-12-22
- **Decided by:** orchestrator; the editor's function list was decided by the user (2026-12-22)

## Context
- The editor changes a map by hand, with undo and a test match. A match simulation has no removal or move functions and
  holds neither the look nor the player setup, so it cannot be the edited object.
- Design, interfaces and tests: [editor.md](../design/editor.md); the file format is [ADR-0055](0055-own-map-format.md).

## Decision
- **A map document owns the edited data; a display `World` that never ticks shows it.** Both live in a new module
  `mapdoc` (`core`, `data`, `sim`, `content`), used by `game` and not by `server`. No edit function enters the match
  simulation.
- **The document holds the terrain as the player sees it**, so loading a map applies no terrain effects again.
- **One history of strokes:** differences for terrain and tiles, shared snapshots for everything else.
- **Painting obeys the game's placement rules**; steepness is shown, not forbidden.
- **The editor's content is the function table in [editor.md](../design/editor.md#user-and-scope).** It replaces the
  narrower "Editor v1" sentence of [ADR-0054](0054-scope-of-1-0.md).
- **A test match runs a scratch copy**, so no save is needed, and the editor's Menu tab has no Resize. This replaces what
  [ADR-0051](0051-screen-contract-and-match-launcher.md) says about Quick play and the Menu tab's buttons.

## Alternatives considered
- A paused `World` edited in place: needs functions in `sim` that a match must never call, and cannot be saved.
- The renderer reading the document alone: houses, units and panels would need a second drawing and model path.
- The code inside `game`: as a module, the document, brush and check code stay free of GL and UI by the build, and the
  tests need no window.
- Unaltered layers re-applied at load: the editor would show something other than the file.
- Inverse commands (lossy), full snapshots (hundreds of MB at 1024), chunk copy-on-write (more bookkeeping).

## Consequences
- The document, not the simulation, is what gets saved, and the simulation stays free of editing code.
- Removing, moving or undoing an entity rebuilds the display world; its cost is measured before more code is spent on it.
- The generator returns a `content::MapDocument` and needs `content` only.
