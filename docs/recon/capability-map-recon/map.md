# Capability map: slice map

Pinned to commit `d03b9000`. No code was built or run; costs and sizes are estimates. Paths without a prefix are under
`src/sim/`. Requirement: `docs/design/editor-generator.md:14-15`, plus stone, coal and trees/plantable ground for the
AI (`docs/research/tech-stack/skirmish-ai.md:105-107`).

## 1. Decisions

| Question | Decision | Runner-up and why not |
|---|---|---|
| Where | A query and a cache class in `sim`, derived, never saved or hashed. The cache belongs to its consumer, not to `World` or `TerrainState` | Helper in `overlay`/`ai`: `ai` reaches the world only through `PlayerView` (`include/kr/sim/player_view.hpp:21-24`), so the rule must be in `sim`. Cache inside `TerrainState`: it does not know fields or tree rules, and one omniscient cache cannot serve a fogged hand |
| Recompute | Lazy, by 16x16 chunk: `TerrainState` keeps a revision per chunk, `refresh()` recomputes stale chunks | Eager in `settle()`: costs every headless and server tick with no reader. The dirty rect: one bounding box (`include/kr/sim/terrain_dirty.hpp:49-75`), published once per tick, and a tree stage that blocks the same way marks nothing (`src/terrain_state.cpp:62-66`), so a planted sapling could be missed |
| Fog | `PlayerView::capabilitiesAt` computes on demand, no cache | A fogged cache is stale after exploration with no terrain write; it needs revisions in `FogState`, worth adding only when the AI planner is built |
| Field and vineyard | One bit `Crop`: the placement rule is identical (`src/build_query.cpp:257-259`) | Two equal bits |

## 2. Where each capability is already answered

| Bit | Rule today | Note |
|---|---|---|
| Walk | `computePassability` `src/passability.cpp:167-182`; cached `include/kr/sim/walk_connect.hpp:81-86` | Call the pure function (works for seen ground too); set `cropField` from `Ground::fieldAt`, as `src/walk_connect.cpp:128-130` |
| Road | `canPlanField(Road)` terrain part, `src/build_query.cpp:248-258` | Without the hand part (`:260-261`: revealed, own plans) |
| Crop | the same, `Corn`, `:259` | soil, not Dig4, no field yet |
| House | `houseGroundAt` `src/build_query.cpp:83-93` and `insideInsetOne` `:22-26` | A footprint fits iff all its tiles have the bit (`:183-209`); plans and unlocks excluded (`:213-237`) |
| IronMine, GoldMine | `mineGroundAt` `src/build_query.cpp:97-105` and inset 1 | Reads the stored mine-site byte (section 7) |
| Stone | stone deposit, not exhausted: `src/house_work.cpp:257-260` | The stonecutter stands on the tile below (`:582`) |
| Coal, IronOre, GoldOre | deposit of that resource, not exhausted: `src/ore_dig.cpp:15-22` | Ore under a mine; the AI scores yield with it |
| Tree | `TreeRules::startAge(object) != 0` (`include/kr/sim/tree_growth.hpp:65`), as `src/tree_growth.cpp:135` | Any growth stage; stumps not |
| Plant | `World::canPlantAt` `src/tree_growth.cpp:81-120` without the walk-area test (`:119`) | Busy units (`src/house_work.cpp:251`) excluded |

Not in the map: plans, units, houses as objects, deposit amounts, walk areas (`walkConnectAt` answers those).

## 3. Signatures

Internal header `src/ground_rules.hpp` (new, moved code, no behaviour change):

```cpp
struct Ground { const World& world; std::uint8_t hand; bool live; lockAt, fieldAt, at };  // build_query.cpp:50-66
[[nodiscard]] bool insideInsetOne(const Terrain&, TilePos) noexcept;
[[nodiscard]] bool houseGroundAt(const Ground&, TilePos) noexcept;              // precondition: inset 1
[[nodiscard]] bool mineGroundAt(const Ground&, TilePos, std::uint8_t ore) noexcept;
[[nodiscard]] bool fieldGroundAt(const Ground&, TilePos, PlanKind) noexcept;    // build_query.cpp:248-259
// tree_growth.cpp:81-118; `flags(x, y)` gives the PassabilityMask of a tile.
template <class Flags> [[nodiscard]] bool plantGroundAt(const Ground&, TilePos, Flags&& flags) noexcept;
```

`canPlantAt` passes the **passability cache** as `flags` and keeps its area test. Computed flags there would change
behaviour: inside a tick the cache lags tree growth until step 13 (`src/world.cpp:986-990,1028-1029`).

`include/kr/sim/terrain_state.hpp`:

```cpp
static constexpr std::int32_t kRevisionChunk = 16;   // tiles
// Grows with every change of a tile's lock, object, overlay, deposit, base, mine site, crop flag or corner.
// Derived, not saved or hashed; comparable only within one TerrainState.
[[nodiscard]] std::uint64_t chunkRevision(std::int32_t cx, std::int32_t cy) const noexcept;
private: void touch(std::int32_t x, std::int32_t y) noexcept;   // chunks of tiles [x-1, x+2) x [y-1, y+2)
         std::uint64_t m_revision = 0; std::vector<std::uint64_t> m_chunkRevisions;
```

`include/kr/sim/capability.hpp` (new):

```cpp
enum class Capability : std::uint8_t { Walk, Road, Crop, House, IronMine, GoldMine,
                                       Stone, Coal, IronOre, GoldOre, Tree, Plant };
inline constexpr std::size_t kCapabilityCount = 12;
using CapabilityMask = std::uint16_t;
[[nodiscard]] constexpr CapabilityMask capabilityBit(Capability) noexcept;

// Live ground, no fog. 0 off the map. Pure.
[[nodiscard]] CapabilityMask tileCapabilities(const World&, TilePos) noexcept;
// As `hand` believes the ground; 0 on a tile it has not explored.
[[nodiscard]] CapabilityMask playerTileCapabilities(const World&, std::uint8_t hand, TilePos) noexcept;

// Omniscient cache for the editor and debug layers. Call reset() when the World is replaced (load, new map).
class CapabilityMap {
public:
    void reset() noexcept;
    // Recomputes the stale chunks, all of them or those meeting `within`; returns how many.
    std::size_t refresh(const World&, std::optional<TileRect> within = {});
    [[nodiscard]] CapabilityMask at(TilePos) const noexcept;          // 0 off the map or never computed
    [[nodiscard]] std::uint32_t count(Capability) const noexcept;     // tiles with the bit, as computed
};
```

`include/kr/sim/player_view.hpp`:

```cpp
[[nodiscard]] std::int32_t mapWidth() const noexcept;    // tiles; skip if the AI slice added them
[[nodiscard]] std::int32_t mapHeight() const noexcept;
[[nodiscard]] CapabilityMask capabilitiesAt(TilePos tile) const noexcept;   // playerTileCapabilities
```

`World` needs no new member: `terrain`, `fieldAt`, `treeRules`, `passabilityRules`, `playerTile` are public;
`terrainState()` is non-const (`include/kr/sim/world.hpp:275`), so add a const overload for `chunkRevision`.

## 4. Call sites that change terrain

All writes to a live world go through `TerrainState`, so only `src/terrain_state.cpp` changes: call `touch` wherever a
mutator returns true (`:12-104`), in `markField` (`:48`), in `setCropField` (`:52`; tile index to x, y) and for every
chunk in `rebuild` (`:122`); size the vector in the constructor (`:8`).

Callers, none of which changes: `src/build_dig.cpp:85-93`; `src/build_field.cpp:73-301`; `src/plan.cpp:315`;
`src/world_houses.cpp:60,115,427,546,555`; `src/world_fields.cpp:124,127`; `src/field_growth.cpp:65`;
`src/tree_growth.cpp:154`; `src/world_commands.cpp:293,297`; `digStone`, `digOre`, `flattenTile` (they take
`TerrainState&`); `src/world.cpp:162` (rebuild). Map and mission import write a bare `Terrain` before the `World`
exists; the first `refresh` covers them.

## 5. Margins and fog

A tile's mask reads tiles x-1..x+1 (house locks, planting neighbours) and vertices x-1..x+1 (own corners, neighbours'
walkability). So a write at tile **or** vertex (x, y) affects tiles x-1..x+1, y-1..y+1: one `touch` rule for both,
which also covers the tile bases and mine sites a kind change clears (`src/terrain.cpp:49-57`).

| Through `PlayerView` | Behaviour |
|---|---|
| Unexplored tile | Mask 0: no ground, deposit, tree or mine site |
| Explored, out of sight | Remembered object, overlay, lock, deposit, field, corner heights and kinds (`src/passability.cpp:225-247`) |
| Visible | Live |
| Live even when out of sight | Tile base and mine-site bits, as the build cursor today (`src/build_query.cpp:96-98`) |
| Unexplored neighbour of an explored tile | Reads empty tile with live corners; only `Plant` can reflect it. Accepted |
| Imported AI `knowsAll` flag | No exception: it covers houses and units only (`include/kr/sim/fog.hpp:139-150`) |

Enemy plans never enter the map. A planner still validates a chosen spot with `checkHousePlan`/`canPlanField`.

## 6. Cost and tests

Estimate 100-300 ns per tile (a few dozen array reads, one field lookup), 2 bytes per tile.

| | 256x256 | 1024x1024 |
|---|---|---|
| Full refresh | 7-20 ms | 100-300 ms |
| One stale chunk (256 tiles) | under 0.1 ms | under 0.1 ms |
| Chunk scan when nothing changed | 256 compares | 4096 compares |
| Memory (map + revisions) | 128 KiB + 2 KiB | 2 MiB + 32 KiB |

A growing forest keeps many chunks stale; a match overlay passes the visible rect as `within`. An on-demand fogged
query costs more (memory lookups), so a whole-map AI scan per decision is too slow on 1024: scan regions.

Tests, `tests/sim/capability_test.cpp` (register in `tests/CMakeLists.txt` under `kr_add_tests(sim`):

1. **Rectangle equals full (critical).** Map of 48x40 or more, seeded random batches of every mutator plus `placeField`
   and writes on the edges and chunk borders; after each batch `refresh`, then compare masks and counts with a fresh map.
2. **One rule (critical).** For every tile: Walk equals the settled cache; Road and Crop equal `canPlanField` with
   default `BuildQueryInputs`; Plant equals `canPlantAt` with the tile's own area. For every anchor of one house and
   one mine type, unlocked and without plans: `checkHousePlan.valid` iff all footprint tiles are on the map and have the bit.
3. **Fog.** Unexplored gives 0; a tile changed out of sight keeps its old mask.

Existing build, planting, state-hash and save tests must pass unchanged.

## 7. Slices, overlap, dependencies

| # | Slice (module `sim`) | Files | Read / write | Green because |
|---|---|---|---|---|
| K1 | Ground rules into `ground_rules.hpp` | `src/build_query.cpp`, `src/tree_growth.cpp`, new `src/ground_rules.hpp` | 450 / 160 | move only; existing tests |
| K2 | Revisions, `tileCapabilities`, `playerTileCapabilities`, `CapabilityMap`, tests 1-2 | `terrain_state.{hpp,cpp}`, `world.hpp` (const accessor), new `capability.{hpp,cpp}`, both `CMakeLists.txt`, new test | 750 / 380 | additive |
| K3 | `PlayerView` accessors, test 3 | `player_view.{hpp,cpp}`, test | 300 / 70 | additive |

K1-K3 are serial and fit **one implementer** (about 1500 / 610); split only to merge K1 early. No save, hash or
network change. `world.hpp` is included widely, so the accessor rebuilds much of the tree once.

Later, with their owners: the capability layer in the overlay module (its terrain-layer slice, `overlays.md` O2; its
roadable and soil layers can use these bits); editor counters and validation with the editor screen; with AI S7 an
AI-side cache, which needs per-chunk revisions in `FogState` as well.

Overlap on `TerrainState` (`docs/recon/editor-recon/edit-gaps.md`):

- Deriving mine sites in `setKind` (section 1.4 there): same file. Until it lands, `IronMine`/`GoldMine` are false on
  any painted or generated mountain, because only the importer writes the bytes and a kind change clears them. K2
  needs no change for it.
- The `underKind` writer (section 3.2): a new mutator needs `touch` only if the value enters a capability (it does not
  by itself).
- `setTreeAt`, `removeField`, `eraseHouse` (section 2.4): covered when they write through the mutators. The editor's
  "ground verdict without the unlock gate" (section 2.1) is the `House`/mine bits.
- AI slice S1 also edits `player_view.{hpp,cpp}`: do not run K3 beside it.

## 8. Owner

Nothing blocks. One point to confirm when the AI planner is designed: the AI sees deposits and mine sites only on
explored ground, like a human (recommended, ADR-0030 "same interface as a human"), so it must scout before it can plan
distant mines.
