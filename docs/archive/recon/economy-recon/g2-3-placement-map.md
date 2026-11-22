Pinned to main c30368f. G2-3 placement query: code places and spec checklist. Not updated afterwards.

Sources: construction note `economy-g2-construction.md` (CN) §2 P5-P13, §7; ADR-0018 §6; UI note `economy-g2-build-ui.md` W1/W2; research PL `docs/research/kam-remake/economy-construction-placement.md`. Paths under `D:\Projekty\KamReimagined\`; sim headers `src/sim/include/kr/sim/`.

## 1. Places in current code

| Need | Place | Notes |
|---|---|---|
| Tile accessors | `terrain.hpp:137-154` `Terrain::heightAt(vx,vy)`, `kindAt(vx,vy)` (vertex), `objectAt/overlayAt/lockAt/tileBaseAt(x,y)` (tile) | Heights are 0..255 in Terrain scale; `remakeHeightOf(h)` (`passability.hpp:46`) = Remake units. `World::terrain()` `world.hpp:124` |
| Bounds | `Terrain::containsTile/containsVertex` `terrain.hpp:114,125`; `width()/height()` | No inset helper exists (grep "inset" in `src/sim` empty): write `x>=1 && x<=w-2` locally. PL: inset 1 means `1+1<=X<=mapX-2` in Remake 1-based = 0-based `1..w-2` (verify at test time against the first column) |
| Corner order | `TileSurroundings::cornerHeights` `passability.hpp:114`: NW, NE, SE, SW (clockwise); `tileSurroundings(terrain,x,y,scale)` `passability.hpp:133`, `passability.cpp:147` | Remake p1..p4 = [0],[1],[3],[2]: p1 TL, p2 TR, p3 BL, p4 BR |
| Slope | `heightAllowsWalking(corners, scale)` `passability.hpp:124`, `passability.cpp:105-115`; constants `kWalkStep=25`, `kWalkStepWide=50` `passability.cpp:10-11`; local `stepBelow(a,b,t)` = `abs(a-b)<t` `:13`; `inRemakeUnits` `:17` (anonymous namespace) | Hard-coded. Add a parameterised `slopeBelow(corners, scale, limit)` in the same file, keep `heightAllowsWalking` as `slopeBelow(...,25)`. Pairs: (h1,h2) (h3,h4) (h3,h1) (h1,h4) narrow; (h4,h2) right side, (h3,h2) anti-diagonal wide (2x). Limits 18/36 and 25/50 |
| Kind flags | `KindFlags` `passability.hpp:51-55` (Walkable 1, Water 2, Sand 4, Soil 8); `kTileBaseFlagsMask = 0x0F`, `isValidTileBase` forbids `0x30` `terrain.hpp:53-57`; `tileHas` (3-of-4 corners rule, lava/abyss veto, optional 2-corner allowance) `passability.cpp:37-51`, `derivedBase` `:21`; `PassabilityRules::kindFlags/impassableCorner` `:85-91` | `tileHas` is in an anonymous namespace: G2-3a needs it exposed or a sibling strict one. Roadable accessor "to be added by G2-3a": likely `kKindRoadable = 0x10` next to `passability.hpp:55`, strict test (veto by any water/swamp/ice/lava/abyss corner, >=3 roadable corners) next to `tileHas` in `passability.cpp`, exposed in `passability.hpp`. Soil (corn/wine, "strict-less corner rule") = `tileHas(..., kKindSoil, allowTwoCorners=false?)`: check PL `TileGoodForField` against `tileHas` before reuse; wolf uses the same call `passability.cpp:134` |
| `allBlocked` | `PassabilityRules::allBlocked(object)` `passability.hpp:71`, `passability.cpp:97` (arrays of 256) | Used `passability.cpp:122`. Safe for any uint8 incl. `kNoObject`=255 (array 256) |
| `canBeRemoved` | Only `TreeRules::canBeRemoved(object)` `tree_growth.hpp:84` (array `:96`, filled from `MapElement` in `tree_growth.cpp:25,111`); source field `data::MapElement::canBeRemoved` `map_elements.hpp:44` | Add `canBeRemoved` to `PassabilityRules` (ctor `passability.cpp:70-83` already iterates the same span; members `passability.hpp:82`). `World::passabilityRules()` `world.hpp:225`. Object 63 override is in the data reader. Per-id values unverified (CN §11.2) |
| Object "none" | `Terrain::kNoObject = 255` `terrain.hpp:97` | "absent or canBeRemoved" = `obj==kNoObject \|\| canBeRemoved(obj)` |
| Locks | `enum class TileLock` None, House, Fenced, Digged, RoadWork, FieldWork `terrain.hpp:35-42` (RoadWork/FieldWork already present) | Rule "Fenced/Digged/House in 3x3" = those three values only |
| Overlays | `enum class TileOverlay` None, Dig1-4, Road `terrain.hpp:19-26` | Road plan: overlay != Road; field plan: overlay not Road and not Dig4 |
| Field registry | `World::fields()` `world.hpp:145`, `fieldAt(TilePos)` `:147`, impl `world.cpp:687`; `FieldEntry{tile,kind,stage}` `:46`; `FieldKind` Corn, Wine `:42` | "Not a field" for P6 and F7 = `!fieldAt(tile)` |
| `houseAt` | `World::houseAt(TilePos)` `world.hpp:165`, impl `world.cpp:648` (early-out on locks `kFootprintLocks` `world.cpp:72`, then linear scan with `forEachPlanTile` `:36`) | Finished houses only today. ADR-0018 §5: works through Fenced/Digged/House, same scan |
| Footprint | `data::forEachFootprintTile(type,x,y,visit(FootprintTile,HousePlanTile))` `house_footprint.hpp:29`; `entranceTile` `:42`; `tileBelowEntrance` `:47`; `footprintBounds` `:53`; `anchorOfEntrance` `:67` | Anchor = plan tile `[3][2]`; tile = `(x+col-2, y+row-3)`. Plan values None/House/Entrance `house_types.hpp:54`; 4x4 `:46` |
| House type data | `World::houseTypes()` `world.hpp:161` -> `HouseTypeTable::types[type]` (`HouseTypeDefinition` `house_types.hpp:75`: `plan`, `mine` (`MineKind::None/Iron/Gold`) `:82`, `maxBuilders`, `releasedBy` `:91-93`) | Mine seam: `type.mine != MineKind::None` -> return a "mine not supported yet" result (G2-3b) |
| Hands, alliance | `kMaxPlayers = 27` `house.hpp:15`; `World::alliance(hand, other)` `world.hpp:112` -> `Alliance::Ally/Enemy` `combat_policy.hpp:17`; hand ids are `uint8_t`, `kNoHand=255` `command.hpp:83` | "Allied incl. own": `alliance(hand, other)==Ally` from the issuer's side (PL `H:424`); `alliance` returns Ally for hands >= kMaxPlayers, so guard the hand range |
| World members | `world.hpp:760-789`: `m_terrain`, `m_passabilityRules`, `m_houses`, `m_fields`, `m_events` | New state later (plan pools, G2-4; hand locks, G2-5) goes next to `m_fields` (`:784`) and into `World::visit` (save version `world_save.hpp`, `kWorldSaveVersion`). G2-3 adds no state |
| Events | `world_event.hpp:19-122`; `WorldEvent` variant `:120-122` (last: `HouseExhausted`); read via `World::lastEvents()` `world.hpp:410`; `m_events` never saved or hashed | `PlanRejected`/`PlanPlaced` do not exist. Add structs (hand, type, x, y) and append to the variant. Emitted from command apply (G2-4); the query itself is `const` and emits nothing |
| Commands | `command.hpp:78-80` variant; codec index `command_codec.hpp`; `World::enqueue(hand, cmd)` `world.hpp:98` | `PlaceHousePlan` is G2-4 (command + codec) |
| Mission checks | `game/src/mission_terrain.cpp:344` `placeProblem` (script rules) | Stays separate (looser) |

## 2. Spec checklist (house plan, per footprint tile; marker query)

Candidate = (hand, type, anchor x,y). Every tile of `forEachFootprintTile` (values 1 and 2) must pass. Not checked: units on the tile, existing road, ownership, road access, builder reachability, non-allied plans (PL §1 "does NOT block").

| # | Rule (house, non-mine) | Number |
|---|---|---|
| T1 | tile inside map, inset 1 | `1..w-2`, `1..h-2` |
| T2 | tile roadable, strict (G2-3a bit, vetoes: water, swamp, ice, lava, abyss) | |
| T3 | not a field (`fieldAt`) | |
| T4 | `lockAt(tile)==None` | |
| T5 | no Fenced/Digged/House lock in the 3x3 around the tile | radius 1; neighbours off the map count as unlocked |
| T6 | object absent or `canBeRemoved` | `allBlocked` irrelevant for houses |
| T7 | slope: limit 18 (`hpBuilding`), pairs as in section 1; right side and anti-diagonal `<36` | strict `<` |
| T8 | K2 seam: `handUnlocked(hand,type)` default true (G2-5); fails the whole candidate, no marker | CN K2 |
| H1 | revealed(tile), constant true (phase 4) | hook inside the query |
| H2 | no own or allied field/road plan on the tile (`planAt`, G2-4 seam, default none) | |
| H3 | no own or allied house plan on the tile or in its 3x3 | |
| Mine | other rule P8: ore, inset 1, no House lock in 3x3, lock None, slope `<25`; seam only | G2-3b |

Other plans: road P9 = inset 0, roadable strict, object not `allBlocked`, lock None, overlay != Road, slope `<25` (25/50), plus H2 and own/allied house plan on tile (`H:1007-1017`: no own field/road plan, no own house plan, no allied plan). Corn/wine P10 = soil rule, object not `allBlocked`, lock None, overlay not Road/Dig4, not a field, slope `<25`, plus the same hand check; a different kind on an existing plan is refused. Plans of a non-ally can share the tile.

### Marker pass (P13, PL §1 table; Remake `T:3048-3120`, `H:1881-1949`)

| Id | Constant | Meaning |
|---|---|---|
| 0 | outline | footprint tile OK (cyan wire quad) |
| 481 | entrance | entrance tile OK |
| 479 | block | footprint tile failed; also neighbours (below); also footprint tiles outside inset 1 |
| 482 | block-entrance | entrance tile failed |
| 480 | block-mine | mine footprint tile failed |

Order, per candidate:
1. Terrain pass, per footprint tile: OK -> outline (entrance -> 481); failed -> 479 (entrance 482, mine 480). A failing tile also marks each of its 8 neighbours that has a Fenced/Digged/House lock with 479 (also for mines). First non-outline mark on a tile wins.
2. Hand pass, replaces any earlier mark: fog (not revealed) -> block; own or allied field/road plan on the tile -> block; own or allied house plan in the 3x3 -> block, which also marks that neighbour.
3. The entrance tile may carry two marks (later replaces earlier); off-map tiles are not drawn.
4. Command check = same predicate: valid only if no footprint tile has a block kind (consistency test CN §10 item 20: marker query all-OK iff `PlaceHousePlan` accepted).

Mapping to implement: `struct PlacementMarker {TilePos tile; MarkerKind kind;}` with kinds Outline, Entrance, Block, BlockEntrance, BlockMine (ids map to GUI sprites in game/UI, not in sim). Open: whether a neighbour mark outside the footprint is part of validity (no: only footprint tiles decide; PL "click rejected if any tile is bad").

## 3. Seams

| Seam | Default now | Replaced in |
|---|---|---|
| `planAt(tile)` (house/field/road plan, hand) | "no plans" (returns none) | G2-4 (plan pools P1-P3) |
| `houseUnlocked(hand,type)` | unlocked | G2-5 (K1-K4) |
| `revealed(hand,tile)` | constant true | phase 4 |
| roadable | G2-3a bit | G2-3a |
| mine rule | not supported (reject or Block-mine) | G2-3b |
| `canBeRemoved` in `PassabilityRules` | added by G2-3 | |

Suggested shape (non-binding): free functions in `kr/sim/build_query.hpp` taking `const World&`: `markHousePlan`, `canPlaceHousePlan`, `canPlanRoad`, `canPlanField(kind)`, `planAt`, `houseAt` (the latter re-exported or thin). `src/build_query.cpp`; register in `src/sim/CMakeLists.txt` (source list around `:32-38`) and `tests/CMakeLists.txt`.

## 4. Test support

- No placement helper or fixture exists. Sim tests build a world by hand: `Terrain(24,24)` (flat grass, height 0, no objects) + local `houseTypes()` (3x3 plan with `plan[3][1]=Entrance`, id 0) + local `passabilityRules()` reading `KR_TERRAIN_ASSETS_DIR/terrain_kinds.json` with an empty `std::array<data::MapElement, kMapElementCount>` (`tests/sim/house_work_test.cpp:41-94`; same helper copied in `interaction_test.cpp:43`, `combat_*_anchor_test.cpp`). `World(Terrain, seed, houseTypes, units, rules, treeRules, houseEconomy, fieldStages)` `world.hpp:87`; `world.insertBuiltHouse(type, owner, x, y)` for a locked house; `insertMissionField(tile, kind, stage)` needs `fieldStages`.
- For a placement test set tile state on `Terrain` before moving it into `World` (`setVertexHeight/Kind`, `setTileObject/Overlay/Lock`, `setTileBase`) or use `insertBuiltHouse` for locks. Rules with objects need a `MapElement` array with `canBeRemoved`/`allBlocked` set per test (no real per-id dump yet). Slope tests need heights in Terrain scale (Remake x 1.7, `remakeHeightOf`), e.g. 17 and 18 Remake units = 29 and 31 (round(h*17/10)); pick values so `remakeHeightOf` gives the intended numbers. Needs the roadable bit from G2-3a on the tile base or kind table.
- Scenario files cannot express placement: `ScenarioFile` (`src/data/include/kr/data/scenario_file.hpp:200`) has terrain grid (legend: tile, height, object), `roads` tiles, houses, units, groups, orders (Walk, Halt, Formation, AttackUnit, AttackHouse, Storm), expects on group/unit/house/area (trees, saplings). No plan or place command, no lock/overlay/field setup, no expectation on acceptance, events or markers. The loader is `src/game/src/scenario.cpp` (roads `:130`). Adding vocabulary (place-plan order, expect planned/rejected) belongs to G2-4 (it needs the command); the query test of G2-3 is a plain Catch2 case in `tests/sim/` (per CLAUDE.md, a scenario is preferred where expressible, so this is the stated exception until G2-4).
- Registered tests: `tests/CMakeLists.txt` (no match for field registry tests found by grep; check the file list when adding `build_query_test.cpp`).

## 5. Gaps and contradictions

1. PL and CN write corners as TL, TR, BL, BR; code order is TL, TR, BR, BL. Mapping in section 1; wide pairs are (BR,TR) and (BL,TR).
2. `kTileBaseFlagsMask` is `0x0F` and `isValidTileBase` forbids `0x30` (`terrain.hpp:53-57`); G2-3a plans `0x1F` and forbids only `0x20`. Until it lands, no Roadable bit; G2-3 must not start before it (or use a stub: kind-table walkable).
3. The `PassabilityRules` kind table has no `roadable` key; for tiles without a base override (`derivedBase`) the roadable flag must come from the kind table too, else new or edited tiles are never roadable.
4. CN K2 says Remake has no unlock check on the command path; the query includes it anyway (seam T8).
5. Map inset 1 convention (0-based) is derived, not stated in PL; confirm with a test at the map edge (tile x=1 passes, x=0 fails).
6. `canBeRemoved`/`allBlocked` per-id values unverified (CN §11.2): tests must set them synthetically.
7. `houseAt` is a linear scan; sites (G2-4+) will call it from the query per tile (up to 16 + 8 neighbours): a hot-path concern for later, not G2-3.
