# Design note: economy G2, build UI and render

Status: input to ADR-0018; review applied.

Stage G2 of phase 3 ([roadmap](../roadmap.md)): the player-facing side of construction. This note specifies the Build
tab, cursor modes and input, plan and site markers, construction rendering and the house panel pages. The simulation
side (plans, sites, builders, supply, repair) is in [economy-g2-construction.md](economy-g2-construction.md); this note
uses its commands `PlaceHousePlan`, `RemoveHousePlan`, `AddFieldPlan`, `RemoveFieldPlan`, `DemolishHouse`, `SetRepair`
and the read queries of its query element P13 (house markers, field-plan validity, `planAt`, `houseAt`). The UI shows
only what these queries return and holds no placement rule of its own.

Sources: [gui-build-menu.md](../research/kam-remake/gui-build-menu.md) (menu report, §1-§4),
[construction-render.md](../research/kam-remake/construction-render.md) (render report, §1-§4),
[sprites-houses.md](../research/kam-remake/sprites-houses.md) (icon table, lines 75-115),
[g2-code-map.md](../archive/recon/economy-recon/g2-code-map.md) ("UI, render, game", "Data and mission"),
[session notes](../archive/sessions/2026-11/2026-11-05-economy-g2-research.md) (owner decision 4). Behaviour reference is Remake
r16397; its internals are not adopted. Type: Observable = visible to the player, Internal = our choice.

## 1. Build tab

Panel at the side-panel content origin, size as the other tab pages (menu report §1; geometry in
`panel_layout.hpp`). Coordinates are relative to the page. GUI.rxx sprites.

| # | Element | Design | Type |
|---|---|---|---|
| B1 | Title label | Centred, outline font, at 0,10; text of the selected mode or house: erase 127, road 129, field 131, wine 133, else house name | Observable |
| B2 | Selected image | At 0,40, a 32x32 box with the sprite at native size, centred; sprite 335 on open, then the mode sprite or house icon | Observable |
| B3 | Cost line | Wood icon 353 at 67,40 with number at 97,50; stone icon 352 at 122,40 with number at 152,50 (icons in 32x32 boxes, sprite at native size, centred; the 20x20 boxes are the number labels, outline font, left aligned). Zero shows `-`. Erase `- / -`, road `- / 1`, field `- / -`, wine `1 / -`, house `woodCost / stoneCost` from houses.dat | Observable |
| B4 | Mode buttons | 33x33 at y 80: road 335 at x 0, field 337 at x 37, wine 336 at x 74, erase 340 at x 148 (gap 111..147 empty). Flat buttons (TKMButtonFlat: dark bevel, centred icon, white 0x40 veil on hover, 1 px white outline when pressed, no press shift); clicking the pressed one keeps it | Observable |
| B5 | House grid | 5 columns x 6 rows, 28 entries, last row 3. Button `i` (0-based): x = (i mod 5) x 37, y = 120 + (i div 5) x 37, 33x33. Icon = `guiIcon` from `houses.json` (301..329) | Observable |
| B6 | House order | Row 1 School, Inn, Quarry, Woodcutters, Sawmill; row 2 Farm, Mill, Bakery, Swine farm, Butchers; row 3 Vineyard, Gold mine, Coal mine, Metallurgists, Weapon workshop; row 4 Tannery, Armor workshop, Stables, Iron mine, Iron smithy; row 5 Weapon smithy, Armor smithy, Barracks, Store, Watch tower; row 6 Fishermans, Market, Town hall. The order is a UI list (data file, path and format set in the mapping slice), not the `houses.json` order; the siege workshop has no entry | Observable |
| B7 | Locked house | If the sim says the house cannot be built (not yet unlocked, or blocked by the mission): icon sprite 41, click ignored, hint 156. "Not yet unlocked" and "blocked" look the same. Material stock is never checked. Re-evaluated every frame while the tab is shown | Observable |
| B8 | Hints | Modes: road 130, field 132, wine 134, erase 128 (the erase hint also carries the Shift+Ctrl note), each with a hotkey suffix. Available house: house name plus text 313 "Hold Shift to place several houses". Tab title text 107. The suffix format and the source of the key name are not in the research; item for the mapping slice | Observable |
| B9 | State | `GameInput` keeps `m_tab`, the build mode and the house type; `PanelUi` shows the page from it | Internal |
| B10 | Panel class | New `ui::BuildPanel` beside `ui::house_panel`: a model of buttons, labels and the cost line, drawn by `game`. The Build page is added to the existing four-tab switch | Internal |
| B11 | Back button | Replaces the four tab buttons while the page is open: GUI 443 at 9,4, 42x36, hint 106; the title label sits beside it. Leaving shows the four tabs with no page ([gui-gameplay-layout.md](../research/kam-remake/gui-gameplay-layout.md)). Page origin (9,44), 180 x 332 as in the menu report; `kPanelWidth` in `panel_layout.hpp` is 224, reconcile in the mapping slice | Observable |

## 2. Cursor modes and input

| # | Element | Design | Type |
|---|---|---|---|
| M1 | Modes | None, Road, Field, Wine, House(type), Erase, held in `GameInput`. Placement mode takes the left click before selection and march | Internal |
| M2 | Open the tab | Selects road mode | Observable |
| M3 | Hotkeys | Q road, W field, E wine, R erase. A hotkey opens the tab if hidden, then selects the mode. Defaults only now; rebinding comes with the settings stage | Observable |
| M4 | Leave | Esc, the Back button (B11) and right click leave the tab and reset the mode to none; the sent-tile set of M6 is cleared too. Right click also gives the normal order (owner decision 4, as in Remake). G2 has no state with the Build button disabled (tactic maps, cinematics), so no input is ignored for that reason | Observable |
| M5 | After a house | Placing a house returns to road mode; with Shift held the house stays selected for repeats. Remake's house mode after the first storehouse is dropped (G2 has no such start) | Observable |
| M6 | Road/field/wine drag | The first tile decides: add mode if the tile can take a plan, erase mode if it holds our plan of the same type, otherwise stays add so a later tile can start. One command (`AddFieldPlan` or `RemoveFieldPlan`) per newly entered tile. A per-drag set of tiles already sent prevents repeats; the set is cleared on mouse up and on mode reset. A tile rejected once is not retried while the drag continues. The mode stays after the drag | Internal (rules Observable) |
| M7 | No prediction | Remake's local fake plan is a multiplayer lag hider and is not needed in single player. Marked as a later multiplayer hook | Internal |
| M8 | House click | On mouse up, if the sim query says the footprint is valid, send `PlaceHousePlan`; otherwise play cantPlace. The command carries the house anchor as the sim's `House` uses it; the UI converts the cursor tile to the anchor with one footprint helper from the data module, shared with markers (W1), ropes (W3) and the tablet (W4) | Observable |
| M9 | Erase | Acts on mouse up, only if no drag removed anything. Check order on the cursor tile: (1) house, finished or site: select it and open the house panel in confirmation mode (H4); Ctrl+Shift click sends `DemolishHouse` at once; (2) house plan, any footprint cell: `RemoveHousePlan`; (3) field plan: `RemoveFieldPlan`; (4) nothing: no action, cantPlace. An erase drag removes plans only, tile by tile, never houses | Observable |
| M10 | Finished roads, fields | Cannot be erased in G2 (sim P14, plan removal only; the menu report did not trace this in Remake) | Observable |
| M11 | Fog | No fog check in the UI. The "revealed" rule is one hook inside the sim placement query (always true until phase 4); the UI shows what the query returns | Observable |
| M12 | OS cursor | Stays the arrow in all build modes; the mode shows only as the world overlay (W1, W2) | Observable |
| M13 | Sounds | Hooks only, implemented in phase 5: placeMarker (plan placed), cantPlace (rejected or fogged), click (plan removed, erase opens the panel). Triggered by the sim events `PlanPlaced`, `PlanRejected`, `PlanRemoved`, filtered to the local hand | Observable |
| M14 | Replay and spectator | Build modes are ignored (Remake allows a test build that discards commands; same effect) | Observable |

## 3. World markers and plans

| # | Element | Design | Type |
|---|---|---|---|
| W1 | House cursor overlay | No ghost house sprite. Per footprint cell from the sim marker query: cyan wire quad (colour `$FFFFFF00` as RGBA bytes, so cyan) for OK cells; GUI 481 on the entrance cell; GUI 479 (red X) for blocked cells; 480 for blocked gold or iron mine cells; 482 for a blocked entrance. The query also marks neighbours that carry a lock or a plan with 479 | Observable |
| W2 | Tile cursor overlay | Road, field, wine: cyan wire quad on the cursor tile when a plan can be added (or removed, in drag erase mode: 479 there). Erase: cyan quad if the tile holds a field plan, house plan or house, else 479. Validity and contents come from the P13 queries (field-plan validity, `planAt`, `houseAt`) | Observable |
| W3 | House plan rope | GUI 105 on N and S edges, GUI 117 on E and W edges, on every boundary edge of the build area; part of the terrain overlay pass, over fog. Edges are derived from the 4x4 footprint | Observable |
| W4 | House plan tablet | GUI sprite `guiIcon - 50` (251..279) at the entrance tile plus (1, 1) (Remake's 1-based plan position, no -1), offsets -0.25 tile x and -0.55 tile y, as a regular sprite sorted with objects. Plans, tablets and fences (W3-W5, W7, W9) are drawn from a draw list that `game` builds each frame from the sim's plan pools and tile locks, culled to the viewport; no new texture, no per-tile scan of the map | Observable |
| W5 | Field plan quads | Two quads per tile: road GUI 105, corn 107, wine 108; over fog | Observable |
| W6 | Plan visibility | Plans (W3-W5) are drawn for the owner: single player the local hand; replay and spectator draw the plans of all hands or of the followed hand; allies later with multiplayer | Observable |
| W7 | Site fences | Wood fence on the outer edge of the Fenced/Digged region: GUI 463 on N and S edges, 467 on E and W edges; edges between two fenced or dug tiles are omitted, so the fence outlines the region. Visible to everyone who sees the tile (normal fog rule), from the moment the site exists (the whole footprint starts Fenced) | Observable |
| W8 | Fence end | The fence vanishes when the tile lock becomes House (the first stone hit in the sim note, which is the wood-to-stone switch of the render report). Inferred from the original code; owner check in game (section 7) | Observable |
| W9 | Built field fences | Corn 461 (N/S) and 465 (E/W), wine 462 and 466, only on edges towards non-field tiles; visible to everyone who sees the tile. Inferred; owner check in game, including whether mission fields already draw them (section 7) | Observable |
| W10 | Layer order | Terrain, then fences, then plans (rope, quads), then sprites with tablets and houses. Fences and plans follow the overlays layer switch | Internal |

## 4. Construction render

Reports: render report §3-§4; sprite ids from `sprites-houses.md`.

| # | Element | Design | Type |
|---|---|---|---|
| C1 | Progress units | 5 per hammer hit, 50 per ware. Wood phase until `progress = woodCost x 50`, stone phase for `stoneCost x 50` more | Observable |
| C2 | Steps | `woodStep = progress / 50 / woodCost`; `stoneStep = (progress / 50 - woodCost) / stoneCost`. Wood phase draws (wood, 0), stone phase (1, stoneStep); the flip happens at `progress == woodCost x 50` (the sim's fence end is `progress > woodCost x 50`). A pure function, tested | Observable |
| C3 | Sprites | Wood body `woodPic + 1`, stone body `stonePic + 1` over it (rxHouses). Fully built (both steps 1): the normal house drawing; the snow variant only then. Shadows of a site: unresearched, owner check in game | Observable |
| C4 | Reveal | Per pixel by the body mask already imported (R8; the field `teamMask` is renamed `mask` in code, with a comment on both meanings): pixel visible when `mask / 255 > 1 - step`. Draw order wood body, then stone body over it, is enough; no cross-sprite shader, no stencil. Bodies drawn with team 0 never sample it as team colour. The mask slice lists which houses have body ids above 400 (the array is shared with team colour) and handles them | Internal (look Observable) |
| C5 | Progress 0 | No house sprite; supply sprites are still drawn | Observable |
| C6 | Supply sprites | Delivered, unused wares: wood `260 + n - 1`, stone `267 + n - 1` (rxHouses, `n` = count) at the per-house `buildSupply` offsets from houses.dat (px / 40, minus terrain height). Drawn from the start | Observable |
| C7 | Absent until Done | No flag, work animation, smoke or ware stacks while under construction | Observable |
| C8 | Selection outline | A selected site gets the same house outline as a finished one | Observable |
| C9 | Fog | A site is skipped where the tile is below minimum revelation, as other houses | Observable |
| C10 | Draw data | `HouseDrawItem` gains build state, wood and stone steps and the two supply counts. Sites are added in `addHouses` (`unit_sprites.cpp`) with the fog filter; `collectHouses` adds the construction layers | Internal |
| C11 | Builder animations | Dig uses `Work1` (4 passes of 11 frames); hammer uses `Work` facing the house from the direction of the hit spot (sim note). Frame counts and ids come from units.dat in the mapping slice; the owner checks the look in game | Observable |

## 5. House panel

| # | Element | Design | Type |
|---|---|---|---|
| H1 | Site page | Common header (name, logo `guiIcon`, health bar, worker image if the house takes a worker). Label 141 "House under construction" at 0,110. Wood icon 655 (40x40 at 40,170) and stone icon 654 (at 100,170) with the text "delivered / cost" under each at 60,210 and 120,210. Label 143 is wrapped, grey font, centred, 180 wide. No buttons | Observable |
| H2 | Delivered counts | Wood: full cost once the stone phase started, otherwise supplied wood + `ceil(progress / 50)`; stone: 0 in the wood phase until supplied, then supplied stone + `ceil(progress / 50) - woodCost`. Counts include delivered material not yet built in. Pure function with C6, tested | Observable |
| H3 | Repair toggle | Finished house only: 30x30 at 30,42, sprite 39 when repair is on, 40 when off, hint 155; sends `SetRepair` | Observable |
| H4 | Demolish confirmation | Opened from Erase (M9). Label 143 at 0,130; Destroy button (text 142, hint 144) at 0,185 and Cancel (text 135) at 0,220, each 180x30 text-only. Destroy sends `DemolishHouse` and deselects, Cancel closes; both return to the Build tab, and Shift held on click re-enters erase mode. Header and worker image stay, the rest is hidden | Observable |
| H5 | Site during Fenced | A site that already exists as a house takes the same confirmation as a finished house. A plan with no house yet is erased at once, without a page | Observable |

## 6. Tests

No pixel tests before the owner accepts the look. Critical, on real data (`KR_KAM_REMAKE_DIR`): for the wood and
stone body sprites (`Pic + 1`) of all 29 houses, the distinct mask values are at most `Steps` (`WoodPicSteps`,
`StonePicSteps`) and each equals `255 - round(v / Steps x 255)`; this catches team-colour contamination (parser and
data format). If the tablet is stored as a rule rather than a field, `guiIcon - 50` against `houses.json` for all 29
houses. Pure-function tests for C2 and H2 with numbers from the render and menu reports. The rest (cursor modes,
rendering, panel) is checked by the owner in game; placement and erase commands, and the consistency of the marker
query with `PlaceHousePlan`, are tested as scenarios in the sim note.

## 7. Open

Owner checks in game:
- Reveal direction per house (foundation first); dump one mask (for example the sawmill) to PNG during implementation.
- Fence vanishing at the House lock (W8) and fences of built and mission fields (W9; check `mission_terrain.cpp` and
  `tile_overlays.cpp` first): inferred rules, still open.
- Shadows of a site during construction (C3), unresearched.

Open for the fog of war (no fog pass exists yet): W3 and W5 say plans draw over fog, but the original's code order
draws fences and plans before the fog pass, so fog darkens them ([plan-markup-geometry.md](../research/kam-remake/plan-markup-geometry.md)).
Settle it when fog rendering lands. C8 has nothing to match yet: no house selection outline exists in the renderer.
- Builder dig and hammer look (C11).

Mapping slice: hotkey suffix format of the hints (B8), `kPanelWidth` against the 180 px page (B11), builder frames (C11).

Allied plan visibility only matters for multiplayer.
