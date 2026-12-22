# Map editor panels as seen on screen (r16397)

What the owner's screenshots of Remake's editor show (Polish interface, 2026-12-22). They are inspiration for our
editor ([editor.md](../../design/editor.md)), not a layout to copy: the owner finds the interface makeshift and not
good to use, with some parts done well, the height page above all. Everything here is Observable, read from the
pictures; what a control does exactly is checked in the code before it is built.

The pictures are Remake graphics, so they are not committed. On the owner's computer they are in
`screenshots/remake-editor/` (ignored by git); each section names its file.

## Whole column (`1-overview`)

From the top: the minimap; 27 numbered player colour squares in three rows, the unused ones dimmed; a row of five main
tabs (terrain, town, players, mission, menu); under it a second row of sub-tabs, then the page. Beside the minimap a
narrow column of small icon buttons (history, a disabled one, an object, a red cross). The map name and the pointer's X, Y, Z are
written over the map in its top left corner.

## Terrain

| File | Page | Controls |
|---|---|---|
| `2-terrain-brush` | Kind brush | size slider and circle/square on one row; a grid of terrain swatches, one row per family (grass, sand and soil, swamp and water, snow and ice, rock, ores and lava); a row of masks from none to gradient; a brush button; checkboxes for random elements, replacing hand-placed tiles and objects following the terrain; a "fix brushes" button |
| `3-terrain-heights` | Height | circle/square; sliders for size, slope and speed (each 8 in the picture); a list of four modes: raise / lower, fold / flatten, raise similar, constant height; a slider for the height level (75) |
| `4-terrain-tiles` | Single tiles | water, pipette and rotate buttons, a number field, random direction, a scrolled tile grid, a palette button |

The row has three more sub-tabs whose pages were not pictured; [terrain-tiles.md](terrain-tiles.md) covers the brushes.

## Town

| File | Page | Controls |
|---|---|---|
| `5-town-houses` | Houses | road, field, vineyard with growth stage numbers, erase; the house grid of the build menu; two material counters |
| `6-town-units` | Units | citizens, an erase cross, warriors; unit count and columns fields; animals; a fish amount field |

Three more sub-tabs (script, defence, attack by their icons) were not pictured.

## Player, mission, menu

| File | Page | Controls |
|---|---|---|
| `7-player-house-block` | Lock or unlock houses | the house grid as toggles; one of six player sub-tabs |
| `8-mission-mode` | Mission mode | economic or tactical map, mission parameters, an "AI builds aggressively" preset |
| `9-menu` | Menu | resize, test map, load, save, settings, close the editor |

## Worth taking

- Height: shape, size, slope and speed together on one page, with the modes as a plain list and a level for constant
  height.
- Kinds as picture swatches grouped by family, not a list of names.
- The active player always visible and switched with one click, whatever page is open.
- Pointer coordinates and height shown over the map.
- The same house and unit icons as in the match.

## Not worth taking

- Two rows of unlabelled tabs: the second row's meaning has to be learned.
- 27 player squares when a skirmish map uses at most a few.
- Technical switches on the main brush page (fix brushes, replace hand-placed tiles, masks) that need knowledge of how
  tiles work.
- Single tiles, house locks, mission mode and AI presets: outside the first version.
