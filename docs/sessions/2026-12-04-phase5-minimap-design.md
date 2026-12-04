# Session 149: minimap design, M1 next

The minimap is designed, reviewed and accepted as [ADR-0032](../decisions/0032-minimap.md). The
[design note](../design/minimap.md) holds the rules and the slice list M1-M7; the next session implements from M1.

**Sources for the mapping slices.** [Code map](../design/minimap-recon/code-map.md) at `0ca8462` (UI draw list, panel
layout and input, render texture precedents, fog and seen-view APIs, camera). Two spots it did not verify: the house
footprint accessor in `data/house_types.hpp` and `GameUi::draw` (`game_ui.cpp:191-206`).
[Research](../research/kam-remake/minimap.md) has Remake's view rectangle, input, colour and light formula, animal
colours and panel surroundings.

**Owner decisions this session.** Margin and minimum frame are data values (start 4 tiles and 32×32), tuned in game;
the frame grows in one step only when the explored area leaves it and never shrinks; a press on a band clamps to the
frame; unit dots as in Remake first. Recorded in [#66](../design/deviations.md#d66).

**Next steps.** Mapping slice, then M1 (dynamic image path) and M2 (frame and terrain), so the owner sees the minimap
early; M3 (view rectangle and click) before light and objects. Then mission events E1-E3 and the ADR-0030 review (item
5 of the [older handover](2026-12-03-phase5-fog-s7-s9.md)). Small follow-ups from the
[previous note](2026-12-04-phase5-fog-close-minimap-next.md) are still open.
