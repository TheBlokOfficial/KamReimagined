# ADR-0037: Dynamic view: camera area and minimap frame

- **Status:** Accepted; superseded in part by [ADR-0038](0038-camera-area-is-minimap-frame.md) (the camera area is the
  minimap frame, with the map's aspect). Superseded in part by [ADR-0039](0039-classic-minimap-only.md) (the dynamic
  view is removed)
- **Date:** 2026-12-09
- **Supersedes in part:** [ADR-0032](0032-minimap.md): the camera bound, the minimap frame rule and the classic-minimap
  player setting. The rest of ADR-0032 (CPU image, colours, objects, input) stands.
- **Decided by:** the owner, after a gap analysis of the camera and minimap behaviour; see
  [#66](../design/deviations.md#d66)

## Context
ADR-0032 bound the camera to a frame widened to the map aspect and let that bound grow to hold the view, so the "area"
moved to follow the camera, and classic mode was a per-player setting. The owner wants one fixed rule for where the
camera may go, independent of the camera's own position, and the mode shared by all players of a match.

## Decision
"Dynamic view" is a match rule, set with the match like dynamic fog and restored on load. It replaces the classic
minimap setting. Off, the camera area and the minimap frame are the whole map. A spectator or a hand >= `kMaxPlayers`
always gets the whole map. Command-line and scenario matches run with it on; they have no option for it.

With it on:
- **Camera area** = map ∩ (the hand's explored bounding box + 8 tiles on each side; the margin is in a data file). Its
  minimum is the view at default zoom for the current window, clipped to the map, and nothing else. It only grows:
  exploring or a larger window enlarges it, nothing shrinks it. It has no aspect of its own. It is not saved; on load
  it is recomputed from the explored state and the window.
- **Edges.** Each of the four view edges is blocked at the area boundary and is never pushed or re-centred. An edge
  already outside the area (a start or loaded camera) stays and may only move inward; a smaller window never moves it.
  Pan, drag, edge scroll, wheel and a minimap click all go through this one rule. Exploring never moves or zooms the
  camera.
- **Zoom.** The wheel zooms anchored at the pointer (keys at the view centre), then the edge rule is applied. A
  zoom-out keeps edges resting on the boundary and grows the view toward the free side; it stops when both axes rest
  on the boundary, or at the zoom range limits.
- **Minimap frame** = the camera area widened to the whole map's aspect, whole tiles, inside the map, never shrinking.
  The drawn area has the map's aspect; the bands beside it show the wood panel background. The white view rectangle is
  read-only and clipped to the drawn area; a click places the camera by the edge rule.

## Alternatives considered
- Keep the bound that grows to hold the view (ADR-0032) → the area depends on where the camera is, so the owner cannot
  state where the camera may go.
- Save the camera area → it depends on the window size, so it is not stable across resolutions; recomputing from the
  explored plane is exact.
- Snap a camera that is outside the area back in → surprising on load and on window shrink; blocking only outward
  movement is enough.

## Consequences
The classic-minimap gameplay setting and its options entry go away; the match request and the save carry the rule. The
minimum-size value of ADR-0032 no longer applies to the camera; whether its data field stays is decided in the code.
