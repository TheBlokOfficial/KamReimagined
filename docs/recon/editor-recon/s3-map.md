# S3 map: erase one house, unit or field from the display world

Pinned to commit `6271cb71`. Sources: `docs/design/editor.md` (S3 row :448, decision :91-98, interfaces :141-260),
`docs/recon/editor-recon/edit-gaps.md` section 2, and the code cited below. "Verified" means read in code;
"inferred" is marked.

## 1. Goal and done

`DisplayWorld::mirror` removes (and re-adds) one house, unit or field in place. Done when:

- after any such change the world is **canonically equal** (section 5) to a freshly built one of the same document;
- no rebuild happens for it (except the fallbacks of section 7);
- one edit at 256x256 with 200 houses, 500 units, 1000 fields takes at most 33 ms (today 460 ms);
- no save format, golden hash or match behaviour changes.

Not in S3: groups (B2), trees (A3), history of entities (B3), placing tools and `editor_screen.cpp` (B1).

## 2. Signatures

### sim

```cpp
// pool.hpp, class Pool<T>: frees one living slot at once (kill + what sweep() does for that slot only:
// Free, value = T{}, next generation, push on the free list). False for an id that is not alive.
bool erase(Id id);

// world.hpp, public, one block "Editor only: between ticks, on a world that is never ticked".
// All silent: no events, no casualty or demolition statistics, no overlay/rubble writes, no RNG.
bool eraseHouse(EntityId<House> id);  // with the recruits inside it
bool eraseUnit(EntityId<Unit> id);    // false for a group member (B2 brings eraseGroup)
bool eraseField(TilePos tile, std::uint8_t object);  // `object`: what the tile holds without the field
```

Choices where the design is silent:
- `Pool::erase` instead of kill + `sweep()`: `sweep` frees every Dying slot, and public calls between ticks
  (`kill`, `destroyHouse`) can leave some. No change to `commitTerrainEdits` (replaces edit-gaps 2.4's suggestion).
- `eraseField` takes the object because the world no longer knows what `placeField` overwrote; the document does.
- Define them in `world_houses.cpp`, `world.cpp`, `world_fields.cpp` (no CMake edit).

### mapdoc

```cpp
// stroke.hpp
using Entity = std::variant<content::MissionHouse, content::MissionUnit,
                            content::MissionGroup, content::MissionField>;
struct Change {
    sim::TerrainDirty terrain;
    std::vector<Entity> removed;   // values as they were in the document
    std::vector<Entity> added;     // values as they are now
    bool rebuild = false;          // replaces removedEntities
};
// display_world.hpp: public signature of mirror() unchanged. Add:
[[nodiscard]] std::uint32_t builds() const noexcept;   // 1 after construction; tests see fallbacks
private: bool m_exact;   // the last build inserted everything the document holds
```

Why `removed` with values: the design's `Change` (editor.md :190-195) has only `added` and `removedEntities`
("must be rebuilt"), which cannot express an erase. Values, not ids: the world finds the entity by position
(`houseAt`, `unitAt`, tile), so no document-to-id table is kept. An in-place edit is `removed` old + `added` new.

## 3. Places to change

| Where | What |
|---|---|
| `src/sim/include/kr/sim/pool.hpp:74-97` | add `erase` next to `kill`/`sweep` |
| `src/sim/include/kr/sim/world.hpp:391-453` | declare the three functions |
| `src/mapdoc/include/kr/mapdoc/stroke.hpp:55-59` | `Entity`, new `Change` (include `<variant>`) |
| `src/mapdoc/include/kr/mapdoc/display_world.hpp:23-34` | comment (:23-25 becomes untrue), `builds()`, `m_exact` |
| `src/mapdoc/src/display_world.cpp:16-43` | `build`: pass `PopulatedIds` to `buildWorld`, set `m_exact` |
| `src/mapdoc/src/display_world.cpp:45-86` | `mirror`: order below |
| `tests/mapdoc/rebuild_measure_test.cpp:44` | `removedEntities = true` -> `rebuild = true`; add erase timing |
| `tests/mapdoc/display_world_test.cpp` | new cases (no CMake edit) |

Verified: `removedEntities` has no other user. `history.cpp` produces no entity changes yet (only vertices and tiles,
:20-23), so undo of entities arrives with B3.

`mirror` order:
1. `rebuild`, or `removed`/`added` holds a group, or entities present and `!m_exact` -> `build`, return.
2. Erase `removed` (houses, fields, units).
3. Terrain writes as today (`display_world.cpp:50-85`). The `terrain.empty()` early return (:50) must no longer skip
   steps 2, 4, 5. `fieldAt` at :77 then lets the erased field's tile take the document object.
4. Insert `added`: houses, then fields, then `finishSetup()`, then units (the order of `populateWorld`,
   `src/content/src/original_map.cpp:530-591`). Any refused insert -> `build`.
5. If anything was erased or added: restamp fog once (section 4, "Fog").

Trap for B1 (not S3): `EditorScreen::applyChange` returns early on an empty terrain change
(`src/game/src/editor_screen.cpp:318`), so an entity-only change would never reach `mirror`.

## 4. State each placement touches, and what erase does

The display world is new at tick 0, never ticked: no tasks, deliveries, plans, projectiles, events, jam or charts
(inferred from the build path `world_assembly.cpp:502-550`; no `tick()` caller in `mapdoc` or the editor screen).
`hashState` = `World::visitFields` (`src/sim/src/world_save.cpp:157-540`, verified).

### House (placed by `insertBuiltHouse`, `world_houses.cpp:48-70`, plus `original_map.cpp:533-561`)

| State (verified) | Erase must |
|---|---|
| `m_houses` slot, generation, free list; hashed | `Pool::erase` |
| Footprint locks `House` (`forEachPlanTile`, on-map tiles) | set `None`. Before placement it was `None` (`fitsUnlocked`, original_map.cpp:44-56) |
| Passability, walk areas (cache, not hashed) | `settleNow(planRect(x, y))`; `update` relabels the whole map, so area ids match a rebuild (`walk_connect.cpp:117-121`) |
| Terrain dirty report and tile journals (Lock) | nothing: `commit` publishes/clears them |
| `handStats(owner).houses[type].quantity`, `.open` | decrement both (`closedForWorker` is never set by a document; keep the `destroyHouse` guard anyway) |
| `m_houseUnlocked[owner]`, sticky, hashed (`unlockReleasedHouses`, :133-139) | **recompute**: types without `releasedBy`, plus those released by the owner's remaining houses (`startUnlocked`, `world.cpp:60-70`). Invisible in the editor (all locks Granted) but hashed |
| `m_houseLocks` via unlock rules (:144-152) | nothing: `releaseAllHouses` after the build sets all Granted and rules only open |
| `House` fields: stock, input, output, `openDemand`, `repair`, `recruits`, `workAnimStart` | gone with the slot; no other house changes (`updateInputDemand` reads only the owner's distribution) |
| Recruits: units spawned inside (`barracks.cpp:126-142`): unit pool, unit count, `unit.home`, `house.recruits` | erase every unit with `insideOf == id` **before** the house (`eraseUnit`); clear `home`/`insideOf` of any other unit naming it |
| Units standing on footprint tiles | nothing (they hold the tile, not the house) |
| Worker, training queue, eaters, deliveries, plans | none in a document world; call `releaseWorker(house.worker)` anyway (safe on empty) |
| Objects, overlay (entrance road), heights | untouched by insert (verified); they are the document's terrain and arrive through `Change.terrain` |
| `logisticsDirty` (hashed) | `markLogisticsDirty()`; always true without a tick |
| `m_trees`, field registry, occupancy, RNG | untouched by insert (verified) |

Do not reuse `destroyHouse` (:458-632): ruin overlay, rubble with an RNG draw, lost/destroyed statistics, events,
eviction.

### Unit (`insertUnit` -> `createUnit`, `world.cpp:189-245`)

| State (verified) | Erase must |
|---|---|
| `m_units` slot, generation, free list; hashed | `Pool::erase` |
| `handStats(owner).units[type].quantity`, only `owner < kMaxPlayers` (not animals) | decrement |
| `m_occupancy` (derived) at `tile`, only when not inside a house | `clear(unit.next)` if `!insideHouse` |
| `m_vertexOccupancy` | nothing: no unit steps at tick 0; return false for `isStepping()` |
| `m_currentSnapshot` slot, **read by drawing** | set `generation[slot] = 0` (also in `m_previousSnapshot` if it has the slot); `vanish` does not do this |
| Fog source row and explored bits (hashed) | see Fog |
| `unit.home` (recruit) | `releaseWorker(id)` (drops it from `house.recruits`, `world_houses.cpp:170-185`) |
| `unit.group` | refuse (B2) |
| Food demands, deliveries, builder links | none at tick 0 |
| `logisticsDirty` | `markLogisticsDirty()` |
| RNG | none for a mission unit. A recruit's `condition` is drawn by (slot, tick) (`barracks.cpp:138`), so it depends on the slot |

### Field (`insertMissionField` -> `placeField` -> `setField`, `world_fields.cpp:69-129`)

| State (verified) | Erase must |
|---|---|
| `m_fields`, sorted by tile, hashed | erase the entry; false if none |
| Crop object written with `setTreeObject` (unless the stage keeps it) | `setTreeObject(tile, object)` with the document's object |
| Passability crop flag (wolves, crabs) | `setCropField(tile, false)` |
| Pending dirty mark `Field` (renderer ground; passability recomputed at `settle`) | `markField(x, y)`. Required even if the object is unchanged, else the crop flag never reaches the cache |
| `m_fieldWheel` (derived) | remove the tile from bucket `tile % kFieldGrowthPeriod` (growth tolerates a stale one, `field_growth.cpp:40-45`) |
| `m_fieldWrites` journal (not hashed) | add nothing; cleared by `commit` |
| Age | keyed by (seed, tile) (`world_fields.cpp:20-33`): a re-add gives the same age |
| `m_trees`, locks, stats, pools, ids | untouched |

### Fog (after any unit or house change)

Insert stamps nothing; `buildWorld` stamps once (`world_assembly.cpp:525-541`). Explored bits are sticky, so erase
cannot subtract them. Replay the build's sequence with public calls, no new sim code:
`startFog(FogMode::Classic)`; `setFogKnowsAll(hand, true)` for each `map.aiSetups[hand]` (start clears it);
`exploreFog`/`exploreFogAll` for each `map.clearUps` (same `+1` vertex offset as :539). Houses are sources only with
a worker inside (`fog.cpp:391-408`), so in practice only units stamp. Cost inferred small (one disc per unit); **not
measured**.

### Depends on the whole set, not on one entity (excluded from comparison)

- Goals: default and mission goals are set only for hands with a house or unit (`world_assembly.cpp:55-122`), so
  erasing a hand's last entity changes a rebuilt world's goals. Never judged without a tick.
- Events hold group ids by slot (:520). Never run.
- Group march orders: issued at build from walk areas (`original_map.cpp:595-601`), which reorder members and set
  `orderTile` and member tasks (`group_order.cpp:558-584`). Erasing a house can change them in a rebuild. Members do
  not move without a tick. (Terrain mirroring already has this gap.)
- `m_trees` is not updated by mirror (editor.md :471-472; A3).

## 5. What "equal" means

**The state hash cannot match after an erase**, even of the last entity: it includes every pool slot, state,
generation and the free list (`pool.hpp:186-217`), ids stored in houses, units, groups and fog sources, and goals. A
rebuild has dense slots, all generation 1. A compacting erase that renumbers ids would add risk in match code for no
player gain, and the design already allows differing ids and slots (`display_world.hpp:13-14`, editor.md :247-248).

Use a test helper `requireSameWorld(edited, rebuilt)` after `commitTerrainEdits()` on both:
- terrain: every per-vertex and per-tile array (heights, kinds, objects, overlays, locks, tile base, mine sites,
  deposits);
- per tile: passability for every class, diagonal block, `walkConnectAt`;
- `fields()` and `trees()` equal;
- houses sorted by (x, y): per-house hash of a copy (`House::visit` into `core::HashArchive`) with `worker` and
  `recruits` ids cleared, recruit count compared;
- units sorted by (inside, tile, owner, type): the same with `group`, `home`, `insideOf`, `equippedIn` cleared, and
  `condition` cleared for units inside a house; `unitAt` and the snapshot row agree with each;
- groups: owner, direction, units per row, member tiles as a set plus the leader's tile;
- per hand: `handStats` equal, `fog().exploredBits` equal, `knowsAll` equal.

The existing hash-equality test of two fresh builds (`display_world_test.cpp:18-36`) stays unchanged.

## 6. Undo, redo, in-place edit

All go through `mirror`: undo of an add = `removed`; undo of a removal = `added`; an edit (stock, direction, repair)
= `removed` old + `added` new. Re-adding reuses the freed slot (LIFO, `pool.hpp:39-48`), which canonical equality
ignores. B3 derives the two lists by diffing its before/after `Entities`. Group indices are a document matter.

The add path repeats `populateWorld`'s per-entity steps (`original_map.cpp:530-562`): footprint on map and unlocked
(`fitsUnlocked` is file-local: repeat its few lines in mapdoc, do not edit that file), `insertBuiltHouse`,
`setRepair`, `addStoreWares`/`addInputWares`/`addOutputWares`, `placeRecruit`; `insertMissionField`; `insertUnit`
with `direction`, `condition`, `fishCount`.

## 7. What still rebuilds

- `Change.rebuild` (map open, anything B3 changes in players, alliances, locks).
- Any group in `removed`/`added` (B2).
- `!m_exact`: the build refused something (overlapping house, two units on a tile, refused field). Erasing the winner
  would let the loser in, and erasing by position could hit the wrong one. Set `m_exact` false when any id in
  `PopulatedIds::houses/units/groups` is empty, `fields().size() != map.fields.size()`, or the count of units inside
  houses differs from the sum of `recruits`. Painting rules should keep documents exact; imported maps may not.
- A refused insert during `mirror`.

## 8. Steps (each leaves the build green)

1. `Pool::erase` + test.
2. `eraseUnit`, `eraseHouse`, `eraseField` in sim, with sim-level checks.
3. `Change` rework (`removed`, `added`, `rebuild`), fix the measure test.
4. `DisplayWorld`: `m_exact`, `builds()`, erase path, fog restamp.
5. Add path.
6. `requireSameWorld` and the scenarios; timing.

Critical tests (`tests/mapdoc/display_world_test.cpp`; pool/sim ones in the existing sim files):
- Erase a middle house (include a barracks with recruits and a store with stock), a middle unit, an animal, a corn and
  a wine field; after each, `requireSameWorld` against a fresh `DisplayWorld`, and `builds() == 1`.
- Erase then re-add each; erase a hand's last house and unit.
- Sim: locks Default, insert then erase the only releasing house: `houseUnlocked` is false again (the hidden mask).
- A map with two units on one tile: removal increases `builds()`.
- 33 ms without flakiness: the hard check is `builds() == 1`. In `rebuild_measure_test.cpp` (`[slow]`) print the
  median erase + `settle()` time at 256 and 1024 and `CHECK(eraseMs * 4 < rebuildMs)` (same process, ratio about 14x
  expected at 256); compare the printed value with 33 ms in a release build and report it. No absolute-time CHECK.
  Expected: 1.6 ms relabel at 256, 24 ms at 1024 (`terrain-state.md`) plus the fog restamp.

## 9. Size

Read about 900 lines (display_world, pool, world.hpp ranges, world_houses :48-190, world_fields, original_map
:513-606, two tests); write about 400-500 (sim 110, mapdoc 130, tests 200). About 13 tokens x 1400 lines + 40k = 60k
(plus exploration), well under 200k. **One agent, do not split.** If it must be: seam after step 2 (sim | mapdoc).

## 10. Parallel work and match safety

- S3 touches none of `original_map.cpp`, `kr_map*`, `map_catalog.*`, `match_assembly.cpp`, menu pages, and needs no
  `tests/CMakeLists.txt` edit.
- A match cannot change: the new functions add no state field, are called by no command or tick path, and
  `visitFields` is untouched, so save format and golden hashes stay. Keep them out of `command.hpp`. Do not refactor
  `destroyHouse` or `sweep` to share code with them.

## Excerpts

`fitsUnlocked` (`original_map.cpp:44-56`), to repeat:

```cpp
data::forEachFootprintTile(types[house.type], house.x, house.y, [&](data::FootprintTile tile, data::HousePlanTile) {
    fits = fits && world.terrain().containsTile(tile.x, tile.y) &&
           world.terrain().lockAt(tile.x, tile.y) == sim::TileLock::None;
});
```

Finding a house to erase: `houseAt` of any footprint tile of the value, then check `type`, `owner`, `x`, `y`
(`houseAt`, `world.cpp:767-784`, scans all houses: fine for one edit).
