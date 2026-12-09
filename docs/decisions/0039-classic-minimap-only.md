# ADR-0039: Only the classic minimap

- **Status:** Accepted
- **Date:** 2026-12-09
- **Supersedes in part:** [ADR-0037](0037-dynamic-view.md): the dynamic view (the camera area and the minimap frame
  derived from the revealed terrain, and its match rule). [ADR-0038](0038-camera-area-is-minimap-frame.md): the
  derived rectangle. What both keep is listed under Decision.
- **Decided by:** the owner; [#66](../design/deviations.md#d66) is withdrawn

## Context
The dynamic view added complexity and produced repeated camera bugs. The original game, and Remake with it, shows the
whole map on the minimap and lets the camera roam over all of it.

## Decision
The dynamic view is removed, together with the "classic minimap" option. The camera area and the minimap frame are the
whole map, for every player and every match, with no setting. The match request and the save carry no such rule; a
`minimapClassic` key in an old settings file is ignored.

Kept from ADR-0037 and ADR-0038:
- The camera area equals the minimap frame: one rectangle, widened to the map's aspect.
- The boundary blocks view edges and never pushes them. An edge already outside it stays and may only move inward.
- The zoom-out floor counts the part of the view already outside the bound, now with the whole map as the area.
- Pan, drag, edge scroll, wheel and a minimap click all go through this one edge rule; the white view rectangle on the
  minimap is read-only.

## Alternatives considered
- Keep the dynamic view as an option → two camera modes to maintain and test, and the bugs stay.
- Keep the dynamic view and fix its bugs → the owner prefers the original behaviour to the added feature.

## Consequences
The explored area no longer affects the camera or the minimap frame; the 8-tile margin data and the match-rule plumbing
are removed with the code. A non-square map still shows wood bands beside the minimap image. Behaviour matches
Remake, so #66 is no longer a deviation.
