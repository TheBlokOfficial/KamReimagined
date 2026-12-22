# F6 slice map: mining reveals the ground

Pinned to `main` 5a8fc5d3. Spec: [ADR-0059](../../decisions/0059-mining-reveals-the-ground.md) and
[map-format.md](../../design/map-format.md#sim-layers). Size: **read ~1000, write ~400** (the row says 500/250).

## Goal

A stone hit sinks the four corners of the dug tile towards `target`; spent stone and coal tiles show `ground`; mining
never removes a mine place; the renderer draws the last stone piece over `ground`.

## State, save, old data

- **No state is added.** `ground` and `target` are F5 layers, both in `Terrain::visitFields` (`terrain.cpp:132-175`),
  so saved, hashed and schema-checked. `mineSite` is there too. Mining starts to read `ground`/`target`; nothing in a
  match writes them.
- **Save version stays 95.** The layout does not change, and `world_save_test.cpp:1675-1682` demands a unique schema
  fingerprint per version, so a behaviour-only bump cannot pass it.
- **Consequence:** `rulesFingerprint` covers sim code only through that version (`saves.md:63-66`), so builds before and
  after F6 accept each other's saves and lobby. No release has been made with 95 (inference).
- **Existing saves** (95) carry both layers; a save taken mid-mining under the old rule continues towards `target`.
  Older saves are already rejected.
- **Remake maps** get the layers at load (`original_map.cpp:277-286,353`). Scenarios go the same way
  (`scenario_build.cpp:417`). Our `.krmap` maps require both layers. The terrain generator calls `resetGround()`
  (`terrain_generator.cpp:230`) and places no deposits (no `setDeposit` in it).
- A hand-authored map with `ground = Stone` or `target = height` under a stone deposit keeps stone or height after
  mining. That is what it says; no fallback.

## Signatures

`src/sim/include/kr/sim/stone_dig.hpp`
- `bool digStone(TerrainState& state, TilePos stone);` keeps its signature; new contract below.
- `stoneGroundOfCorners(...)` stays (renderer). **Remove** `stoneGroundKind` from the header: only the derivation needs it.

New internal header `src/sim/src/dig_ground.hpp` (shared by stone and coal):

```cpp
// Sum of the stone stages on the up to four tiles around the vertex; 0: no stone touches it.
[[nodiscard]] std::int32_t stoneUnitsAt(const Terrain& terrain, std::int32_t x, std::int32_t y) noexcept;
// Sets each corner of the spent tile to Stone while stone still touches it, else to its ground. The mine-site
// bits of the 8 tiles around are kept. Call after the tile's deposit is removed.
void uncoverGround(TerrainState& state, TilePos tile);
```

`src/sim/include/kr/sim/terrain.hpp`
- `TerrainView`: add `std::span<const std::uint8_t> ground; // TerrainKind under a mountain or deposit` **last**, and
  append `m_ground` in `Terrain::view()` (`:271-274`, positional braces; the only construction of a `TerrainView`).

Scenario vocabulary (missing: a mine place cannot be asserted)
- `enum class ScenarioMineSite : std::uint8_t { None, Iron, Gold, Both };` (the values equal the `kMineSite*` mask) and
  `std::optional<ScenarioMineSite> mineSite;` in `ScenarioTileExpect` (`scenario_file.hpp:434-487`).
- One row `"mineSite"` in `scenario_expect_table.cpp`, modelled on `lock` (`:1200-1204`), names beside `:72`, the
  `static_assert` beside `:55`; a README row in `tests/data/scenarios/README.md` (table at `:406-428`).
- Height needs none: `seenHeight` reads the live vertex in classic fog (0..255 sim units, tile's top-left vertex;
  other corners through the neighbouring tile). `ground` needs none: scenarios cannot author it.

## Rule

`digStone`, same early returns as `stone_dig.cpp:69-72`:
1. For each corner, **before** touching the deposit: `r = stoneUnitsAt(corner)` (>= 1, the dug tile counts).
2. Lower the stage; at stage 1 remove the deposit and call `uncoverGround`.
3. Each corner: `d = target - height; step = (2 * |d| + r) / (2 * r); height += sign(d) * step` (half away from zero).
   `r == 1` lands on `target`. No neighbour flatten, and House locks do not hold a corner back (as today).

`digOre`, coal stage 1 (`ore_dig.cpp:71-77`): `setDeposit(none)`, then `uncoverGround`. Iron and gold unchanged.

`uncoverGround`, the mine-place rule: `setVertexKind` zeroes `mineSite` on the 4 tiles around every changed vertex
(`terrain.cpp:50-58`). So read `mineSiteAt` of the 8 on-map neighbours first, write the kinds, then
`state.setMineSite` them back. The dug tile's own bits are not restored: its ground is no longer ore. Remake parity:
there a coal dig replaces only the dug tile (`KM_Terrain.pas:3739`) and the mine test is computed live per tile
(`:1226-1272`). Tile base overrides stay cleared, as today.

This also covers **spent stone**, which clears mine places the same way. ADR and notes name only coal; Remake's stone
transitions skip mountain tiles (`KM_Terrain.pas:3582`), so keeping them is the consistent choice.

## Mine-place rule in `content`

`mineSiteFromCorners` (`mine_sites.hpp:19`, `mission_terrain.cpp:19-41`) is used by the importer
(`mission_terrain.cpp:932`, result applied at `original_map.cpp:344`) and by the editor stroke
(`mapdoc/src/document.cpp:107`). **The match never calls it** and `sim` cannot link `content`: a match reads the stored
byte (`build_query.cpp:97`). F6 preserves bytes and recomputes nothing. No change in `content` rules or `mapdoc`.

## Walk limit (measure, then decide)

The ADR asks: measure on the installed maps; if a hit makes a walkable tile unwalkable, hold back that move, never at
`r == 1`. Without the neighbour flatten this can happen to any tile of the 3 x 3, above all the mason's stand tile
`{x, y + 1}`.

Measure with a temporary, uncommitted case (needs `KR_KAM_REMAKE_DIR`): for every installed map, load with mission
rules, mine all stone one hit at a time in several orders (row order, reverse, seeded shuffles); after each hit count
3 x 3 tiles that could be walked before and not after, split by "a moved corner had r > 1" and "stand tile". The test is
the one in `terrain_flatten.cpp:56-61`:

```cpp
const TileSurroundings tile = tileSurroundings(terrain, x, y, HeightScale::Terrain);
return (computePassability(tile, rules) & passabilityBit(Passability::Walk)) != 0;
```

Zero with `r > 1`: no hold-back, say so in the return. Otherwise: apply the four moves, and while a previously walkable
3 x 3 tile is unwalkable, restore the moves of its corners that had `r > 1` (fixed corner order, deterministic).

## Renderer

`terrain_appearance.cpp:479-488` guesses from the tile below. Replace with the dug tile's own ground, dropping the
`y + 1 < view.height` guard:

```cpp
if (deposit->resource == data::DepositResource::Stone && deposit->stage == 1) {
    // cornerKinds() order is TL, TR, BR, BL; the same for view.ground
    ground = sim::stoneGroundOfCorners(g[BL], g[BR], g[TL], g[TR]);  // mixed grounds: Grass
}
```

- `SeenTerrainView::view` starts from `world.terrainView()` (`seen_view.cpp:194`), so `ground` is the live array. That
  leaks nothing: a match never changes it.
- A saved look showing the same deposit still wins (`:472-478`), so a freshly loaded map looks as before.
- The dirty rect needs no change (`terrain_renderer.cpp:475-482`): the tile now depends on its own corners only.
- The editor's display world already mirrors `ground` (`display_world.cpp:222`).

## Call sites

| What | Where |
|---|---|
| `digStone` | `house_work.cpp:440` (effect of the mason's swing), `ground_derive.cpp:52` |
| `digOre` | `house_work.cpp:905` |
| `flattenTile`, other user (stays) | `terrain_flatten.cpp:123` (building sites) |
| `stoneGroundOfCorners` | `terrain_appearance.cpp:485`, `stone_dig.cpp:62` |
| `deriveGround` | `original_map.cpp:285` |
| `Terrain::view()` | `terrain.hpp:271` |

## Steps

1. **Freeze the derivation first.** In `ground_derive_test.cpp:58-71` the expected values come from `digStone`; replace
   them with literals printed by the current code (`ground` and `target` at its 6 vertices). Run: green.
2. Move today's dig (`stone_dig.cpp:21-35,57-91`: `holdsStone`, `vertexUnderStone`, `stoneGroundKind`, `digStone` with
   `flattenTile`) into the anonymous namespace of `ground_derive.cpp` under another name. `deriveGround` output must
   not change by one byte (step 1 and `kr_map_test` guard it).
3. `dig_ground.hpp` (+ definitions in `stone_dig.cpp` or a `dig_ground.cpp` added to `sim/CMakeLists.txt`), the new
   `digStone`, the coal branch of `digOre`.
4. `TerrainView::ground`, the renderer block.
5. Scenario `mineSite` and README.
6. Tests below; the walk measurement; then golden hashes.
7. Comments: `stone_dig.hpp:10-13,21-27`, `ore_dig.hpp:22-25`, `ground_derive.hpp:8-13` (its rule is now its own, not
   "mining" of the match). Drop the `economy-g3-production.md D2/D3` references there (scout rule).
8. `deviations.md`: #114 and #115 exist (`:222-225`). Rewrite the end of #78 (`:189`, "temporary solution... own maps
   will get layers") and remove #42 from "Kierunki przyjęte, jeszcze niezrealizowane" (`:206`), now realised. Polish.

## Tests

C++ (`tests/sim`)
- `stone_dig_test.cpp`: new expected heights (`:60-73` asserts the flatten; `:128-136` becomes "a House lock does not
  stop a corner"); last dig uses `setVertexGround` instead of the stand tile (`:75-96`); shared corner stays Stone
  (`:99-112`, unchanged). Fixtures must call `resetGround()` after setting kinds and heights, or `target` is 0 and
  `ground` Grass.
- New, **any order**: a 2 x 2 stone block (stages 5, 3, 1, 2) plus one diagonal tile, `target` below `height`, two
  different grounds. Run several fixed hit orders (round robin, reverse, seeded `core::RandomStream`) until all spent;
  every run ends with `heights == target` and `kind == ground` at all touched vertices, and equal arrays between runs.
- `ore_dig_test.cpp:48-64`: corners take `ground` (set Snow on one, Dirt on the rest), a corner shared with a stone
  tile stays Stone, mine sites on a neighbour survive, the dug tile's own go.
- `ground_derive_test.cpp`: literals from step 1.

Scenarios (`tests/data/scenarios`)
- New `quarry_dig_sinks.json`: two adjacent stone tiles with legend `height`; `seenHeight` at start, after the first
  hit and after the last (record the values from a run); add `saveAt` in the middle of mining. The general file test
  already checks same-seed hash equality and save/load (README `:468-470`).
- New `coal_mine_keeps_mine_place.json`: coal tile `{"tile": 152}` (stage 1, as in `coal_mine_shared.json`) beside
  iron-minable `{"tile": 168}` tiles (as in `iron_mine_last.json`), coal mine and miner. At 0: neighbours
  `"mineSite": "iron"`; after the dig: `"deposit": "none"`, neighbours still `"iron"`. Check it fails without the
  restore.
- Existing `quarry_dig*.json` and `coal_mine_*.json` should pass unchanged (inference: the derived ground equals what
  the old dig wrote there). A failure is a finding, not a value to edit blindly.

Golden hashes (`tests/content/{mission,terrain_edit,terrain_work}_golden_hashes.hpp`): run; record anew only those
that differ, after confirming the run mines stone or coal there.

## Done when

- `tools/kr.ps1 format`, warning-free build, green `sim`, `content` (scenarios, golden), `render` tests.
- `deriveGround` gives the same arrays as at 5a8fc5d3.
- Any hit order ends on `target` and `ground`; a mine place beside spent coal or stone stays.
- Walk measurement reported, hold-back built if it showed `r > 1` breaks.

## Seam

One agent. If the measurement calls for the hold-back and budget runs short, that is the only piece worth splitting
off: the rest leaves `main` green without it (no hold-back = the plain ADR rule).

## Where ADR, notes and code disagree

- "Imported maps store `Dirt`, so they look as before" (`map-format.md:214`, ADR `:15`) holds only for vertices touching
  no stone tile. A vertex shared by coal and stone has the stone's ground (`ground_derive.cpp:33-66`), and while stone
  remains it now stays `Stone`; today coal writes `Dirt` in both cases (`ore_dig.cpp:76`).
- Only coal is named for keeping mine places (`map-format.md:242-244`); the last stone hit clears them too.
- The F6 row lists too few files: add `terrain.hpp`, `stone_dig.hpp`, `ground_derive.cpp`, the scenario vocabulary.
- `map-format.md:219` "94 -> 95" is F5's; F6 changes match behaviour with no version of its own (see above).
- `map-format.md:191` "Only mining" reads the layers: after F6 the renderer reads `ground` too.
- `economy-g3-production.md` D3 (flatten and stand-tile ground) goes stale; for `doc-writer`.
- Line references in the notes (`stone_dig.cpp:57-88`, `terrain_appearance.cpp:482-487`) still match.
