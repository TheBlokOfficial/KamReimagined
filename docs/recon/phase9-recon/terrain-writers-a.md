# terrain-writers-a

Mapping pinned to main `4638fcc1eb75dca6df41e223bd3317a3182fe16f`. Scope follows the corrected [terrain-state design](../../design/terrain-state.md), [W1](../../design/core-split.md) and [ADR-0052](../../decisions/0052-terrain-state.md).

## Ordered specification and acceptance

Queue row 12, after terrain-state-core. This cut moves the field, tree, house and plan writer families together because field and house callers share overlay and immediate-refresh paths. Flattening and house-site dig stay on the migration bridge until B.

`P` indicates pending plus report. `R` indicates report only, `I` an immediate cache refresh at that existing call site, and `probe` validation with no committed effect.

| Order | Writer and exact disposition |
|---|---|
| 1 | `setTreeObject` and its calls from growth, felling (stump), planting (sapling), falling-tree cleanup, `placeField` and field-stage growth: on a changed value compare both `allBlocked` and `diagonalBlocked` before/after. Only a flag change is P Object. A sapling or other sprite with equal flags changes storage/journal and produces no Object dirty bit. Do not classify by object ID or force all Object mutations through the tree predicate. |
| 2 | `insertMissionField` pre-checks the actual imported object and delegates to `placeField`. The temporary stage-object write/restore in `placeField` is a probe. Pass the prospective object into validation or use an equivalent side-effect-free check; keep save/load `fieldAllowed` checking the live object. Rejection leaves terrain, cache, journals and both rects untouched. Successful placement applies the object via the conditional tree path. `setField`: update registry/journal and wheel, set crop cache input, then unconditionally P Field including an identical mature crop. Growth P Field only at the existing stage-change branch, with a matching first-before journal. |
| 3 | `setTileOverlay` is P Overlay only for changes. Corn locks/unlocks R Lock; early crop removal and committed corn stage object R Object, followed by I as shown. Wine lock/unlock R Lock, final crop object R Object; its overlays remain P Overlay and field registry write P Field. Road lock/unlock R Lock, crop/object clearing and `killObjectsByRoad` R Object; removal from field registry P Field only when found, with journal and crop input false. Release of a dropped work task R Lock + I. Preserve each `refreshFieldWork` call and its existing explicit logistics mark; `roadRect` is half-open `{x-1,y-1,x+3,y+3}`, covering the neighbouring objects cleared by the road. |
| 4 | Built house footprints R Lock + I over `planRect`, followed by the existing logistics mark; completion’s corner object clearing R Object + I on the original corner rect. First Stone footprint lock R Lock + I on plan rect without a logistics mark in that path. Destroyed footprint/ruin locks R Lock, rubble R Object and changed entrance/ground overlays P Overlay. Keep destruction’s early explicit logistics mark and its I refresh over the original footprint after the edits. Plan fencing R Lock + I over the same plan rect, then existing explicit logistics mark. |
| 5 | Keep timing when R/I coexists with P. Tree and crop growth run before units, and a field or house update may add pending itself before its immediate refresh. Do not clear, widen, settle or otherwise consume unrelated pending on I; preserve the order of overlays, crop inputs, object edits, lock changes, cache calls and logistics marks inside each unit/house step. Remove these families’ raw write escape usages, leaving dig/edit paths on the private bridge until B. |

Check the saved logistics flag for an identical mature crop with clean pre-setup logistics, and a first Stone hit with no unrelated edits. Verify object flags unchanged vs changed, a rejected placement whose proposed object really differs and a mixed deferred/immediate path against a rebuilt cache with the same crop indices. Keep the live journal order and stable earliest-before fog semantics in `World::rememberChangedTiles` (including existing end-of-tick drains). Existing rectangle tests may add expected report-only bits only on actual writes. Road step 1 (Lock) is distinct from step 2 (Dig1), so preserve the assertions on unchanged timings. Use the mapped pre-W1 hash and save fixtures, run relevant terrain/field/tree/build/house/save tests via the check script, then the quick suite. Use scenarios for behavior their vocabulary expresses; the save windows, dirty masks and probe are lower-level regression checks.

## Read and write size

Proposed status size **1430/259**. 296 verbatim excerpt lines below. 1055 additional unique pinned source lines, plus 375 estimated lines for predecessor code introduced after the pin. Each pinned line counts once per slice and excerpts are subtracted. At 24 tokens per source/read/write line plus the contract’s fixed 40k, the estimate is **87.6k tokens** versus 150k. Keep this cut intact.

| Additional file | Pinned lines or new section | Lines |
|---|---|---:|
| `src/sim/src/tree_growth.cpp` | 130–150, 173–186, 191–203, 210–227, 232–234 | 69 |
| `src/sim/src/field_growth.cpp` | 16–54, 68–72 | 44 |
| `src/sim/src/world_fields.cpp` | 37–95, 172–224 | 112 |
| `src/sim/src/build_field.cpp` | 36–66, 80–83, 88–92, 120–139, 158–164, 174–209, 223–241, 266–275, 308–323 | 148 |
| `src/sim/src/world_houses.cpp` | 48–54, 70–113, 125–135, 429–535, 567–616 | 219 |
| `src/sim/src/plan.cpp` | 278–309, 323–329 | 39 |
| `src/sim/include/kr/sim/world.hpp` | 280–299, 927–949 | 43 |
| `src/sim/src/world.cpp` | 975–1004, 1033–1067 | 65 |
| `src/sim/src/passability.cpp` | 138–146, 167–195 | 38 |
| `src/sim/src/animal_steer.cpp` | 162–172 | 11 |
| `src/sim/src/build_task.cpp` | 105–139 | 35 |
| `src/sim/src/terrain.cpp` | 52–95 | 44 |
| `src/sim/src/terrain_flatten.cpp` | 117–124 | 8 |
| `tests/sim/road_task_test.cpp` | 121–170 | 50 |
| `tests/sim/world_save_test.cpp` | 475–552 | 78 |
| `tests/sim/state_archive_test.cpp` | 114–165 | 52 |
| src/sim/include/kr/sim/terrain_state.hpp (core API) | Predecessor implementation estimate | 100 |
| src/sim/src/terrain_state.cpp (core mutators and lifecycle) | Predecessor implementation estimate | 145 |
| tests/sim/terrain_state_test.cpp (core cases) | Predecessor implementation estimate | 130 |
| **Total** | | **1430** |

| Implementation write target | Estimated lines |
|---|---:|
| `src/sim/src/tree_growth.cpp` | 22 |
| `src/sim/src/field_growth.cpp` | 13 |
| `src/sim/src/world_fields.cpp` | 39 |
| `src/sim/src/build_field.cpp` | 28 |
| `src/sim/src/world_houses.cpp` | 22 |
| `src/sim/src/plan.cpp` | 8 |
| `src/sim/include/kr/sim/world.hpp` | 9 |
| `src/sim/src/world.cpp` | 10 |
| `tests/sim/world_save_test.cpp` | 55 |
| `tests/sim/terrain_state_test.cpp` | 43 |
| `tests/sim/road_task_test.cpp` | 10 |
| **Total** | **259** |

## Pinned excerpts

### `src/sim/src/tree_growth.cpp:151–172`

```cpp
    void World::setTreeObject(std::uint32_t tile, std::uint8_t object, TerrainDirty& dirty) noexcept {
        const auto x = static_cast<std::int32_t>(tile % static_cast<std::uint32_t>(m_terrain.width()));
        const auto y = static_cast<std::int32_t>(tile / static_cast<std::uint32_t>(m_terrain.width()));
        const std::uint8_t before = m_terrain.objectAt(x, y);
        if (object == before) {
            return;
        }
        m_terrain.setTileObject(x, y, object);
        // Only a passability change costs the cache an update (and a whole-map relabel).
        if (m_passabilityRules.allBlocked(before) != m_passabilityRules.allBlocked(object) ||
            m_passabilityRules.diagonalBlocked(before) != m_passabilityRules.diagonalBlocked(object)) {
            dirty.include(x, y, TerrainDirtyMask::Object);
        }
    }

    void World::growTrees(TerrainDirty& dirty) {
        std::erase_if(m_growthWheel[m_tick % kTreeGrowthPeriod], [this, &dirty](std::uint32_t tile) {
            const auto tree = std::ranges::lower_bound(m_trees, tile, {}, &TreeAge::tile);
            ++tree->age;
            setTreeObject(tile, m_treeRules.grownObject(m_terrain.objects()[tile], tree->age), dirty);
            return tree->age >= m_treeRules.fullAge();
        });
```

### `src/sim/src/tree_growth.cpp:187–190`

```cpp
        m_trees.erase(tree);
        setTreeObject(index, felling.stump, m_tickDirty);
        m_fallingTrees.push_back(
            {.tile = index, .dueTick = m_tick + felling.fallTicks, .stump = felling.stump});
```

### `src/sim/src/tree_growth.cpp:204–209`

```cpp
        m_trees.insert(tree, {.tile = index, .age = m_treeRules.plantAge()});
        if (m_treeRules.plantAge() < m_treeRules.fullAge()) {
            auto& bucket = m_growthWheel[index % kTreeGrowthPeriod];
            bucket.insert(std::ranges::lower_bound(bucket, index), index);
        }
        setTreeObject(index, sapling, m_tickDirty);
```

### `src/sim/src/tree_growth.cpp:228–231`

```cpp
            if (m_terrain.objects()[falling.tile] == falling.stump &&
                (entranceAt({x - 1, y - 1}) || entranceAt({x, y - 1}))) {
                setTreeObject(falling.tile, Terrain::kNoObject, dirty);
            }
```

### `src/sim/src/field_growth.cpp:55–67`

```cpp
            if (const std::optional<std::size_t> after =
                    data::fieldStageIndex(stages, field->age, field->stubble);
                after && after != before) {
                // Journalled like setField, so a hand that does not see the tile remembers the old stage.
                m_fieldWrites.emplace_back(tile, old);
                if (!stages[*after].keepObject) {
                    setTreeObject(tile, stages[*after].object, dirty);
                }
                // The renderer draws a field's ground from the registry.
                const auto width = static_cast<std::uint32_t>(m_terrain.width());
                dirty.include(static_cast<std::int32_t>(tile % width),
                              static_cast<std::int32_t>(tile / width), TerrainDirtyMask::Field);
            }
```

### `src/sim/src/world_fields.cpp:96–132`

```cpp
        const FieldEntry entry{.tile = static_cast<std::uint32_t>(m_terrain.tileIndex(tile.x, tile.y)),
                               .kind = kind,
                               .age = age,
                               .stubble = stubble};
        // The rules see the stage's object, since a wine field needs one; the tile keeps its own until then.
        const std::uint8_t before = m_terrain.objectAt(tile.x, tile.y);
        const std::uint8_t object = stages[*stage].keepObject ? before : stages[*stage].object;
        m_terrain.setTileObject(tile.x, tile.y, object);
        const bool allowed = fieldAllowed(entry);
        m_terrain.setTileObject(tile.x, tile.y, before);
        if (!allowed) {
            return false;
        }
        setTreeObject(entry.tile, object, m_tickDirty);
        setField(entry);
        return true;
    }

    void World::setField(const FieldEntry& entry) {
        const auto found = std::ranges::lower_bound(m_fields, entry.tile, {}, &FieldEntry::tile);
        if (found != m_fields.end() && found->tile == entry.tile) {
            if (*found != entry) {
                m_fieldWrites.emplace_back(entry.tile, *found);
            }
            *found = entry;
        } else {
            m_fieldWrites.emplace_back(entry.tile, std::nullopt);
            m_fields.insert(found, entry);
        }
        queueFieldGrowth(entry);
        // Wolves and crabs avoid every field tile; the Field dirty mark below gets the passability updated.
        m_passability.setCropField(entry.tile, true);
        // The renderer draws a field's ground from the registry; the tile's top-left corner covers the tile.
        const auto width = static_cast<std::uint32_t>(m_terrain.width());
        m_tickDirty.include(static_cast<std::int32_t>(entry.tile % width),
                            static_cast<std::int32_t>(entry.tile / width), TerrainDirtyMask::Field);
    }
```

### `src/sim/src/build_field.cpp:67–79`

```cpp
    void World::refreshFieldWork(TilePos tile) {
        m_passability.update(m_terrain, m_passabilityRules, roadRect(tile));
        markLogisticsDirty();
    }

    void World::setTileOverlay(TilePos tile, TileOverlay overlay) noexcept {
        if (m_terrain.overlayAt(tile.x, tile.y) == overlay) {
            return;
        }
        m_terrain.setTileOverlay(tile.x, tile.y, overlay);
        // A vertex rectangle covers the tiles [x0 - 1, x1), so the tile's top-left corner covers the tile.
        m_tickDirty.include(tile.x, tile.y, TerrainDirtyMask::Overlay);
    }
```

### `src/sim/src/build_field.cpp:84–87`

```cpp
            // F3 phase 1 takes no time: the first hit starts in the same update.
            m_terrain.setTileLock(tile.x, tile.y, TileLock::FieldWork);
            refreshFieldWork(tile);
            task.step = 2;
```

### `src/sim/src/build_field.cpp:93–119`

```cpp
                setTileOverlay(tile, TileOverlay::None);
            } else if (hit == 6) {
                if (m_treeRules.isWineOrCorn(m_terrain.objectAt(tile.x, tile.y))) {
                    m_terrain.setTileObject(tile.x, tile.y, Terrain::kNoObject);
                    refreshFieldWork(tile);
                }
                setTileOverlay(tile, TileOverlay::Dig1);
            } else if (hit == 8) {
                setTileOverlay(tile, TileOverlay::Dig2);
            }
            unit.action = fieldStay(kCornHitTicks, data::UnitAction::Work1);
        } else if (task.step == kCornPlowStep) {
            // Phase 3: the field at age 0 without stubble (F7); its plowed tile is the age's stage look, its
            // object the stage's unless the stage keeps the tile's. The build thought lasts until here.
            unit.thought = UnitThought::None;
            setTileOverlay(tile, TileOverlay::None);
            if (const auto index = data::fieldStageIndex(m_fieldStages.corn, 0, false)) {
                const data::FieldStage& stage = m_fieldStages.corn[*index];
                if (!stage.keepObject) {
                    m_terrain.setTileObject(tile.x, tile.y, stage.object);
                }
                setField({.tile = static_cast<std::uint32_t>(m_terrain.tileIndex(tile.x, tile.y)),
                          .kind = FieldKind::Corn,
                          .age = 0});
            }
            m_terrain.setTileLock(tile.x, tile.y, TileLock::None);
            refreshFieldWork(tile);
```

### `src/sim/src/build_field.cpp:140–157`

```cpp
        case 1:
            unit.thought = UnitThought::None;
            m_terrain.setTileLock(tile.x, tile.y, TileLock::FieldWork);
            setTileOverlay(tile, TileOverlay::None);
            refreshFieldWork(tile);
            task.wareDemand = true;
            break;
        case 2:
            setTileOverlay(tile, TileOverlay::Dig1);
            break;
        case 3:
            setTileOverlay(tile, TileOverlay::Dig2);
            break;
        case 4:
            // Init wine: Remake lays the plowed soil (stage 0's tile) without grapes; the sim stores no
            // tile ids, so an overlay carries it until the field's own ground takes over at step 7.
            setTileOverlay(tile, TileOverlay::WineSoil);
            unit.thought = UnitThought::Wood;
```

### `src/sim/src/build_field.cpp:165–173`

```cpp
            if (const auto index = data::fieldStageIndex(m_fieldStages.wine, 1, false)) {
                setTileOverlay(tile, TileOverlay::None);
                m_terrain.setTileObject(tile.x, tile.y, m_fieldStages.wine[*index].object);
                setField({.tile = static_cast<std::uint32_t>(m_terrain.tileIndex(tile.x, tile.y)),
                          .kind = FieldKind::Wine,
                          .age = 1});
            }
            m_terrain.setTileLock(tile.x, tile.y, TileLock::None);
            refreshFieldWork(tile);
```

### `src/sim/src/build_field.cpp:210–222`

```cpp
        // Remake thinks of building only on the walk, of the stone through the wait.
        switch (task.step) {
        case 1:
            unit.thought = UnitThought::None;
            m_terrain.setTileLock(tile.x, tile.y, TileLock::RoadWork);
            refresh();
            task.wareDemand = true;
            stay(kRoadPhaseTicks, data::UnitAction::Work1);
            break;
        case 2:
            setTileOverlay(tile, TileOverlay::None);
            setTileOverlay(tile, TileOverlay::Dig1);
            stay(kRoadPhaseTicks, data::UnitAction::Work1);
```

### `src/sim/src/build_field.cpp:242–265`

```cpp
            setTileOverlay(tile, TileOverlay::Dig4);
            flattenSiteTile(tile);
            // Only a crop goes now; the field under the road ends with it (P15).
            if (m_treeRules.isWineOrCorn(m_terrain.objectAt(tile.x, tile.y))) {
                m_terrain.setTileObject(tile.x, tile.y, Terrain::kNoObject);
            }
            const auto index = static_cast<std::uint32_t>(m_terrain.tileIndex(tile.x, tile.y));
            if (const auto field = std::ranges::lower_bound(m_fields, index, {}, &FieldEntry::tile);
                field != m_fields.end() && field->tile == index) {
                m_fieldWrites.emplace_back(index, *field);
                m_fields.erase(field);
                m_passability.setCropField(index, false);
                m_tickDirty.include(tile.x, tile.y, TerrainDirtyMask::Field);
            }
            refresh();
            stay(kRoadPhaseTicks, data::UnitAction::Work2);
            break;
        }
        case 8:
            setTileOverlay(tile, TileOverlay::Road);
            killObjectsByRoad(tile);
            m_terrain.setTileLock(tile.x, tile.y, TileLock::None);
            refresh();
            stay(kRoadLastTicks, data::UnitAction::Walk);
```

### `src/sim/src/build_field.cpp:276–285`

```cpp
    void World::dropFieldWork(const BuildTask& task) {
        // From the kind's last step on, its last phase has released the lock already.
        if (task.phase != BuildPhase::FieldWork || task.step >= fieldWorkSteps(task.kind) ||
            m_terrain.lockAt(task.tile.x, task.tile.y) != fieldWorkLock(task.kind)) {
            return;
        }
        m_terrain.setTileLock(task.tile.x, task.tile.y, TileLock::None);
        refreshFieldWork(task.tile);
    }

```

### `src/sim/src/build_field.cpp:299–307`

```cpp
    void World::killObjectsByRoad(TilePos road) {
        const auto hasRoad = [&](std::int32_t x, std::int32_t y) {
            return m_terrain.containsTile(x, y) && m_terrain.overlayAt(x, y) == TileOverlay::Road;
        };
        const auto kill = [&](std::int32_t x, std::int32_t y, data::KillByRoad rule) {
            if (m_terrain.containsTile(x, y) && m_treeRules.killByRoad(m_terrain.objectAt(x, y)) == rule) {
                m_terrain.setTileObject(x, y, Terrain::kNoObject);
            }
        };
```

### `src/sim/src/world_houses.cpp:55–69`

```cpp
        if (id.empty()) {
            return id;
        }
        forEachPlanTile(m_terrain, m_houseTypes.types[type].plan, x, y,
                        [this](std::int32_t tileX, std::int32_t tileY) {
                            m_terrain.setTileLock(tileX, tileY, TileLock::House);
                        });
        m_passability.update(m_terrain, m_passabilityRules, planRect(x, y));
        updateInputDemand(*m_houses.get(id));
        unlockReleasedHouses(owner, type);
        HouseStats& stats = m_handStats[owner].houses[type];
        ++stats.quantity;
        ++stats.open;
        markLogisticsDirty();
        return id;
```

### `src/sim/src/world_houses.cpp:114–124`

```cpp
            const auto field = std::ranges::lower_bound(m_fields, index, {}, &FieldEntry::tile);
            if (object != Terrain::kNoObject && m_passabilityRules.diagonalBlocked(object) &&
                m_treeRules.startAge(object) == 0 && (field == m_fields.end() || field->tile != index)) {
                m_terrain.setTileObject(corner.x, corner.y, Terrain::kNoObject);
                m_passability.update(m_terrain, m_passabilityRules,
                                     TileRect{corner.x - 1, corner.y - 1, corner.x + 2, corner.y + 2});
            }
        }
        markLogisticsDirty();
        // S19: no task names a Done site.
        std::vector<EntityId<Unit>> builders;
```

### `src/sim/src/world_houses.cpp:416–428`

```cpp
    void World::lockSiteFootprint(const House& site) {
        const data::HouseTypeDefinition& type = m_houseTypes.types[site.type];
        bool locked = true;
        forEachPlanTile(m_terrain, type.plan, site.x, site.y, [&](std::int32_t x, std::int32_t y) {
            locked = locked && m_terrain.lockAt(x, y) == TileLock::House;
        });
        if (locked) {
            return;
        }
        forEachPlanTile(m_terrain, type.plan, site.x, site.y, [this](std::int32_t x, std::int32_t y) {
            m_terrain.setTileLock(x, y, TileLock::House);
        });
        m_passability.update(m_terrain, m_passabilityRules, planRect(site.x, site.y));
```

### `src/sim/src/world_houses.cpp:536–566`

```cpp
        const TilePos entrance = toTilePos(data::entranceTile(type, destroyed.x, destroyed.y));
        const bool entranceRoad = m_terrain.overlayAt(entrance.x, entrance.y) == TileOverlay::Road;
        const bool roadLaid = m_terrain.lockAt(entrance.x, entrance.y) == TileLock::Digged;
        forEachPlanTile(
            m_terrain, type.plan, destroyed.x, destroyed.y,
            [this, &type, &destroyed, fenced, ruin, &random](std::int32_t tileX, std::int32_t tileY) {
                m_terrain.setTileLock(tileX, tileY, TileLock::None);
                if (fenced || ruin) {
                    setTileOverlay({.x = tileX, .y = tileY}, TileOverlay::Dig3);
                }
                const auto row = static_cast<std::size_t>(
                    tileY - destroyed.y + static_cast<std::int32_t>(data::kHousePlanPositionRow));
                const auto column = static_cast<std::size_t>(
                    tileX - destroyed.x + static_cast<std::int32_t>(data::kHousePlanPositionColumn));
                if (ruin && rubbleTile(type.plan, row, column)) {
                    m_terrain.setTileObject(
                        tileX, tileY,
                        static_cast<std::uint8_t>(kRubbleObject + random.below(kRubbleVariants)));
                }
            });
        if (fenced && entranceRoad && (destroyed.entranceHadRoad || !roadLaid)) {
            setTileOverlay(entrance, TileOverlay::Road);
        }
        // S21: a Wood site leaves no ruin, but the road its dig laid on the entrance turns to dug earth.
        if (destroyed.buildState == BuildState::Wood && entranceRoad && !destroyed.entranceHadRoad) {
            setTileOverlay(entrance, TileOverlay::Dig3);
        }
        // The cache keeps a tile's diagonal block with the tile and relabels the whole map, so the plan rect
        // covers the rubble.
        const TileRect tiles = planRect(destroyed.x, destroyed.y);
        m_passability.update(m_terrain, m_passabilityRules, tiles);
```

### `src/sim/src/plan.cpp:310–322`

```cpp
        forEachHousePlanKey(planId.slot, plan, [&](PlanKey key) { unindexPlan(key); });
        m_housePlans.get(planId)->builder = {};
        m_housePlans.kill(planId); // the site takes the plan's place in wip (ST2): no counter changes
        const data::HouseTypeDefinition& type = m_houseTypes.types[plan.type];
        data::forEachFootprintTile(type, plan.x, plan.y, [&](data::FootprintTile at, data::HousePlanTile) {
            m_terrain.setTileLock(at.x, at.y, TileLock::Fenced);
        });
        const std::int32_t x0 = plan.x - static_cast<std::int32_t>(data::kHousePlanPositionColumn);
        const std::int32_t y0 = plan.y - static_cast<std::int32_t>(data::kHousePlanPositionRow);
        const auto size = static_cast<std::int32_t>(data::kHousePlanSize);
        m_passability.update(m_terrain, m_passabilityRules, TileRect{x0, y0, x0 + size, y0 + size});
        markLogisticsDirty();
        task = BuildTask{.kind = PlanKind::House, .phase = BuildPhase::Dig, .site = site};
```
