# Water flow direction: what the tile set and our code allow

[O] Observable (seen by the player), [I] Internal. `R:` = `kam_remake_ref/src/`, `T:` = r16397 `data/defines/tiles.json`,
`TT:` = `assets_src/terrain/terrain_transitions.json`. Directions are measured on the frames of r16397
`data/sprites/Tileset.rxx`, not watched in a running game.

## 1. Why the directions are random

- [O] A tile's animation frames are turned with the tile (`src/render/src/terrain_shaders.hpp:185-206`), so the
  rotation is the flow direction.
- [I] A one-kind tile computed from corner kinds gets `rotation = hash & 3` of (x, y, map seed)
  (`src/render/src/terrain_appearance.cpp:345-348`, `:277-289`, `:479`). That is every open water tile.
- [I] The generator writes only heights, kinds, objects and deposits, never a style or a saved look
  (`src/mapgen/src/document.cpp:13-37`), so all its water takes the hashed rotation. **This is the cause.**
- [I] Shore tiles get their rotation from which corners are water (`terrain_appearance.cpp:400-402`); diagonals and
  other mixes are water under mask layers (`:423-461`), with the base rotation 0.
- [I] An override exists: the tile style fixes a quarter turn (`src/data/include/kr/data/saved_terrain_look.hpp:11-22`)
  and wins over the hash (`terrain_appearance.cpp:578-585`). [O] The editor's ground brush already offers it through
  the random-rotation checkbox (`src/game/src/editor/terrain_page.cpp:246-256`). `editor-brush-options.md` section 5
  says there is no control; that is out of date.
- [O] Remake's brush also randomises every plain tile (`R:terrain/KM_TerrainPainter.pas:430,758`); direction is then
  set by hand with "Magic water" (`:1728-1816`).

## 2. Water tiles and animation

Frame lists from `T:`; one step per tick unless noted.

| Tiles | Meaning | Animation |
|---|---|---|
| 192 (base), 193 (variant), 194, 200, 236 | `tkWater` | 8 frames, 5230-5237, shared |
| 196 | water with an extra layer | the above plus 3 frames |
| 208, 210, 211, 240 | other water, unused by painting | each its own 8 frames |
| 209 (base), 244 | `tkFastWater` | 8 frames, 5265-5272 |
| 48; 114, 115, 119 | `tkGrassyWater` and its shores with water | own 8 frames each |
| 40-43; 91, 92 (90 still) | swamp and its grass shores | 3 frames, 8 ticks each |
| 123-127, 116-118, 105-107, 241-243 | water shores on grass, coast sand, dirt, grass-sand | own 8 frames each |

- [O] There is no still variant of `tkWater`: every one of its tiles animates.
- [O] A turn gives four directions 90 degrees apart, and **the open `tkWater` art travels diagonally**:

| Turn | 192-194, 200 (`tkWater`) | 208 (unused water), 209 (`tkFastWater`) |
|---|---|---|
| 0 | up-right | up |
| 1 | down-right | right |
| 2 | down-left | down |
| 3 | up-left | left |

- [O] Speed per frame (one tick, loop of 8): 192 one pixel on each axis, 208 two pixels, 209 about three (least exact).
  192, 208 and 209 composed over their base tiles have the same mean colour and look alike in a still.
- [I] Frames are a 50% checkerboard over the static base tile, so half of the pixels never move; base and frame turn
  together.

**Chain to the screen.** RXX rows are uploaded top row first (`terrain_renderer.cpp:238`), frame tile = `Anims`
value - 1 in list order (`terrain_atlas.cpp:16-18,81-87`), screen y grows down, turn r rotates r quarter turns
clockwise (`terrain_shaders.hpp:133-145`). On 192, with each pixel's time mean removed, frame i+n matches frame i moved
by (+n, -n) pixels for n = 1..3; the temporal phase and a space-time slice agree. **Sure** for 192 and 208/209.

### Shores (turn 0)

| Tiles | Drift | How sure |
|---|---|---|
| 106, 107, 105 (dirt) | as 192 (up-right) | sure: 106 and 107 are 98-100% cut-outs of the 192 frames |
| 126 / 127 (grass, three water corners) | up-left / down-right, along the diagonal bank | good: weaker peaks, but it fits the painters' pairing below |
| 117 (straight coast sand) | up-right, faint | low: half of its pixels equal 192 |
| 124, 125 (straight grass), 242 (grass-sand) | none, shimmer in place | good: no travelling wave found; 124 and 125 differ in pixels, not in direction |
| 116, 118, 123, 241, 243 | none measurable | low: little or incoherent signal |

- [I] Remake matches shores to water only for 126/127: a shore at turn s takes 127 with water at s+1 and 126 with
  water at s-1 (`R:terrain/KM_TerrainPainter.pas:1798-1813`); ours does the same (`TT:93,107`,
  `terrain_appearance.cpp:327-342`). Both agree with the table: water turned s+1 goes where 127 goes. Magic water never
  turns or swaps the other shores (`:1736-1739`).
- [I] **Tile 124 is not a reversed 125**, and none of these sets has a reversed straight shore.

### What the banks allow

A straight bank's turn is fixed by geometry: water below 0, left 1, above 2, right 3.

- [O] Grass banks agree with any flow in all four directions, because they do not travel.
- [O] Dirt banks travel: north bank up-right, south down-left, west up-left, east down-right. On a straight course in
  any of the four cardinal directions **exactly one of the two banks runs against the river**: flow east the south,
  west the north, north the east, south the west. No tile or turn repairs this. Coast sand does the same, faintly.
- [O] With a diagonal flow (turn w), bank pieces at turn w agree, w-1 and w+1 share one axis, w+2 oppose.

## 3. Hand-made maps

[O] Authors keep **one turn per water body**: over the large bodies of eight `MapsMP` maps (Border Rivers, Blood
River, Canyon, Cold Water 8P, Dangerous Strait, Crystalline Falls, Across the Desert, A New Dawn) the commonest turn
covers 84-100% of the plain water tiles, mostly above 93%. Different bodies on one map may differ (Blood River: 3 and
1). Sure for the uniformity; whether the turn follows the river's course was not established.

## 4. Carrying a direction from the generator

- [I] `Stroke::setStyle` is public (`src/mapdoc/include/kr/mapdoc/stroke.hpp:222`) and writes a layer channel
  (`src/mapdoc/src/document.cpp:209-213`), composed per tile (`src/mapdoc/src/compose.cpp:158,188-196`).
- [I] Styles are saved in `.krmap` (`src/content/src/kr_map.cpp:220-221`) and in match saves
  (`src/content/src/save_file.cpp:209`), are captured into editor layers (`src/mapdoc/src/layers.cpp:169`) and moved by
  resize (`src/mapdoc/src/resize.cpp:202`). No format change. They are not simulation state.
- [O] Hand painting land beside a river keeps the banks' turn; painting water over it replaces it with the brush's
  style (`src/mapdoc/src/brush_kind.cpp:67-81`).
- [I] A chosen **tile** (not just rotation) is also carried, as a layer picture tied to the four corner kinds it was
  made for (`compose.cpp:160-172`). It needs `look.looks` and `look.kindSnapshot`, which a generated document lacks
  (`document.cpp:158` drops the look; `terrain_appearance.cpp:558-559` ignores it). The generator can fill both arrays
  on the finished document: `kNoSavedLook` everywhere else, the snapshot equal to the vertex kinds.

## 5. Source, end and sea

**Where rivers go today** [I] (`src/mapgen/src/barriers.cpp:130-192`): a river is a run of region borders, started
preferably at a border with a map-edge end, continued along the straightest one until it reaches an edge **or the water
budget runs out**, so it can stop dead at a junction. Passage openings interrupt it (`:401-408`). The walk already has
a downstream order, which is then discarded.

| Feature | Tiles and kinds | Walkable | Smallest version |
|---|---|---|---|
| Waterfall | lip 216/224, curtain 217-219/225-229, foot 230/232/233 (`bridges-waterfalls.md`) | tiles no (`T:`) | 1-4 wide, 2-4 high; flows **down the screen only**; look overrides over water or rock vertices, which already block; about 25 height units of drop with rock flanks |
| Swamp end | `tkSwamp` 13 (tiles 40-43, shores 90-92), `tkGrassyWater` 12 | swamp kind no, shore tiles yes in Remake; grassy water no | water, then a `tkGrassyWater` patch (has water shores, `TT:98`), then swamp around it. Swamp has no ready water transition (masks would be used; look unseen) |
| Sea | `tkWater` along one edge, coast sand beach (tiles 116-118) | no | stamp a wavy band into the barrier mask; one turn for the whole body. It takes buildable ground, a layout decision |
| Smaller streams | the same water kind | no | narrower branches; below 1.5 tiles radius diagonals can be walked through (`src/mapgen/src/work.hpp`, `stampSegment` contract), so as barriers they must keep that width |
| Fast water | `tkFastWater` 28, same shores | no (water) | possible for the reach below a fall; how different it looks is unverified |

A source without a waterfall needs no new tiles: the river begins under the ridge.

## Recommended smallest implementation

**Step 1, flow along the course** (about 40 lines plus 30 of test, no format or render change):

1. `chooseMaterials` (`barriers.cpp`): reverse a chosen border's path when needed so that path order is flow order,
   before `cutBorder` runs. About 8 lines.
2. `rasterise`: beside the water stamp, stamp a flow mask with the segment's quadrant (`turn + 1`), one vertex ring
   wider than the water so shores are covered. The signs of `dx` and `dy` pick the diagonal quadrant; a course along
   an axis is 45 degrees from both neighbours, so either will do, held for the whole reach. About 15 lines
   (`barriers.cpp`, `work.hpp`).
3. `toDocument` (`document.cpp`): for each tile with a water corner,
   `stroke.setStyle(x, y, data::makeTileStyle(turn, true))`. About 15 lines. `alignedWithFlow` then picks 126 or 127.
4. Turn from the course on screen: right and up 0, right and down 1, left and down 2, left and up 3.

For flow exactly along an axis, open water can use tile 208 (turn 0 up, 1 right, 2 down, 3 left). That needs the tile
choice of section 4, not only a style, and dirt and coast banks stay diagonal.

**Step 2, endings** (about 60-100 lines in `barriers.cpp` and `ground.cpp`): never stop at a junction; either continue
to an edge or end in a grassy-water and swamp patch.

**Step 3, waterfall** (about 100-150 lines plus data for the columns): only on a reach flowing down the screen.

A sea edge belongs to layout work.
