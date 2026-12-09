# ADR-0038: The camera area is the minimap frame

- **Status:** Accepted; superseded in part by [ADR-0039](0039-classic-minimap-only.md) (the dynamic view is removed)
- **Date:** 2026-12-09
- **Supersedes in part:** [ADR-0037](0037-dynamic-view.md): the camera area having no aspect of its own and being
  separate from the minimap frame. The rest of ADR-0037 (match rule, edge rule, zoom, read-only view rectangle)
  stands.
- **Decided by:** the owner; see [#66](../design/deviations.md#d66)

## Context
ADR-0037 gave the camera an aspect-free area and drew the minimap on that area widened to the map's aspect. The
widening added a strip to the minimap that the camera could never reach.

## Decision
With dynamic view on, one rectangle serves as both the camera area and the minimap frame: map ∩ (the hand's explored
bounding box + 8 tiles on each side), at least the view at default zoom for the current window, widened to the whole
map's aspect, in whole tiles, kept inside the map, and never shrinking. The camera's edge rule and its zoom-out (until
both axes are covered) use this rectangle, and so does the minimap. The minimap widget stays square, so a non-square map
still shows wood bands beside the frame; only a square map has none. Everything else in ADR-0037 is unchanged.

## Alternatives considered
- Keep the two rectangles (ADR-0037) → the minimap shows ground the camera cannot reach.
- Shrink the minimap to the aspect-free area → its drawn area would not have the map's aspect.

## Consequences
Along one axis the camera may go further than 8 tiles past the explored box; the owner accepts this. The camera area
is still not saved and is recomputed on load.
