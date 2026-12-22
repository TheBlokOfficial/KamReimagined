# Editor gaps: mine sites, silent add/remove, ground under deposits

Follows [brushes-undo.md](brushes-undo.md). Code pinned to commit `d03b9000`. Reference paths are under
`D:\Projekty\kam_remake_ref` (r16397). "Inference" and "unverified" mark what was not read or measured.

## 0. Conclusions

| Topic | Recommendation | Runner-up |
|---|---|---|
| Mine sites | Sim derives the two bits from corner kinds whenever a kind changes; importer keeps its rule | Mine-site brush painting the existing layer |
| Silent add/remove | Keep `World` as the editor's state; add five small writers (section 2.4) | Rebuild `World` from the map document after each entity edit |
| Ground under deposit | Per-vertex `underKind`, 0 = today's rule | Per-tile byte |

## 1. Mine sites

### 1.1 How it works

- Placement reads one stored byte per tile, `mineSiteAt` (bits iron, gold), for every footprint tile; it also wants
  no lock, no house around, a removable or no object, and mine slope (`src/sim/src/build_query.cpp:97-105,172-194`).
  It never reads the deposit (`src/sim/include/kr/sim/terrain.hpp:64-67`).
- The byte is real sim state (saved, validated: `src/sim/src/terrain.cpp:137,150-151`). Only the mission importer
  writes it (`src/content/src/original_map.cpp:308-312`); the map-only loader and the test generator write none
  (`original_map.cpp:256-271`, `src/sim/src/terrain_generator.cpp:226`).
- Import rule (`src/content/src/mission_terrain.cpp:890-912`): the base tile is flagged minable in `tiles.json` and
  unrotated, OR both top corners are ore (iron/iron mount, or gold/gold mount) and both bottom corners are roadable
  kinds. So the data is both from the tile and from the kinds.
- A kind change clears the bits of the 4 tiles around the vertex (`terrain.cpp:42-63`, contract
  `terrain.hpp:226-228`). `TerrainState::setKind` recomputes nothing (`src/sim/src/terrain_state.cpp:21-28`). Painted
  and generated mountains therefore carry no site. The same happens in a match when coal or stone mining rewrites
  kinds (`src/sim/src/ore_dig.cpp:73-77`, `stone_dig.cpp:80-87`).

### 1.2 What Remake does

- Nothing is stored: `TileGoodForIronMine/Gold` is evaluated on demand from the current tile and corners
  (`src/terrain/KM_Terrain.pas:1226-1272`).
- Its editor brush writes real edge tiles: a two-corner transition puts the table tile and its rotation on the tile
  (`src/terrain/KM_TerrainPainter.pas:697-773`). A horizontal edge with the mountain above gives an unrotated minable
  tile, so a painted mountain is minable without any extra step. With a mask style selected the base tile is not
  replaced (`:767`).
- In `data/defines/tiles.json` almost every `IronMinable`/`GoldMinable` tile has corners [ore, ore, ground, ground]
  (e.g. ids 167-175, 257, 262), which the corner half of the rule already covers. Exceptions with one top corner not
  ore exist (505, 537, 538, 543, 544); painting cannot produce them.

### 1.3 Our look for a painted edge

`lookFromCorners` picks the combo tile for two kinds when the pair is in the table
(`src/render/src/terrain_appearance.cpp:283-301,346-378`). The table has iron and gold mounts and ores over grass,
coast sand, grass-sand, grass-dirt, dirt, snow (`assets_src/terrain/terrain_transitions.json:36-51,68-84`), so a
painted horizontal edge draws the same tiles Remake calls minable (inference: rotation not traced). Other lower kinds
(e.g. moss) draw as a soft mask: minable by kinds, without the familiar edge picture. All those ground kinds are
`roadable` in `assets_src/terrain/terrain_kinds.json`; stone, abyss and the mountains are not.

### 1.4 Variants

| | A. Derived from kinds (slope at query time) | B. Explicit layer painted by the editor | C. Tile picked at transition time |
|---|---|---|---|
| Work | One function, called from `setKind` and a whole-map pass | Map-format field, brush, overlay, validation | Move tile choice from render into sim/data |
| Existing maps | Unchanged: imported bits stay until a kind changes | Unchanged | Changes unless the saved look is kept |
| Sim | Coal/stone mining can now create a site, as in Remake; state hashes differ in such matches | Unchanged; mining still erases sites | Sim depends on the look table |
| Saves | Same format | Same format (byte already saved) | Same or new layer |
| Look | Matches the drawn edge (1.3) | Site can disagree with the picture | Matches |
| Generator | Gets sites for free | Must compute them itself, i.e. needs A anyway | Same as A, more coupling |

**Recommend A.** Runner-up B, only if the owner wants sites that do not follow the picture. C is rejected: it breaks
"sim knows nothing of the renderer".

Shape: `std::uint8_t mineSiteOfCorners(std::array<std::uint8_t,4> kinds, const PassabilityRules&) noexcept` in sim
(corner order as `TileSurroundings`; roadable = `kindFlags(kind) & kKindRoadable`,
`src/sim/src/passability.cpp:114-116`). `TerrainState::setKind` writes it to the 4 tiles (it has the rules; `Terrain`
does not). The match command goes through the same call (`src/sim/src/world_commands.cpp:293`). The generator writes
kinds through `TerrainState` or runs one pass. Watch the corner order: it is TL, TR, BR, BL in render
(`terrain_appearance.cpp:485-487`).

Still needed for a working mine: ore deposit tiles in its ore area (`ore_dig.cpp:26-52`), painted by the deposit
brush, and a footprint edge gentle enough (`build_query.cpp:104`). The editor should overlay minable tiles.

## 2. Silent add and remove

Assumption for all of this: the editor never calls `tick()`, so there are no tasks, deliveries, plans or projectiles.

### 2.1 What exists for adding (all silent: no events, no sound)

| Entity | Call | Registrations it does | Not done, editor must |
|---|---|---|---|
| Unit | `insertUnit` (`src/sim/src/world.cpp:238-245` -> `createUnit` `:189-236`) | pool, unit count stat, occupancy, logistics dirty, current snapshot | check passability: only map bounds and a free tile are checked (`:185-187`) |
| Group | `insertGroup` (`world.cpp:247-293`) | group pool, members as above | same per member; size or columns change = remove + insert |
| House | `insertBuiltHouse` (`src/sim/src/world_houses.cpp:48-70`) | pool, footprint locks, passability, demand, unlocks, quantity/open stats, logistics | check ground and units on it; flatten, entrance road, objects (import: `mission_terrain.cpp:529-545`) |
| House contents | `addStoreWares`, `addInputWares`, `addOutputWares`, `setHouseTerms`, `placeRecruit`, `assignWorker` (`world.hpp:402-445,485`) | own | wares are add-only: lowering a value needs a new setter or house remove + insert |
| Field | `placeField` (`src/sim/src/world_fields.cpp:85-129`) | registry, crop object, growth wheel, crop passability bit, dirty mark | check soil and slope (only footprint locks and wine object are checked, `:37-55`) |
| Road | `terrainState().setOverlay(..., Road)` | passability and logistics at commit (`world.cpp:1073-1084`) | remove objects a road kills (`killObjectsByRoad` is private, `build_field.cpp:295-319`) |
| Full tree | none | - | see 2.2 |

- Validity: `checkHousePlan` also refuses a type not unlocked for the hand (`build_query.cpp:237`), so the editor
  cannot use `valid` as it is; it needs the ground verdict without the unlock gate.
- Fog: no insert stamps it; sources are diffed inside the tick (`src/sim/src/fog.cpp:370-408`). The editor runs
  without `startFog` (inference: nothing to clean).

### 2.2 Trees

`m_trees` is derived from objects only in the constructor (`world.cpp:152`, `src/sim/src/tree_growth.cpp:131-139`) and
is saved (`src/sim/src/world_save.cpp:308-320`). `terrainState().setObject` does not touch it
(`terrain_state.cpp:70-77`), so a tree written by an editor never grows and cannot be felled. `plantTree` accepts
saplings only (`tree_growth.cpp:187-203`); `fellTree` leaves a stump and emits `TreeFelled` (`:167-185`). This settles
the point left unverified in brushes-undo.md 3.2.

### 2.3 What removal does today: every path is a game action

- `destroyHouse` (`world_houses.cpp:458-632`): ruin overlay and rubble, lost/destroyed stats, `HouseDestroyed` (sound
  and input react: `src/game/src/sound_director.cpp:485`, `game_input.cpp:217`), eviction of units inside.
- `kill` (`src/sim/src/unit_death.cpp:29-68`): death, corpse, casualty stats. `removeUnit` (private,
  `:141-151`) emits `UnitRemoved` and does **not** leave the group; `vanish` asserts it has none
  (`src/sim/src/animal_steer.cpp:146-160`).
- `leaveGroup` (`unit_death.cpp:153-202`) emits `GroupDied` and reissues orders.
- Fields leave only inline in road and dig work (`build_field.cpp:244-251`, `build_dig.cpp:91`).
- `vanish` does not update the snapshot the renderer draws from, so a removed unit stays on screen until
  `rebuildCaches` (private, `world.cpp:156-176`). Killed pool slots are freed only by `sweep`
  (`src/sim/include/kr/sim/pool.hpp:74-97`, called in the tick).

### 2.4 Missing functions

All between ticks, no events, no sound, no casualty or demolition statistics; false and no change for a dead id.

| Signature (in `World`) | Must undo or do |
|---|---|
| `bool eraseUnit(EntityId<Unit>)` | group link without `GroupDied` or reorder (empty group killed; new bearer), `releaseWorker` (covers recruits), occupancy, vertex occupancy, unit count, pool kill, logistics dirty |
| `bool eraseGroup(EntityId<Group>)` | unlink and erase all members, kill the group |
| `bool eraseHouse(EntityId<House>)` | footprint locks to None, `settleNow`, quantity/open (or wip) stats, training count, worker and recruit links, units inside erased, pool kill, logistics dirty. No overlay, rubble or road writes: the editor's diff restores those |
| `bool setTreeAt(TilePos, std::uint8_t object)` | write object, insert/erase the `m_trees` entry with `TreeRules::startAge`, growth wheel, passability; `kNoObject` removes |
| `bool removeField(TilePos)` | registry, crop object, `setCropField(false)`, `markField`. The growth wheel tolerates it (`field_growth.cpp:40-45`) |

Plus: extend `commitTerrainEdits` (`world.cpp:1080-1084`) to sweep the pools and recapture the unit snapshot.
Optional: `bool canStand(UnitType, TilePos) const` for unit placement.

Unlocks cannot be undone: inserting a house sets unlock and lock state for good (`world_houses.cpp:64,133-153`).
Harmless if the saved map is written from houses, units and the editor's own lock settings, and test play builds a
fresh `World`. The editor must not save the unlock state from its `World`.

Runner-up (rebuild `World` from a map document after each entity edit): no removal code and no drift, but a full
passability rebuild and renderer replace per click (24 ms relabel plus 20 ms looks at 1024x1024,
`docs/design/terrain-state.md:173-189`; whole construction unmeasured), and terrain undo must then live in the
document too.

## 3. Ground kind under a deposit

### 3.1 Every place that reads or changes it at mining

| Where | What happens |
|---|---|
| `stone_dig.cpp:16-55` | Allowed ground: grass, coast sand, dirt, snow, snow on dirt; any mix falls back to grass |
| `stone_dig.cpp:57-65` | Ground is read from the corners of the tile **below** at the moment of mining |
| `stone_dig.cpp:67-91` | Last stage: deposit cleared; each corner becomes Stone if a neighbour tile still holds stone, else that ground; then `flattenTile` changes heights |
| `ore_dig.cpp:68-70` | Iron, gold: deposit becomes "exhausted"; no kind change |
| `ore_dig.cpp:71-77` | Coal: deposit cleared, all 4 corners forced to Dirt, neighbours ignored |
| `terrain.cpp:42-63` | Each changed corner clears tile base and mine sites of 4 tiles |
| `passability.cpp:39-45` | While present, the deposit overrides corners and tile base; after it, tile base, else corners |
| `terrain_appearance.cpp:479-488` | Stone stage 1 draws with the ground from the tile below (`stoneGroundOfCorners`); table entries keyed by `ground` (`src/data/src/deposit_table.cpp:106-121`) |
| `terrain_appearance.cpp:512-523` | After mining, an unchanged or plain saved look is kept, else computed from corners |

### 3.2 What to store

The design already asks for ground kind and target heights as saved and hashed state set by the editor
(`docs/design/editor-generator.md:21-24`); neither exists (`terrain.hpp:294-303`).

- **Per vertex `underKind`** (recommend): the reveal writes vertex kinds, so a corner shared by two deposit tiles has
  one answer. Value 0 (`Custom`) = today's rule, so imported maps and their behaviour do not change and the importer
  needs no work. Runner-up: per tile, which needs a tie rule at shared corners.
- Readers to change: `digStone` (`Stone` while neighbours hold stone, else `underKind`, else today's), the coal branch
  (else Dirt), and the stage-1 stone look, which must use the same value so the last piece and the revealed tile agree.
- Plumbing: `Terrain` array, `visit`, `hashState`, save version, map format, one `TerrainState` writer. Not part of the
  fog memory: it is hidden until mined (inference: the stage-1 look then reads live state).
- Editor deposit writer: placing stores the previous corner kinds in `underKind` (only where the corner is not already
  a deposit kind) and clears the tile base of the deposit tile; removing restores the kinds and clears the tile base,
  or passability keeps the old tile's flags when no corner changes (`setKind` returns early, `terrain_state.cpp:22-24`).
- Heights after mining are a separate array from the same design line; its derivation is still open there (`:24`) and
  was not researched here.

## 4. Questions for the owner (player-visible)

| # | Question | Recommendation |
|---|---|---|
| 1 | With derived sites, mining coal or stone next to an ore edge can open a new mine site (Remake does). Accept? | Yes |
| 2 | A painted deposit remembers the ground it was painted on and reveals it when mined? | Yes, automatically, no separate choice |
