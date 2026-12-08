# B-075 mapping: crop fields block wolves and crabs in play

Slice size: **~420 read / ~150 write** (lines; ~12k tokens read, fits the 150k budget with margin). One slice, sim
(opus per contract: sim). Seam if it grows: (1) vocabulary `passable` + scenario first, (2) the sim change.

## 1. Remake behaviour (Observable)

| Question | Answer | Source |
|---|---|---|
| Which units are blocked | Only the two animals with their own passability: wolf (`tpWolf`) and crab (`tpCrab`). Walking units (`tpWalk`) are not affected by crop. Wolf unit maps to `tpWolf`, crab to `tpCrab` | `src/terrain/KM_Terrain.pas:3821-3837`, `src/res/KM_ResUnits.pas:326` |
| Corn | any corn tile blocks: the test is the tile's terrain flag `Corn` plus no overlay, independent of age/stage (sown, grown, cut stubble all count) | `KM_Terrain.pas:1652-1662` |
| Wine | wine tile blocks: terrain flag `Wine`, no overlay, and a wine object present (`ObjectIsWine`) at every stage 0-3 | `KM_Terrain.pas:1679-1691` |
| Not blocked | a field plan not yet worked (no terrain change), a tile with a road/dig overlay (not a field by the test above) | `KM_Terrain.pas:1661, 1689` |
| Crab also off roads/digs | already in ours (`roadLike`) | `KM_Terrain.pas:3824` |

Verbatim (`KM_Terrain.pas:3821-3837`):

```pascal
    if TileIsSand(aLoc)
      and not gMapElements[Land^[aLoc.Y,aLoc.X].Obj].AllBlocked
      //TileLock checked in outer begin/end
      and not (Land^[aLoc.Y,aLoc.X].TileOverlay in ROAD_LIKE_OVERLAYS)
      and not TileIsCornField(aLoc)
      and not TileIsWineField(aLoc)
      and CheckHeightPass(aLoc, hpWalking) then //Can't crab on houses, fields and roads ...
      AddPassability(tpCrab);

    if TileIsSoil(aLoc.X,aLoc.Y)
      and not gMapElements[Land^[aLoc.Y,aLoc.X].Obj].AllBlocked
      //Wolf are big enough to run over roads, right?
      and not TileIsCornField(aLoc)
      and not TileIsWineField(aLoc)
      and CheckHeightPass(aLoc, hpWalking) then
      AddPassability(tpWolf);
```

Our mapping of "is a crop field": every entry in `World::m_fields` (registry by tile, kinds Corn and Wine, all ages and
stubble). Our registry entry is erased when a road or a house dig removes the field, which matches Remake's overlay
rule. The field plan is a separate pool (`m_fieldPlans`), so a plan does not count, as in Remake.

Side effect (Internal, same as Remake): `tree_growth.cpp:117` asks `Passability::Wolf` to decide where a tree may be
planted, so crop tiles also stop planting there. Remake does the same since it reads the same tpWolf flag. Check
scenarios `woodcutter_plant.json` and goldens for fields near planting (none use wolf/crab: Grep of
`tests/data/scenarios` for wolf/crab found no file).

## 2. Our code today (verbatim excerpts)

`src/sim/src/passability.cpp:184-193` (the checks exist, the input is never set):

```cpp
        if (open && gentle && !tile.cropField && tileHas(tile, base, kKindSoil, false, rules)) {
            mask = static_cast<PassabilityMask>(mask | passabilityBit(Passability::Wolf));
        }
        ...
        if (open && gentle && !roadLike && !tile.cropField && tileHas(tile, base, kKindSand, false, rules)) {
            mask = static_cast<PassabilityMask>(mask | passabilityBit(Passability::Crab));
        }
```

`src/sim/src/passability.cpp:207-223` (`tileSurroundings`, reads Terrain only; no cropField line):

```cpp
    TileSurroundings tileSurroundings(const Terrain& terrain, std::int32_t x, std::int32_t y,
                                      HeightScale scale) noexcept {
        TileSurroundings tile;
        ... corners, heightScale, object, overlay, lock, base, deposit ...
        return tile;
    }
```

`src/sim/include/kr/sim/passability.hpp:144` `bool cropField = false; // corn or wine field ...` and `:172-173` doc
"No crop fields yet: sim has none." (stale after the fix).

`src/sim/src/walk_connect.cpp:119-128` (the only place `tileSurroundings` feeds the cache):

```cpp
    bool PassabilityCache::recomputeTile(const Terrain& terrain, const PassabilityRules& rules,
                                         std::int32_t x, std::int32_t y, HeightScale scale) {
        const std::size_t tile = index(x, y);
        const PassabilityMask flags = computePassability(tileSurroundings(terrain, x, y, scale), rules);
```

`src/sim/include/kr/sim/walk_connect.hpp:53-66` documents the cache as "Derived from a Terrain and the rules, so
never saved or hashed: owners rebuild it after a load." and `rebuild(terrain, rules, scale)` /
`update(terrain, rules, rect, scale)`; members at `:102-107` (`m_flags`, `m_diagonalBlocked`, `m_areas`).

Registry: `src/sim/src/world_fields.cpp:114-130` (`setField`: the one insert/overwrite point, adds
`TerrainDirtyMask::Field` at the tile to `m_tickDirty`) and the two erase sites:
`src/sim/src/build_dig.cpp:88-94` and `src/sim/src/build_field.cpp:248-254` (each does `m_fields.erase(field)` then
`m_tickDirty.include(..., TerrainDirtyMask::Field)`). No other erase or insert of `m_fields` exists (Grep).

Passability updates after a field change already happen, so nothing new has to be scheduled:
- Corn finished: `build_field.cpp:109-119` `setField(...)` then `refreshFieldWork(tile)` which runs
  `m_passability.update(m_terrain, m_passabilityRules, roadRect(tile))` (`build_field.cpp:67-70`).
- Mission/scenario fields: `placeField`/`insertMissionField` -> `setField` only marks `m_tickDirty`; the pass at
  `world.cpp:1016-1023` (`if (!dirty.empty()) m_passability.update(... dirty.rect ...)`) picks it up on tick 1 (the
  `Field` mask counts: `terrain_dirty.hpp:53` `empty()` is `mask == None`). Between insert and tick 1 the cache is
  stale (`world.cpp:153` `rebuildCaches()` runs in the constructor before any field exists). Tests that read passability
  before tick 1 would see no crop; fine, but the doc comment should say so, or `setField` can update at once.
- Road/dig removing the field: both erase sites are inside a step whose later `m_passability.update`
  (`build_dig.cpp:101`, `refresh()` in the road step) covers the 3x3.

## 3. Save and hash

- Passability is derived, never saved or hashed: `walk_connect.hpp:53-54`. On load `World::visit` builds a fresh
  `World`, reads the fields incl. `m_fields`, then `loaded.rebuildCaches()` (`world_save.cpp:535-537`) ->
  `m_passability.rebuild(m_terrain, m_passabilityRules)` (`world.cpp:156-157`). So once `rebuildCaches` feeds the
  registry into the cache, a load restores the crop mask with no saved field. **No save-format change.**
- The hash: passability is not hashed, but unit positions are, so a scenario or mission run with fields and animals
  changes its state hash (wolves/crabs now avoid fields). No such scenario exists (no wolf/crab in
  `tests/data/scenarios`); `tests/sim/animal_test.cpp`, `tests/sim/passability_test.cpp`,
  `tests/content/mission_units_test.cpp`, `tests/sim/world_save_test.cpp` mention wolf/crab: re-run them; the
  determinism run on a real mission (risk audit) may show a hash change because mission animals now walk around fields.
- Mission import already avoids fields at placement with its own scratch cache (`mission_terrain.cpp:87-91`,
  `mission_units.cpp:152`); unchanged by this slice.

## 4. Minimal change (recommendation)

Keep `Terrain` untouched (it is saved). The cache owns a derived per-tile crop byte vector:

1. `walk_connect.hpp/.cpp`: member `std::vector<std::uint8_t> m_cropField`; `rebuild(terrain, rules, scale,
   std::span<const std::uint32_t> cropTiles = {})` assigns it zeroed to the map size, sets the given tile indices,
   then recomputes; new `void setCropField(TilePos tile, bool crop) noexcept`; `recomputeTile` sets
   `surroundings.cropField = m_cropField[tile] != 0` after `tileSurroundings(...)`. The defaulted span keeps
   `mission_units.hpp:100` and every other `rebuild`/`update` caller unchanged.
2. `world.cpp rebuildCaches`: pass the tile indices of `m_fields` (already sorted by tile).
3. `world_fields.cpp setField` and the two erase sites: `m_passability.setCropField(...)` next to the existing
   `m_tickDirty.include(..., Field)` (the update pass that follows reads it).
4. Update the stale comment `passability.hpp:172-173`.

Optional: a debug assert that the crop vector equals the registry (like the other cache checks at `world.cpp:1044-1051`).

## 5. Scenario vocabulary (ADR-0017)

Critical test: wolf and crab never enter a corn or wine field tile in any stage; stay out after a save and load (the
common checks `README.md:429` already do replay and mid-run save/load for every scenario file).

| Need | Exists? | Source |
|---|---|---|
| unit `type: wolf` / `crab` in `units[]` | yes (non-warrior types allowed) | `tests/data/scenarios/README.md:128`, `assets_src/units/units.json:31,35` |
| `fields[]` with kind/age/stubble at start | yes | `README.md:85-89` |
| tile conditions `field`, `fieldStage`, `fieldAge`, `lock`, `overlay` | yes | `README.md:387-390`, `scenario_expect_table.cpp:1128-1149` |
| unit `inside` / `onTile` with `during` | yes | `README.md:315-316` |
| tile condition on passability (`passable: {wolf: false}`) | **no** | grep of README and `scenario_expect_table.cpp` |

A scenario can be written with existing words only: a soil (wolf) or sand (crab) strip fenced by field tiles and a
wolf inside, `unit inside` `during` the whole run. That depends on the animal's random walk and is weak. Recommended:
add one tile condition `passable` (names `walk`, `wolf`, `crab`, `fish`; value true/false) reading
`World::passability().passable` - about 15 lines in `scenario_expect_table.cpp` (pattern of the `lock` row at
`:1128-1132`, a bool as `explored` at `:1076`), one row in `README.md`, one parser error-case row at `README.md:493`
if a name list is added. Then `field_blocks_wolf_crab.json` pins immediately: field tile `passable wolf false` at tick
0 and after `fieldPlan` corn done; `passable wolf true` after a road replaces the field (`build_road_over_corn.json`
pattern, `tests/data/scenarios/build_road_over_corn.json`).

## 6. Measured reads and writes (lines)

| File | Read | Write |
|---|---|---|
| `src/sim/include/kr/sim/walk_connect.hpp` (110) | 55-108 | ~12 |
| `src/sim/src/walk_connect.cpp` (139) | 85-139 | ~15 |
| `src/sim/src/passability.cpp` (249) | 165-223 (already excerpted above) | 0 (comment in hpp only) |
| `src/sim/src/world.cpp` (1067) | 150-175 | ~8 |
| `src/sim/src/world_fields.cpp` (224) | 110-132 | ~3 |
| `src/sim/src/build_dig.cpp` (171) | 85-95 | ~2 |
| `src/sim/src/build_field.cpp` (340) | 245-257 | ~2 |
| `src/content/src/scenario_expect_table.cpp` (1238) | 1060-1140 | ~15 |
| `src/content/include/.../scenario_file.hpp` TileExpect | ~40 | ~3 |
| `README.md` (scenarios) | 380-400 | ~2 |
| new `tests/data/scenarios/field_blocks_wolf_crab.json` | 0 | ~60 |
| `tests/content/scenario_file_test.cpp` | ~30 | ~10 (parser error case, only if the name list gets one) |
| **Total** | **~420** | **~130-150** |

Unverified: where `TileExpect` is declared (`scenario_file.hpp` assumed, `explored` is at `:441`) and the parser
registration (`scenario_parse_expect.cpp`) of a new tile key; the implementer reads those (~60 lines more).
