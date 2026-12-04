# Session 150: minimap M1-M6, M2b, M7 and M8 next

Slices M1-M6 of the [minimap](../design/minimap.md) are merged on `main`: dynamic image path, frame and terrain,
view rectangle with left click and drag, light and fog, object layers, right click. Each was built and passed the
quick suite on its branch; nothing was run in game by the agents.

**Decisions this session.** Image size follows the UI raster factor (176, or 352 above UI scale 100); the wheel over
the minimap zooms around the view centre; water for minimap light is a per-kind flag; the minimap computes fog
vertex levels itself at each rebuild. Owner: animal layer off by default, sharp per-tile pixels instead of bilinear
(M2b), camera bound to the minimap frame (M8); all in [#66](../design/deviations.md#d66). Woodcutters cutting point
went to the backlog; Town Hall has no rally point, as in the main view.

**Sources.** Code maps [m3-m4](../design/minimap-recon/m3-m4-map.md) and [m5-m7](../design/minimap-recon/m5-m7-map.md)
(M7 parts: settings bool, options checkbox, `wholeMap` split from "no fog", transparent bands need alpha 0 and blending
checked). For M2b check whether remembered terrain keeps the tile look; for M8 check what the main view draws beyond
the map edge.

**Next steps.** One mapping slice for M2b, M7, M8, then the three in sequence (they share `minimap.cpp` and
`match_screen.cpp`), plus fixes from the owner's checks of M5 and M6. The owner expects the minimap finished next
session. Then mission events E1-E3 and the ADR-0030 review as in the [roadmap](../roadmap.md).
