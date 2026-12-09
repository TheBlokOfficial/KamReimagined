# P10a map preview generator: notes for P10b/P10c

Commit 4f81468d on `feat/content-map-preview`. Files: `src/content/include/kr/content/map_preview.hpp`,
`src/content/src/map_preview.cpp`, `tests/content/map_preview_test.cpp` (registered in `tests/CMakeLists.txt`).
Checks: `tools/check.ps1 -BuildDir build/p10a` filtered (6/6) and full quick suite (1364/1364) pass.

## API for P10b

- `kr::content::MapPreviewRules makeMapPreviewRules(const SimData&, std::vector<data::Rgb8> tileColors)`:
  build once at startup in `game` (tile colours = `meanTileColors(tileset)`, already computed in
  `startup_assets.cpp` as `colours.tiles`) and hand to `Menu` like `importData`. Plain data (data types only), so
  the menu header needs no sim. Value type, the caller owns it.
- `kr::content::MapPreview renderMapPreview(const data::MapFile& map, std::span<const data::MissionCommand>
  commands, const MapPreviewRules& rules, int revealFor, std::span<const data::Rgb8> handColors)`:
  `map` from `data::readMap(path .map)`, `commands` from `data::readMission(path .dat).script.commands`.
  `handColors[i]` = resolved flag colour of location i (the page's `locationColor`; for the chosen location the
  player's chosen colour, as Remake replaces only `HandColors[fSingleLoc]`). Returns by value:
  `image` = `MapPreviewImage{width, height, rgba}`, one pixel per tile ((verticesX-1) x (verticesY-1)), RGBA8
  row-major from the top, all alpha 255; `starts[i]` = CENTER_SCREEN tile of location i (for P10c markers).
  Empty image when the map has no tiles or `tiles.size()` mismatches.
- `kr::content::MapPreviewImage fitMapPreview(const MapPreviewImage&, int side)`: side x side (191 * raster
  factor), aspect kept as Remake's `UpdateSizes` (banker's rounding of the painted side), centred, nearest
  sampling at pixel centres, margins alpha 0 (straight alpha, so the bevel shows through). Feed straight to
  `UiRenderer::setDynamicImage(side, side, rgba)`; `GameUi::setMinimapImage` currently only accepts the HUD size
  (research §2.2 (b)) — P10b must relax that or add a slot.
- Cache the parsed `MapFile` per selected path; location/colour changes only rerun `renderMapPreview`.

## Behaviour pinned (Remake `KM_MissionScript_Preview.pas:105-230`, `KM_MinimapMission.pas:67-94`,
`KM_Minimap.pas:97-123`)

- Commands read: SET_CURR_PLAYER (literal, initial -1), SET_HOUSE, CENTER_SCREEN, SET_STREET/FIELD/WINEFIELD,
  SET_UNIT (animals skipped), SET_STOCK, SET_GROUP, CLEAR_UP. Missing/non-numeric params = -1 (Remake's
  TokenizeScript default). Colour commands are not read: the caller resolves colours.
- SET_STOCK quirk kept: Remake checks PointInMap(P1+1, P2+1), so with the usual 2 params nothing is drawn; with a
  third it places the store at (x+1, y+1) and roads at (x-2..x, y+1).
- SET_GROUP: members via `sim::positionInGroup` (tiles = vertices-1), owner per fitting member, reveal disc at the
  origin with the sight of the SET_UNIT type of the same id (Remake reads `UNIT_OLD_ID_TO_TYPE[P0]`), the group's
  own type when no such unit id. Bad direction or unitsPerRow <= 0 skip the group (Remake asserts).
- Reveal radius is cast to uint16 like Remake's Word parameter (CLEAR_UP x y without r reveals a huge disc).
- Light: `round(clamp((h - (h_south + h_west)/2)/22, -1, 1) * 64)` in integers (`d*16/11`, never a .5 tie).
- Sepia: matrix rounded half up in per-mille integers, then `(4*toned + 6*orig + 5)/10` (Mix(x2, x, 0.4) = 40 %
  sepia; that sum is always even so no tie). Unrevealed = black, opaque after sepia (Remake forces alpha $FF).

## Deviations (small, taken alone)

- Sepia matrix rounding: exact .5 ties (e.g. 393R+769G+189B ≡ 500 mod 1000) round up; Remake's float result at a
  tie depends on float error. At most 1 unit before the 40 % mix.
- SET_HOUSE id 26 (htNone in Remake) is skipped entirely; Remake would reveal with htNone's sight.
- Owned tiles of a hand without a `handColors` entry show terrain (Remake would index out of range).

## Not done / for later

- No menu, upload or markers (P10b/P10c). `makeMapPreviewRules` is not covered by a test (needs SimData from the
  install); its logic is table copying.
