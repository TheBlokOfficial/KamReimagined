# Editor left panel: layout variants

Design note, 2026-12-22. Proposal for the owner's choice (slice C4 of [editor.md](editor.md#slices)). Behaviour of
the panel stays as [editor.md](editor.md#panel) says; this note changes only the composition.

## Functions

Frequency: H many times a minute, M many times a session, L a few times a map. "Live" means needed while a tool is
active, so it never sits on a page that replaces the tool.

| Function | Kind | Freq. | Live | Where |
|---|---|:---:|:---:|---|
| Undo, redo | action | H | yes | fixed |
| Active player (keys 1-8) | state + option | H | yes | fixed |
| Layers box (L; five layers: passability, areas, steepness, mine sites, grid) | toggle action | M | yes | fixed; box over the map |
| Problem count; opens the list (F3) | readout + action | M | yes | fixed |
| Try (Ctrl+T) | action | M | from any page | fixed (new here; also stays on Menu) |
| Save (Ctrl+S), save as, new, open, settings, close | actions | L | no | Menu page |
| Map name, unsaved mark | readout | M | yes | fixed, if room |
| Terrain, Town, Players, Menu; later Generator | pages | M | - | tab strip |
| Kind, Height, Deposit, Tree, Object | tools | H | - | Terrain page |
| Size, shape; slope, speed, mode, level; density | options | H | yes | tool's page |
| Kind swatches (24), deposit kinds, objects | content | H | yes | tool's page |
| Deposit and tree counts near the start | readout | M | yes | tool's page |
| Houses / Units | sub-page | M | - | Town page |
| Road, field, vineyard, erase, 28 houses (Q W E R) | content | H | yes | Houses |
| Citizens, warriors, animals; count, columns; erase | content, options | M | yes | Units |
| Used, human, AI, team, colour, start | options | L | no | Players page |
| Full counters and warnings of a player | readout | M | no | Players page |
| Validation list; selected house or group | pages without a tab | M | no | replace the page |
| Pointer tile and height | readout | H | yes | over the map (unchanged) |

## What is wrong with the looks

- **Chosen reads as highlighted.** A pressed stone button only inverts a 2 to 3 px chamfer and moves texture and icon
  by 1 px (`widgets.cpp:941-1003`); the face does not darken, and the 2 px white frame over it is what the eye sees.
  Remake presses a stone button only while the mouse is held on it (`KM_ControlsBase.pas:728-731`); it never leaves a
  match tab pressed, it hides the tabs and shows Back (`KM_InterfaceGamePlay.pas:595-596,1350`). Its lasting "chosen"
  is on flat buttons: a sunken bevel with a 1 px white outline (`KM_ControlsBase.pas:794-809`).
- **Flat.** Everything sits on one stone; nothing is sunken except the player row.
- **Two tab bars.** Actions and tabs share style, size and grid (`side_column.cpp:21-32`).
- **The size control** is a bare track with no caption, its thumb (value 2 of 0..16) near the left end, so it reads as
  a small button (screenshot `a1-page-pol-1920x1080.png`; `widgets.cpp:1131-1160`).

## Depth

Two original means carry depth, and each has one meaning. Plain stone (404) is the ground level.

| Means | Looks | Means to the player | Source |
|---|---|---|---|
| Raised: stone button | stone 402, chamfer lit from the top left | press and something happens | `widgets.cpp:941-1022` |
| Sunken: bevel | black 40 % fill, dark top and left, light bottom and right | a place that holds choices or shows state | `widgets.cpp:60-84` |

Not used: drop shadows (Remake has `WriteShadow`, `KM_RenderUI.pas:993`; our widgets do not draw it and no control of
Remake's calls it) and the minimap's frame, which is painted into background 407 and cannot be placed elsewhere.

## Hierarchy

| Role | Style | Size | Level, background | Chosen |
|---|---|---|---|---|
| Page (tab) | stone | 36 high, wide, touching | raised, over a sunken page field | **no button**: the field opens up into the tab |
| Action (fires once) | stone | 26 x 26, square, pairs | raised, bare stone, off the tab grid | Layers only: sunken + white outline |
| Tool | stone | 32 x 32, step 37 | raised, inside the page field | **turns into a flat button**: sunken + white outline |
| Option | flat icon, track bar, text row | 24 x 24; 20 high | sunken cell | white outline |
| Content (kind, house, unit) | flat button | 32 x 32 grid | sunken cells in a sunken field | outline (swatch: 2 px frame) |
| Sub-page (Houses / Units) | flat, text | 89 x 20 | sunken | white outline |
| Player | colour square with number | 21 x 21, step 23 | own sunken block | 2 px white frame |
| Action in words | game button | 180 x 30 | raised | - |
| Readout | text only | 16 high | none | - |

State looks:

| Style | Normal | Hover | Held (pressed) | Chosen | Disabled |
|---|---|---|---|---|---|
| Stone action, tool | stone, lit top left | white 15 % | chamfer inverted, icon +1,+1 | tool: flat `down`; Layers: the same | black 50 % |
| Tab | stone | white 15 % | as above | bevel fill, edges left, top, right, no line to the field, white icon, no frame | - |
| Flat | bevel, icon or Grey caption | white 25 % inset 1 | same as hover | 1 px white outline | none today, none needed here |
| Player square | bevel, colour inset 1, Grey number | white 25 % | - | 2 px white frame outside | unused slot: black 60 %, number `#808080` |
| Track bar | caption Metal, bevel channel, thumb 132 | - | - | - | grey `#888888` |

New drawing code: the player square and the joined tab. A chosen tool needs none (`Control::flat` and `down`).
Unused slots are clickable only on the Players page. A count on a button (layers on, problems) is Mini white in its
bottom right corner.

Grid: gaps 2 (inside a group), 6 (rows of one block, `panel_kit.hpp:30`), 12 or more (between blocks). Content is
x 9..189 (180, `panel_kit.hpp:17`); fields and player squares use 5..193 and 8..190. Right of 194 is the stone's
ornament. **Buttons for functions that do not exist yet are not shown**; their place stays empty. Greyed is kept for
real state (nothing to undo).

Precedent in Remake's editor: 27 player squares of 21 px, step 23, chosen outlined
(`KM_InterfaceMapEditor.pas:197-199,242-247`, `KM_ControlsBase.pas:827-844`), a small column of 28 px buttons beside
the minimap (`:200-205,254-284`; flat there), smaller sub-tabs under the tabs (`KM_InterfaceGame.pas:191-197`).

## Sprites

GUI numbers (`UiTree::gui`). Background as in a match: 407 at (0,0), 554 at (0,200), 404 tiled below
(`panel_backdrop.hpp:20-32`).

| Use | Sprite | Use | Sprite |
|---|---|---|---|
| Tabs: Terrain, Town, Players, Menu | 381, 439, 392, 442 | Undo, Redo | 23, 24 |
| Layers, Problems | 382, 54 | Try | 585 (*) |
| Kind, Tree | 383, 666 | Height, Object | 388, 385 (*) |
| Deposit | 352, the stone ware (*) | Circle, Square | 592, 593 |
| Road, Field, Vineyard, Erase | 335, 337, 336, 340 | Houses, Units (C only) | 391, 141 (*) |
| Track thumb | 132 | Button stone | 402 |

(*) Not yet seen in our UI: check the picture and its size (23, 24, 382, 54 too at 26 x 26). 383, 388, 385 are
Remake's terrain sub-tabs (`KM_GUIMapEdTerrain.pas:18,69`), 391 and 141 its town sub-tabs (`KM_GUIMapEdTown.pas:67`);
585 is listed as replay "resume" in [gui-gameplay-layout.md](../research/kam-remake/gui-gameplay-layout.md).
Kind swatches are tileset sprite `baseTiles[kind].tileId + 1` (`game_ui.cpp:240-248`).

**For pictures.** The project has no PNG export. Sprites are in the importer's packs
`build/<config>/src/app/data/packs/sprites/{gui,tileset}.krpk` (e.g. `build/debug/...`), written from `GUI_a.rxx` and
`Tileset.rxx` of the Remake install (`tools/asset_import/src/pack_import.cpp:326-355`); fonts are in `fonts.krpk`. The
`.rxx` layout (one zlib stream, RGBA per sprite, numbered from 1) is at `src/data/include/kr/data/rxx_file.hpp:18-21`,
so a throwaway script outside the repository can extract them. Extracted graphics are never committed. Stone on a
button is the texel window at half its page position (`widgets.cpp:947-973`).

## Page bodies

y is relative to a page origin P, x is absolute. Each variant gives P. The tool row holds five tools.

| Page | Element | x | P+y | w x h | Style; font |
|---|---|---|---|---|---|
| Terrain | title "Terrain editing" | 9 | 20 | 180x16 | Outline, centred |
| | Kind, Height, Deposit, Tree, Object | 9, 46, 83, 120, 157 | 42 | 32x32 | stone; 383, 388, 352, 666, 385 |
| Kind | "Brush size" + track 0..16, thumb 28 wide | 9 | 80 | 124x40 | captioned track bar, Metal |
| | circle, square | 139, 165 | 100 | 24x24 | flat 592, 593 |
| | swatches, rows of 3, 5, 4, 4, 5, 3 | 13 + 35c | 126 + 34r | 32x32 | flat, tile picture |
| | chosen kind's name | 9 | 332 | 180x16 | Grey, centred |
| Height | size track; circle, square | 9; 139, 165 | 80; 100 | 124x40; 24x24 | as Kind |
| | slope track; speed track | 9 | 126; 170 | 180x40 | captioned, Metal |
| | Raise/lower, Flatten, Smooth, Constant | 9 | 216, 236, 256, 276 | 180x20 | flat; Grey |
| | level track (greyed unless Constant) | 9 | 298 | 180x40 | captioned |
| Town, Houses | switch Houses, Units | 9, 100 | 0 | 89x20 | flat; Grey |
| | chosen name (`BuildPanel` title) | 9 | 20 | 180x16 | Outline |
| | chosen icon; wood icon, count; stone icon, count | 9; 76, 106; 131, 161 | 42 (counts 52) | 32x32; 20x20 | `build_panel.cpp:17-21` |
| | Road, Field, Vineyard, Erase | 9, 46, 83, 157 | 80 | 32x32 | flat 335, 337, 336, 340 |
| | 28 houses, 5 columns | 9 + 37c | 120 + 36r | 32x32 | flat, house icons |
| Players | title "Player 2" | 9 | 20 | 180x16 | Outline |
| | Slot used, Human, AI | 9 | 42, 64, 86 | 180x20 | checkbox; Metal |
| | "Team"; -, 1, 2, 3, 4 | 9; 61 + 26i | 110 | 48x20; 24x20 | Metal; flat text |
| | 16 colours, 2 rows of 8 | 8 + 23c | 136 + 23r | 21x21 | player square, no number |
| | Set start "(34, 71)" | 9 | 186 | 180x30 | game button |
| | "Near the start" | 9 | 220 | 180x16 | Outline |
| | stone, coal, iron, gold, fish, trees, ground, iron mines, gold mines, unreached ore | 9, 99 | 236 + 16r | 90x16 | Grey, "name 12" |
| | first warning, or "2 warnings" | 9 | 316 | 180x16 | Grey, orange |

The 16 colours and 4 teams are assumptions for slice B3. Menu, the validation list and the selected house or group
keep their own layout from P+20. The Houses / Units switch in the 20 px above the title leaves `BuildPanel` unchanged,
which answers the TODO in [editor.md](editor.md#the-floating-box). Units is not laid out here: Remake's needs about
390 px (`KM_GUIMapEdTownUnits.pas:55-126`).

## Variant A: match frame, framed head

Tabs stay where a match has them; the swords' place holds three sunken blocks, with raised actions between. **P = 412.**

| Element | x | y | w x h | Style; font / colour |
|---|---|---|---|---|
| Stone over swords (404, tiled) | 0 | 200 | 224x168 | as today |
| Minimap | 10 | 10 | 176x176 | - |
| Player block | 5 | 194 | 188x56 | bevel |
| "Player 2 - human" | 9 | 198 | 180x16 | Outline, white |
| Squares 1..8 | 8 + 23i | 220 | 21x21 | player square |
| Undo, Redo | 11, 39 | 264 | 26x26 | stone 23, 24 |
| Layers, Problems | 85, 113 | 264 | 26x26 | stone 382, 54 |
| Try | 161 | 264 | 26x26 | stone 585 |
| Status block | 5 | 304 | 188x56 | bevel |
| Map name; "1 error, 2 warnings"; "Unsaved" | 9 | 308, 324, 340 | 180x16 | Grey; white, orange, white |
| Tabs | 9, 55, 101, 147 | 372 | 42x36 | stone 381, 439, 392, 442; chosen joined |
| Page field | 5 | 408 | 188x356 | bevel, open under the chosen tab |

Kind: title 432, tools 454, size 492, swatches 538..740, name 744..760. Height ends 750, Houses 744, Players 746.
**Fits 768 with 8 px to spare.** A fifth tab makes all tabs 36 wide, step 36. More than 8 slots adds a square row and
leaves no room for the status block.

## Variant B: tabs up, one long sunken page

The tabs move under a compact head, which is where a match puts them in a window below 750 px
(`panel_layout.hpp:36-40`, there at 194). **P = 281.**

| Element | x | y | w x h | Style; font / colour |
|---|---|---|---|---|
| Minimap | 10 | 10 | 176x176 | - |
| Stone 404, tiled from 190; swords hidden | 0 | 190 | 224 x (H-190) | as a short match |
| Player block | 5 | 190 | 188x25 | bevel |
| Squares 1..8 | 8 + 23i | 192 | 21x21 | player square |
| Undo, Redo | 11, 39 | 221 | 26x26 | stone 23, 24 |
| Layers, Problems | 85, 113 | 221 | 26x26 | stone 382, 54 |
| Try | 161 | 221 | 26x26 | stone 585 |
| Tabs, touching | 9, 54, 99, 144 | 259 | 45x36 | stone 381, 439, 392, 442; chosen joined |
| Page field | 5 | 295 | 188 x (H-343) | bevel, open under the chosen tab; ends H-48 |
| Map name (bottom anchored) | 9 | H-40 | 180x16 | Grey |
| "Unsaved - 1 error" (bottom anchored) | 9 | H-22 | 180x16 | Grey |

Kind: title 301, tools 323, size 361, swatches 407..609, name 613..629. Height ends 619, Houses 613 (grid 401..613),
Players 613. **Fits 768 with 90 px of field free** (field ends 720). That room takes the Units page, and on Players all
warnings (rows of 16 from y 621, 6 at H = 768, more on a tall window). A fifth tab makes all 36 wide, touching.

## Variant C: no tabs, one tool palette

Every terrain tool, Town list, Players and Menu is one entry of a fixed palette; below it only the chosen entry's
options, in a sunken field. Actions stand in a column beside the minimap. **P = 264 for Terrain options, 302 for Town,
Players and Menu.**

| Element | x | y | w x h | Style; font / colour |
|---|---|---|---|---|
| Minimap | 10 | 10 | 176x176 | - |
| Stone 404, tiled from 190; swords hidden | 0 | 190 | 224 x (H-190) | |
| Undo, Redo | 195 | 10, 38 | 26x26 | stone 23, 24 |
| Layers, Problems | 195 | 78, 106 | 26x26 | stone 382, 54 |
| Try | 195 | 146 | 26x26 | stone 585 |
| Player block | 5 | 190 | 188x46 | bevel |
| Players, 2 rows of 4 (number on the colour) | 9, 54, 99, 144 | 192, 214 | 43x20 | player square; Grey |
| Kind, Height, Deposit, Tree, Object | 9, 46, 83, 120, 157 | 246 | 32x32 | stone, chosen flat; 383, 388, 352, 666, 385 |
| Houses, Units, (free: Generator), Players, Menu | 9, 46, 83, 120, 157 | 284 | 32x32 | stone, chosen flat; 391, 141, -, 392, 442 |
| Options field | 5 | 320 | 188 x (H-368) | bevel; ends H-48 |
| Name of the chosen entry | 9 | 322 | 180x16 | Outline, centred |
| Map name; status (bottom anchored) | 9 | H-40; H-22 | 180x16 | Grey |

The titles, tool row and Houses / Units switch of the page-body table are left out. Kind: size 344, swatches
390..592, name 596..612. Height ends 602. Houses: BuildPanel at 302, grid 422..634. Players: checkboxes from 344, ends
634. **Fits 768 with 86 px of field free.** The column reaches x 221 and covers the stone's ornament.

## Tall windows

All three keep every control at the same y; the stone tiles down, as in a match. The bottom-anchored lines and the
field's lower edge of B and C follow the window (A: the field's edge), and lists (warnings, validation, maps) may grow
into the space. Nothing is spread out or scaled: positions that hold still are learned once.

## Comparison

Clicks, with the tool wanted already remembered by its tab.

| | A | B | C |
|---|---|---|---|
| Change player, kind, size; undo; try | 1 | 1 | 1 |
| Houses to another terrain tool | 2 | 2 | 1 |
| Hierarchy and depth | good, but five stacked bands | best: head raised and small, one sunken page | weaker: ten equal palette buttons, two meanings (tool, page) |
| Room left at 768 | 8 px; Units does not fit without cutting | 90 px | 86 px; one palette slot |
| Distance from a match | tabs in place | tabs 113 px higher; a match layout, but our minimum window never shows it | furthest: no tabs, buttons on the ornament |
| Cost over today (estimate) | small: head, joined tab | small to medium: also tab row, page origin, bottom lines | largest: tool choice moves out of the pages into the column |

All three need the player squares, the five-tool row, the chosen-tool look, the captioned size track and (A, B) the
joined tab.

## Recommendation

**Variant B.** It is the only one that gives the page one clear sunken body joined to its tab and keeps room for what
is still to come (Units, warnings, the selected house, the validation list), with the tabs and pages the slices are
written for. **Runner-up: A**, if the tab row staying at the match's height matters more than room. The deciding fact
is the height left below the tabs: 473 px in B against 360 px in A.

Open for the owner: the variant; whether an editor map ever needs more than 8 players (the engine has 27 slots,
`src/sim/include/kr/sim/house.hpp:18`; if so, the squares wrap to further rows).
