# Minimap

Design note, session 149, reviewed the same session and adopted as [ADR-0032](../decisions/0032-minimap.md).
Behaviour reference: [minimap research](../research/kam-remake/minimap.md). Our variant:
[deviations.md #66](deviations.md#d66). Code map: the minimap recon code-map.md (in git history, commit
`0ca8462`).

**Place.** A 176×176 control at (10,10) of the left panel, over the panel background, as in Remake. The mouse wheel
over it falls through to map zoom (the panel captures x < 224 today, so M1 checks this). The single-map preview in the
menu is out of scope. Everything here is presentation in `game`, `ui` and `render`: nothing is added to `sim`, saved
or hashed.

**Frame.** The minimap shows a frame of tiles, not always the whole map. In the default mode the frame is the
bounding rectangle of the hand's explored tiles plus a margin, at least a minimum size, widened to the whole map's
aspect (rounded up to whole tiles), centred on the explored box and shifted into the map. When the whole map is
explored the frame is exactly the map. The frame tracks the explored box with its margin: an explored tile past the
margin moves that edge out by the tile, so the black margin stays the same width; it grows to the smallest
aspect-correct frame covering the box with its margin and the old frame, and never shrinks (the owner chose this over
growing in larger, rarer steps). The camera's bound grows from the frame but only ever widens and always holds the
view, so exploring never moves the camera or changes its zoom. The margin (start: 8 tiles) and minimum (start: 32×32) are values in a
data file, tuned by the owner in game; no shipped game documents a rule to copy. The minimum also caps the zoom at
176/32 = 5.5 px per tile. The drawn area has the whole map's aspect, fixed from the first frame: the longer map side
fills 176 px, the shorter one is centred, and the frame is stretched to it (under 3 % scale error per axis from the
rounding). So a square map has no bands, a non-square one has the bands of the whole map and they never change. The
bands are always transparent, showing the panel graphic, as in Remake. In classic mode the frame is the whole map. A
spectator or a hand ≥ `kMaxPlayers` gets the whole map.

**Explored box.** Rescanned from the explored plane at each image rebuild, through a read-only span accessor on
`FogState`, with an early exit per empty row: about 128 KB of bits every 10 ticks on a 1024×1024 map. An incremental
update from `viewChanged` was rejected: that list is per-tick scratch and would miss tiles when several ticks run per
frame (#32 catch-up), and it would need separate load and hand-change paths.

**Raster.** `game` builds an RGBA image at the panel's physical pixel size (176 × UI scale) on the CPU and hands it to
`render` as a dynamic texture drawn by a new UI draw command with nearest sampling; M1 checks the size against the
offscreen pass used at UI scale above 100%, so the image is not resampled twice. Each output pixel maps to a
fractional tile position in the frame and is shaded from the four surrounding vertices by bilinear interpolation, so a
zoomed frame is smooth rather than blocky and a frame wider than 176 tiles is point-sampled. The cost is fixed by the
panel size, whatever the map size. The image is rebuilt every 10 ticks as in Remake, and at once on a frame, hand, fog
mode, minimap mode, UI scale or window size change (not on every fog update, which under dynamic fog is every tick).

**Terrain colour.** A vertex's colour is the main colour of its terrain kind's base tile, read from
`SeenTerrainView`, so the minimap shows what the main view shows, remembered terrain included. A base tile's main
colour is the mean RGB of its Tileset sprite, computed once when the tileset loads (Remake does the same, with no
data file).

**Light and fog.** Relief light and the fog darkening are the ones of the main view, moved from the GLSL strings into
one C++ header (constants and functions) that both the shader source and the minimap use, so the two cannot drift: the
light formula (`terrain_shaders.hpp`: map edge -1, water ×1.3+0.1, height divisor of our scale) and `fogShade`
(`fog_shading.hpp`: grey brightness 0.6, saturation 0.5). As in Remake the light is added to each channel,
`colour + round(light × 64)`, clamped. Unexplored vertices are black; remembered terrain is darkened as in the main
view (Remake shows it like visible terrain under static fog; we follow our main view, #66).

**Objects**, painted over the terrain in this order (later wins), each filling its tiles' pixels, at least one pixel:

| # | Object | Shown when | Colour |
|---|---|---|---|
| 1 | Animal | on a visible tile | its minimap colour from the data file (Remake's 8-entry table) |
| 2 | Road | tile explored, from the seen tile | one neutral colour from the data file, distinct from the grey player colours |
| 3 | Unit, not an animal, not inside a house | own and allied always, enemy on a visible tile | owner's colour |
| 4 | House | as the main view shows it: own always; others live where the hand sees them, from `seenHouses` memory otherwise; in classic fog (`seenHouses` empty) live on explored tiles | owner's colour over its footprint |

This is Remake's priority: a house covers units, a unit covers a road, an animal on a road shows the road. Each row
is a separate layer pass over the image, switchable on its own, so the unit dots can later be turned off and replaced
by squad markers (#66), drawn as sprites in the per-frame overlay like the view rectangle rather than as pixels. Corn and
wine fields are not drawn. Houses and units are walked with `forEachAlive` in slot order.

**View rectangle.** A white 1 px axis-aligned rectangle of the camera's visible tiles, mapped into the frame; an edge
outside the frame is not drawn, so it never enters a band. It is an overlay drawn every frame, not part of the 10-tick image, so it follows the
camera at once and while paused.

**Input.** Left press or drag over the image centres the camera on that tile, clamped to the map; a press on a band
clamps to the frame first. Drag needs held-pointer state in the panel, modelled on its scroll handling. Click and
rectangle use one pixel-to-tile mapping. Right click works as in Remake: with an own army group selected it orders a
walk to the tile; with a Barracks, Town Hall or Woodcutters selected it sets the rally or cutting point. Both use the
existing commands. No right click in replay or spectate.

**Classic mode.** A `minimapClassic` flag in the gameplay settings, editable in the in-match settings form. It changes
the frame to the whole map. It is independent of the fog mode and is not saved in the match.

**Not in this stage** (backlog): alerts and beacons, the own/ally/enemy colour mode, squad markers instead of unit
dots (#66 prototype idea, after the simple version is judged).

**Slices**, ordered so each is visible in game and the camera path comes early:

| # | Goal | Main files | Lines |
|---|---|---|---|
| M1 | Dynamic image path: `render` texture with sub-image upload, UI draw command, minimap control at (10,10), wheel passes through, a test pattern from `game` | `render` UI renderer, `ui` draw list, `panel_ui.cpp` | ~150 |
| M2 | Frame and terrain: explored-plane accessor, frame rule with margin and minimum from data, fit and bands, base-tile main colours from the tileset, bilinear vertex colours, rebuild triggers | new `game/src/minimap*.{hpp,cpp}`, `fog.hpp`, tileset load, data file | ~250 |
| M3 | View rectangle overlay, left click and drag | `minimap.cpp`, `panel_ui.cpp`, `ui` held-pointer state, `game_input.cpp`, `match_screen.cpp` | ~150 |
| M4 | Light and fog: shared C++ light and `fogShade` header used by the shaders, additive light, black unexplored, remembered darkening | `minimap.cpp`, `terrain_shaders.hpp`, `fog_shading.hpp` | ~150 |
| M5 | Objects: animals, roads, units, houses in Remake's order; road and animal colours in the data file | `minimap.cpp`, data file | ~180 |
| M6 | Right click: army walk, rally and cutting points; none in replay or spectate | `panel_ui.cpp`, `match_screen.cpp` | ~80 |
| M7 | Classic mode setting with transparent bands; spectator whole map | settings, `minimap.cpp` | ~60 |
| M2b | Sharp pixels: each tile a flat square in the mean colour of its seen tile sprite (transition tiles give the transitions), replacing the bilinear vertex colours; light kept; check that remembered terrain keeps the tile look | `minimap.cpp`, tileset colours | ~80 |
| M8 | Camera bound to the frame: KaM Remake's zbFull applied to the frame instead of the map. The zoom-out stops where the frame fills the view on one axis; the view's edges (not its centre) stay inside the frame, with the top pad where the frame touches row 0; on an axis where the view is still larger than the frame the camera is centred on it and cannot move. The limit never shrinks as the frame grows; whole map in classic mode and for a spectator (#66) | `camera.cpp`, `match_screen.cpp`, terrain render | ~80 |

**Done in session 150:** M1-M6. Animals have a layer that is off by default (owner). M6 sets rally points for Barracks
only (the main view does not for Town Hall); the Woodcutters cutting point has no sim command and is in the backlog.
Session 150 replaced the planned bilinear raster with M2b (owner found it blurry).

**Done in session 151:** M2b, M7, M8. A tile's colour is its base-tile mean with the transition layers mixed over it
by mask coverage. Its light is the mean of its four corners, and its fog is the brightest corner, as in Remake, so the
seen edge has no grey band. The classic-mode checkbox took the place of the options page's unused disabled placeholder
row, and it applies at once, also in a match. Superseded: the camera's view edges, not its centre, are bound to the
frame (M8 row).

**Tests.** Critical tests in `tests/game/`: the frame rule (growth only when the box with its margin leaves the frame, margin, minimum,
clamping, whole map), the fit and the pixel-to-tile round trip, the main-colour averaging, and the C++ light function
against the shader's numbers (edge, water). No pixel tests before the owner accepts the look.
