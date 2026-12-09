# Session 174 handover: stabilisation fixes, continued

Goal set by the owner: a stable game with no known bugs before phases 7-12. P0, P1, P2, P4, P5, P7, P8, P9 and the
common part of P3 (H-C1, H-C2) are merged; the queue in `docs/status.md` continues with P3 F1/F3/F4, P6, P10a-c, P2b
(needs mapping) and K1.

**Start with.** A full quick suite on `main` with `KR_KAM_REMAKE_DIR` set to `D:\Gry\KaM Remake Beta r16397`: each
branch passed alone, but P5b, P3a and P7 were merged on top of each other without a combined run. Then update
`docs/decisions/0032-minimap.md` (it may still describe black bands and a camera bound by its centre; now the frame
keeps the map's aspect, bands are transparent and the view edges follow Remake's zbFull applied to the frame).

**Owner decisions taken.** Minimap frame in the whole map's aspect, transparent bands with the panel wood, never
changing during play; camera as Remake's zbFull applied to the frame. Stone mining: revealed ground matches the
surroundings, a stopgap for Remake maps (#78); own maps get multi-layer terrain (#42). Menu map preview as in Remake
now; own maps later carry a thumbnail image (#77). Chart legend toggle and hover (P2b) follow Remake by default.

**Open decisions.** P7 (b): the imported editor terrain types disagree with the tiles on 36 % of tiles across all 414
r16397 maps (in 203 maps the types from SnowOnGrass up are stored one too low, stone as DeepSnow). Recommend taking the
types from the tiles at import (ADR-0004); ask the owner, then queue it.

**Not checked in game yet** (owner): P0 settings scroll and minimap widget, P1 woodcutter hut, P2 chart, memo and inn
eaters, P3 barracks and common buttons with the logo click, P4 house messages (v6 saves are now incompatible), P5 UI
scale (first confirm the game starts at 1.5: the shader has no test), P7 stone edges, P8 fullscreen transitions (the
research note `docs/recon/fullscreen-recon/` stays until checked; plan B is in it), P9 minimap frame and camera; also
B-063, B-064 and B-075 from session 173. Unaudited scope: everything from `35e12fc3` to `main`.

Resume phrase: `stabilizacja`
