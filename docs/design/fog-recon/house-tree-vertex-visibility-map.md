# House and tree vertex visibility: code map

Pinned to commit `81674b6` (main). Mapping slice; never updated. Owner decision: drop the tree foot rule; a house goes
ghost only when none of its drawn-sprite vertices is visible; a tree only when its anchor vertex is not visible.

## 1. The tree foot rule and what removing it touches

**Render (the whole mechanism).**

`src/render/include/kr/render/sprite_renderer.hpp:95-113`
```
enum class FogFoot : std::uint32_t {
    Ground = 0,   // every pixel takes the fog of the ground under it
    Tree = 1,     // black only in front of the foot row; grey = one shade from the foot
};
fogFootCode(FogFoot mode, std::int32_t footRow) ... 0x80000000U | (mode << 29U) | (footRow & 0xFFFFU)
fogFootSpan(std::int32_t x0, std::int32_t x1)
```
`src/render/src/sprite_renderer.cpp:102-125` (`fogPerPixel`, fragment shader): `mode == 0` returns
`fogAtGround(vGround)`; the Tree branch reads the foot row texels `x0..x1` (`vFootSpan`), "an unexplored foot: drawn like
the ground", `explored = vGround.y > footRow * kSpritePixelsPerTile ? fog.x : foot.x`, `visible = foot.y`.
Callers: `sprite_renderer.cpp:143` (`vFogTile < 0` selects it), vertex stage `:36-37,47` (`vFootSpan`).

`src/render/src/map_object_layer.cpp:40-42,54-70,82-83,190`
```
FogFoot fogFootOf(const ObjectContext& context, std::uint8_t id) {
    return id < context.rules.size() && context.rules[id].tree ? FogFoot::Tree : FogFoot::Ground;
}
... fogFootCode(fogFoot, tileY), fogFootSpan(tileX, tileX),   // foot = tile's top-left vertex
```
`objectRules` is threaded through `map_object_layer.hpp:45-50,71`, `world_sprite_layer.hpp:142,204`,
`world_sprite_layer.cpp:367-374,402-410`, `src/game/src/application.cpp:53`
(`assets.importData.objectRules.objects`). Houses already use `fogFootCode(FogFoot::Ground, house.y)`
(`world_sprite_layer.cpp:250`, comment `:104`): per-pixel ground fog, i.e. already "pure overlay".

**Data.** `src/data/include/kr/data/map_object_rules.hpp:40-46` (`bool tree` in `MapObjectRules`, comment "one shade from
its foot"), `src/data/src/map_object_rules.cpp:341` (`readBool(tree, "'tree'", ...)`),
`assets_src/objects/map_objects.json` (`{"id": 88, "tree": true}` ... ids 88-125, 149, 150, ... ~45 lines). `rules.tree`
is read nowhere else (grep `\.tree\b` in src: only `map_object_layer.cpp:41`). `killByRoad` stays in the same struct.

**Docs.** `docs/design/fog-of-war.md:172-175` (Render paragraph: "Trees (flag from object data): grey is one shade ...
only trees have the foot rule"). Pinned recon, never updated: `docs/design/fog-recon/objects-map.md:159-171`,
`docs/sessions/2026-12-03-phase5-fog-objects-houses-alliances.md:5-31`, `...-fog-render-s4.md:6`. Not found in
ADR-0029 or deviations.md by grep for "foot"; check deviation #12 wording for any tree-foot sentence.

**Tests touching it** (none pin Tree mode itself; no test uses `FogFoot::Tree`):
- `tests/data/mission_script_test.cpp:113-125` parses `"tree"` (change if the field goes).
- `tests/render/map_object_layer_test.cpp:97,117-121,139-145,157-159,186-190` and
  `tests/render/world_sprite_layer_test.cpp:150,247,280,493` expect `fogFootCode(FogFoot::Ground, row)` plus
  `fogFootSpan(x, x)` in `reserved0/1`; they change only if `fogFootCode`/`fogFootSpan` are renamed or dropped.
- `tests/render/sprite_gpu_test.cpp` has no fog foot case.

**Removal cost.** Smallest: delete `Tree`, the shader branch, `fogFootOf`, the `objectRules` plumbing, the `tree` field,
the JSON keys, the parser line, the test lines, the doc paragraph. Ground per-pixel can stay as the only per-pixel mode
(then `mode` bits and `vFootSpan` also go: the shader uses only `vGround`). Estimated about -110 / +10 lines in ~9 files.

## 2. How the sim and game decide house seen/live and tile-object remembered/live

**Sim, houses.** `src/sim/src/fog.cpp:402-416` footprint test on the per-tile viewer-hand plane, and `:420-459`:
```
const std::uint32_t viewers = footprintViewers(houseTypes, house.type, {house.x, house.y});
// A hand sees the house when it or a hand it receives from has a viewer on the footprint.
... *at = seenHouseOf(id, house);   // full refresh of the record, else insert
...
return !houses.isAlive({record.slot, record.generation}) &&
       (footprintViewers(houseTypes, record.type, {record.x, record.y}) & m_feeders[hand]) != 0;  // erase
```
Runs at the end of step 10a (`fog.cpp:385`). Footprint cells are `houseCells(plan, position)`
(`src/sim/include/kr/sim/house_cells.hpp:23`): plan tiles only, no sprite extent. The same footprint test is in
`FogState::knowsHouse` (`fog.cpp:155-171`, order gate) and `seenHouseAt` (`:173-186`, ghost lookup by footprint tile).
Record content: `SeenHouse` `fog.hpp:37-51` (full state, saved `fog.cpp:541-573`).

**Game, houses.** `src/game/src/unit_sprites.cpp:112-122` `footprintVisible` (any footprint tile in
`filter.visibleTiles`), used at `:515-536`:
```
// Another hand's house is drawn live where its footprint is visible, else as last seen ...
if (look.owner == owner && !footprintVisible(filter, world, look.type, {look.x, look.y})) { out.houses.push_back(houseItem(world, look)); }  // ghost
...
const bool live = filter.ownHand && world.fog().receivesFrom(*filter.ownHand, house.owner);
if (!live && !footprintVisible(filter, world, house.type, {house.x, house.y})) { return; }   // living house hidden; ghost covers it
```
`visibleTiles` = `buildFogVertices` bytes (`src/game/src/fog_texture.cpp:14-26`, `fog.isVisible` per tile), wired at
`game_session.cpp:235`. Also `group_attack.cpp:16` (`seenHouseAt`), `group_order.cpp:313`.
Pinned test: `tests/game/unit_sprites_test.cpp:327-353` (house stays drawn when row 8 of its rows 7-9 is visible, gone
when only row 10 is).

**Two different "vertex visible" definitions exist today.**
- Sim: a vertex is visible when ANY of its up to 4 tiles is: `fog.cpp:41-57` `anyTileAtVertex` (used by `SeenVertex`
  erase `:395-398`, `rememberVertices` `:713-720`).
- Render: the fog texture vertex is the MIN of its tiles (lit only where all are visible): `fog_texture.cpp:17,33-43`.
  The owner's rule "none of the vertices visible" matches the sim definition (any tile).

**Sim/game, tile objects (trees).** Remembered vs live per tile, by the TILE test, not the vertex:
- `fog.cpp:664-690` `rememberTiles`: an entry is added for a changed tile only when
  `isExplored(id, tile) && !isVisible(id, tile) && seenTileAt(id, look.tile) == nullptr`.
- `fog.cpp:387-393`: after the house update, `erase_if(m_seenTiles[hand], ... isVisible(hand, tile))`.
- `src/game/src/seen_view.cpp:57-121,193-204`: `SeenTerrainView` copies live planes once, overrides each tile that
  has an entry (`m_objects[tile] = entry ? entry->object : live.objects[tile]`); `view()` hands that to the object layer.
  `SeenTile` (`fog.hpp:58-71`) carries object, overlay, lock, deposit, field in one entry, one test for all fields.
- Anchor vertex of a tree sprite: the tile's top-left vertex (x, y): `map_object_layer.cpp:66-69`
  ("The object's foot is its tile's top-left vertex") with `fogFootSpan(tileX, tileX)`, row `tileY`. Vertex (x, y) is
  shared by tiles (x-1..x, y-1..y).
- Consequence for the owner's rule: with the tile test, a tree on tile T whose W/N/NW neighbour is visible but T is
  not is drawn from its memory even though its anchor vertex is visible. A game-side-only vertex test would be stale:
  a change on T (felled) while its vertex is visible and T is not creates an entry holding the old tree; once the
  vertex goes dark the old tree reappears. So the entry's creation/erase test must change in sim.
- Entry validity on load: `fog.cpp:575-610` (tile explored, ascending); no visibility check, so a changed rule needs no
  load-check change.

## 3. House sprite extent: where the data is

- Sprite size/pivot exist only in the render/game path: `SpriteGeometry` (`sprite_renderer.hpp:24-38`: width, height,
  pivotX, pivotY) from Houses.rxx; the body is `HouseDatRecord::stonePic`, a site adds `woodPic`
  (`world_sprite_layer.cpp:90-97`, `:233-259`). Anchor = tile top-left (position tile) `x*40`, `y*40 - lift`;
  `kSpritePixelsPerTile = 40` (`sprite_renderer.hpp:21`). Animations (smoke, work, wares) add more sprites per house.
- Sim has no sprite dimensions: `World`/`content` hold `data::HouseDatFile` (`world_assembly.hpp:47`) with
  `stonePic`/`woodPic` numbers and `houseSight`, not pixel sizes; Houses.rxx is read by the game at start.
- Data a sim can read: `HouseTypeDefinition` (`src/data/include/kr/data/house_types.hpp:108-162`, from houses.json, with
  `plan`); shared footprint helpers `src/data/include/kr/data/house_footprint.hpp:29-67` (`forEachFootprintTile`,
  `footprintBounds`); both `sim` and `game` link `data`.

### Proposed minimal design

- Add to `HouseTypeDefinition` an optional `viewRowsAbove` (and, only if needed, `viewColsLeft/Right`) read from
  houses.json: how many vertex rows above the footprint's top vertex row the drawn sprite reaches. Values are derived
  once by a tool/test from Houses.rxx (pivotY, height of stonePic and woodPic, animation sprites) and committed as data.
- One shared function in `data/house_footprint.hpp`, e.g. `forEachViewTile(type, x, y, visit)`: the tiles that touch the
  vertex rectangle (footprint bounds, +1 right/bottom for vertices, extended up by `viewRowsAbove`). "Some vertex
  visible" is exactly "some of these tiles visible" with the sim's any-tile vertex definition.
- Sim: `footprintViewers`, `knowsHouse` and `updateSeenHouses` use `forEachViewTile` for the see test (record refreshed
  in full whenever the test passes: already how `seenHouseOf` works); the erase test for a destroyed house's record keeps
  the footprint (`seenHouseAt` keeps footprint, since the order target is the footprint).
- Game: `footprintVisible` becomes `viewVisible` over the same function; ghost and live branches unchanged.
- Trees: one rule for `SeenTile`: a tile counts as seen when it or any tile sharing its top-left vertex is visible
  (`anyTileAtVertex(tile.x, tile.y, visible)`); used in `rememberTiles` (`:680`) and the erase (`:389-393`). No layout
  change. (Alternative, object-only: a second test and a per-frame object refresh in 10a, more code and state.)
- Determinism and saves: derived from data and tile visibility only; no new state, no layout change, no SaveVersion bump
  (`tests/sim/world_save_test.cpp:367` lists layout fingerprints). The saved CONTENT of `seenHouses`/`seenTiles` and
  the state hashes of existing dynamic-fog scenarios change; they are re-baselined, not rewritten to pass. The rules
  fingerprint of the main-menu ADR must hash the new houses.json field if it hashes house types (check in impl).
- Side effect to accept: the house footprint ring (vertices of the footprint) makes a house live one tile earlier than
  today (any tile touching a footprint vertex, not only footprint tiles); and the tile-seen dilation above shows
  roads/fields/locks one tile further. Both are player-visible: needs deviations.md entry (#12 update) before coding.

## Tests and scenarios pinning the current rules

- `tests/game/unit_sprites_test.cpp:327-353` (footprint-visible house): update to the vertex-extent rule.
- `tests/data/scenarios/fog_dynamic_seen_house.json`, `fog_dynamic_ghost_attack_walks.json`,
  `fog_attack_needs_known_house.json`, `fog_dynamic_plan_view.json` (house record timing, ghost/known gate).
- `tests/data/scenarios/fog_dynamic_seen_tile.json`, `fog_dynamic_seen_height.json` (tile entry lifetime).
- `tests/game/seen_view_test.cpp`, `tests/sim/fog_test.cpp` (record/entry creation and erase), `tests/game/fog_texture_test.cpp`
  (only if `visibleTiles` semantics change; the recommended design leaves it).
- Foot rule removal: `tests/data/mission_script_test.cpp:113-125`; render tests above only on rename.
- Not pinned anywhere: Tree shading (no test); new data field needs a `[kam-remake]` test that the derived rows match the
  rxx sprite extents.
