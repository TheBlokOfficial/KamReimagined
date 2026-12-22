#include <kr/sim/world.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <variant>

// A builder on a field plan's tile works it (economy-g2-construction.md F1, F2, F3, F5, F6, F8, F9, P15).
// Each field kind runs its own phases (road F1, corn F3, wine F4) in the same task phase.

namespace kr::sim {

    namespace {

        constexpr std::uint16_t kRoadPhaseTicks = 11;
        constexpr std::uint16_t kRoadWaitTicks = 30; // F1 phase 4, repeated until the stone comes
        constexpr std::uint16_t kRoadLastTicks = 5;
        constexpr std::uint8_t kRoadWaitStep = fieldWorkWaitStep(PlanKind::Road);

        constexpr std::uint16_t kCornHitTicks = 11;
        constexpr std::uint8_t kCornHits = 10;
        constexpr std::uint16_t kCornLastTicks = 5;
        constexpr std::uint8_t kCornPlowStep = 2 + kCornHits; // steps 2..11 run the hits
        static_assert(kCornPlowStep + 1 == kCornWorkSteps);

        // F4's stays by phase, phase 5 repeated until the wood comes.
        constexpr std::array<std::uint16_t, 7> kWineTicks{48, 24, 24, 30, 30, 88, 5};
        constexpr std::uint8_t kWineWaitStep = fieldWorkWaitStep(PlanKind::Wine);
        static_assert(kWineTicks.size() + 1 == kWineWorkSteps);

        // The stay after a phase's effect; the walk frame is held, not animated.
        [[nodiscard]] StayAction fieldStay(std::uint16_t ticks, data::UnitAction anim) noexcept {
            return StayAction{
                .ticksLeft = ticks, .locked = true, .anim = anim, .animate = anim != data::UnitAction::Walk};
        }

        // A stay of the wait for the ware: Remake holds Work1's first frame, not the digging loop.
        void waitStay(Unit& unit, std::uint16_t ticks) noexcept {
            unit.action = StayAction{.ticksLeft = ticks, .locked = true, .anim = data::UnitAction::Work1};
            unit.animStep = 0;
        }

        // The road's lock, overlay or objects changed: the 3x3 around the tile, and every tile next to one
        // whose object a road may remove (killObjectsByRoad).
        [[nodiscard]] TileRect roadRect(TilePos tile) noexcept {
            return TileRect{tile.x - 1, tile.y - 1, tile.x + 3, tile.y + 3};
        }

    }

    void World::startFieldWork(EntityId<Unit> id, Unit& unit, BuildTask& task) {
        FieldPlan* plan = m_fieldPlans.get(task.fieldPlan);
        // F6: the point of no return; the plan goes as openSite's does, without PlanRemoved, and the
        // kind's lock keeps the tile unplannable (F5).
        const TilePos tile = plan->tile;
        const PlanKind kind = plan->kind;
        unindexPlan({.tile = static_cast<std::uint32_t>(terrain().tileIndex(tile.x, tile.y)),
                     .field = true,
                     .slot = task.fieldPlan.slot});
        plan->builder = {};
        m_fieldPlans.kill(task.fieldPlan);
        task = BuildTask{.kind = kind, .phase = BuildPhase::FieldWork, .tile = tile, .step = 1};
        updateFieldWork(id, unit, task);
    }

    void World::refreshFieldWork(TilePos tile) {
        m_terrainState.legacyPassability().update(terrain(), passabilityRules(), roadRect(tile));
        markLogisticsDirty();
    }

    void World::setTileOverlay(TilePos tile, TileOverlay overlay) noexcept {
        if (terrain().overlayAt(tile.x, tile.y) == overlay) {
            return;
        }
        m_terrainState.legacyTerrain().setTileOverlay(tile.x, tile.y, overlay);
        // A vertex rectangle covers the tiles [x0 - 1, x1), so the tile's top-left corner covers the tile.
        m_terrainState.legacyPending().include(tile.x, tile.y, TerrainDirtyMask::Overlay);
    }

    void World::updateCornWork(Unit& unit, BuildTask& task) {
        const TilePos tile = task.tile;
        if (task.step == 1) {
            // F3 phase 1 takes no time: the first hit starts in the same update.
            m_terrainState.legacyTerrain().setTileLock(tile.x, tile.y, TileLock::FieldWork);
            refreshFieldWork(tile);
            task.step = 2;
        }
        if (task.step < kCornPlowStep) {
            // Phase 2's hits, each effect at the start of its hit.
            const int hit = task.step - 1;
            if (hit == 2) {
                setTileOverlay(tile, TileOverlay::None);
            } else if (hit == 6) {
                if (m_treeRules.isWineOrCorn(terrain().objectAt(tile.x, tile.y))) {
                    m_terrainState.legacyTerrain().setTileObject(tile.x, tile.y, Terrain::kNoObject);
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
                    m_terrainState.legacyTerrain().setTileObject(tile.x, tile.y, stage.object);
                }
                setField({.tile = static_cast<std::uint32_t>(terrain().tileIndex(tile.x, tile.y)),
                          .kind = FieldKind::Corn,
                          .age = 0});
            }
            m_terrainState.legacyTerrain().setTileLock(tile.x, tile.y, TileLock::None);
            refreshFieldWork(tile);
            unit.action = fieldStay(kCornLastTicks, data::UnitAction::Walk);
        } else {
            unit.action = StayAction{};
            unit.task = NoTask{};
            unit.thought = UnitThought::None;
            return;
        }
        ++task.step;
    }

    void World::updateWineWork(Unit& unit, BuildTask& task) {
        const TilePos tile = task.tile;
        if (task.step > kWineTicks.size()) {
            unit.action = StayAction{};
            unit.task = NoTask{};
            unit.thought = UnitThought::None;
            return;
        }
        // Remake thinks of building only on the walk, of the wood from the init until the hand-over.
        switch (task.step) {
        case 1:
            unit.thought = UnitThought::None;
            m_terrainState.legacyTerrain().setTileLock(tile.x, tile.y, TileLock::FieldWork);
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
            break;
        case 6:
            unit.thought = UnitThought::None;
            break;
        case 7:
            // The field at age 1 (F7): its stage's object replaces whatever stands on the tile, and its
            // ground replaces the soil overlay (a field with an overlay is not worked, W2).
            if (const auto index = data::fieldStageIndex(m_fieldStages.wine, 1, false)) {
                setTileOverlay(tile, TileOverlay::None);
                m_terrainState.legacyTerrain().setTileObject(tile.x, tile.y,
                                                             m_fieldStages.wine[*index].object);
                setField({.tile = static_cast<std::uint32_t>(terrain().tileIndex(tile.x, tile.y)),
                          .kind = FieldKind::Wine,
                          .age = 1});
            }
            m_terrainState.legacyTerrain().setTileLock(tile.x, tile.y, TileLock::None);
            refreshFieldWork(tile);
            break;
        default:
            break;
        }
        // Work1 up to the wait, its first frame held through the wait's two phases, Work2 after the wood,
        // the walk frame held in the last stay.
        const std::uint16_t ticks = kWineTicks[static_cast<std::size_t>(task.step - 1)];
        if (task.step == kWineWaitStep - 1 || task.step == kWineWaitStep) {
            waitStay(unit, ticks);
        } else {
            unit.action = fieldStay(ticks, task.step < kWineWaitStep ? data::UnitAction::Work1
                                           : task.step == 6          ? data::UnitAction::Work2
                                                                     : data::UnitAction::Walk);
        }
        // The step stays: only the hand-over moves it on (F9).
        if (task.step != kWineWaitStep) {
            ++task.step;
        }
    }

    void World::updateFieldWork(EntityId<Unit>, Unit& unit, BuildTask& task) {
        if (task.kind == PlanKind::Corn) {
            updateCornWork(unit, task);
            return;
        }
        if (task.kind == PlanKind::Wine) {
            updateWineWork(unit, task);
            return;
        }
        const TilePos tile = task.tile;
        // Remake plays Work1 up to the wait, holds its first frame through the wait, plays Work2 after it and
        // holds the walk frame in the last stay.
        const auto stay = [&](std::uint16_t ticks, data::UnitAction anim) {
            unit.action = fieldStay(ticks, anim);
        };
        const auto refresh = [&] { refreshFieldWork(tile); };
        // Remake thinks of building only on the walk, of the stone through the wait.
        switch (task.step) {
        case 1:
            unit.thought = UnitThought::None;
            m_terrainState.legacyTerrain().setTileLock(tile.x, tile.y, TileLock::RoadWork);
            refresh();
            task.wareDemand = true;
            stay(kRoadPhaseTicks, data::UnitAction::Work1);
            break;
        case 2:
            setTileOverlay(tile, TileOverlay::None);
            setTileOverlay(tile, TileOverlay::Dig1);
            stay(kRoadPhaseTicks, data::UnitAction::Work1);
            break;
        case 3:
            setTileOverlay(tile, TileOverlay::Dig2);
            stay(kRoadPhaseTicks, data::UnitAction::Work1);
            break;
        case kRoadWaitStep:
            // The step stays: only the hand-over moves it on (F9).
            waitStay(unit, kRoadWaitTicks);
            unit.thought = UnitThought::Stone;
            return;
        case 5:
            unit.thought = UnitThought::None;
            stay(kRoadPhaseTicks, data::UnitAction::Work2);
            break;
        case 6:
            setTileOverlay(tile, TileOverlay::Dig3);
            stay(kRoadPhaseTicks, data::UnitAction::Work2);
            break;
        case 7: {
            setTileOverlay(tile, TileOverlay::Dig4);
            flattenSiteTile(tile);
            // Only a crop goes now; the field under the road ends with it (P15).
            if (m_treeRules.isWineOrCorn(terrain().objectAt(tile.x, tile.y))) {
                m_terrainState.legacyTerrain().setTileObject(tile.x, tile.y, Terrain::kNoObject);
            }
            const auto index = static_cast<std::uint32_t>(terrain().tileIndex(tile.x, tile.y));
            if (const auto field = std::ranges::lower_bound(m_fields, index, {}, &FieldEntry::tile);
                field != m_fields.end() && field->tile == index) {
                m_fieldWrites.emplace_back(index, *field);
                m_fields.erase(field);
                m_terrainState.legacyPassability().setCropField(index, false);
                m_terrainState.legacyPending().include(tile.x, tile.y, TerrainDirtyMask::Field);
            }
            refresh();
            stay(kRoadPhaseTicks, data::UnitAction::Work2);
            break;
        }
        case 8:
            setTileOverlay(tile, TileOverlay::Road);
            killObjectsByRoad(tile);
            m_terrainState.legacyTerrain().setTileLock(tile.x, tile.y, TileLock::None);
            refresh();
            stay(kRoadLastTicks, data::UnitAction::Walk);
            break;
        default:
            unit.action = StayAction{};
            unit.task = NoTask{};
            unit.thought = UnitThought::None;
            return;
        }
        ++task.step;
    }

    void World::dropFieldWork(const BuildTask& task) {
        // From the kind's last step on, its last phase has released the lock already.
        if (task.phase != BuildPhase::FieldWork || task.step >= fieldWorkSteps(task.kind) ||
            terrain().lockAt(task.tile.x, task.tile.y) != fieldWorkLock(task.kind)) {
            return;
        }
        m_terrainState.legacyTerrain().setTileLock(task.tile.x, task.tile.y, TileLock::None);
        refreshFieldWork(task.tile);
    }

    std::optional<std::uint8_t> World::buildDemandWare(const BuildTask& task) const noexcept {
        return task.kind == PlanKind::Road   ? m_buildWares.stone
               : task.kind == PlanKind::Wine ? m_buildWares.wood
                                             : std::nullopt;
    }

    bool World::builderDemandOpen(EntityId<Unit> builder, std::uint8_t ware) const noexcept {
        const Unit* unit = m_units.isAlive(builder) ? m_units.get(builder) : nullptr;
        const auto* task = unit != nullptr ? std::get_if<BuildTask>(&unit->task) : nullptr;
        return task != nullptr && task->phase == BuildPhase::FieldWork && task->wareDemand &&
               !task->wareInTransit && buildDemandWare(*task) == ware;
    }

    void World::killObjectsByRoad(TilePos road) {
        const auto hasRoad = [&](std::int32_t x, std::int32_t y) {
            return terrain().containsTile(x, y) && terrain().overlayAt(x, y) == TileOverlay::Road;
        };
        const auto kill = [&](std::int32_t x, std::int32_t y, data::KillByRoad rule) {
            if (terrain().containsTile(x, y) && m_treeRules.killByRoad(terrain().objectAt(x, y)) == rule) {
                m_terrainState.legacyTerrain().setTileObject(x, y, Terrain::kNoObject);
            }
        };
        // The new road can complete the road square around the NW vertex of these four tiles.
        constexpr std::array<std::array<std::int32_t, 2>, 4> kCorners{{{0, 0}, {1, 0}, {0, 1}, {1, 1}}};
        for (const auto [dx, dy] : kCorners) {
            const std::int32_t x = road.x + dx;
            const std::int32_t y = road.y + dy;
            if (hasRoad(x - 1, y) && hasRoad(x - 1, y - 1) && hasRoad(x, y - 1) && hasRoad(x, y)) {
                kill(x, y, data::KillByRoad::NwCorner);
            }
        }
        if (hasRoad(road.x - 1, road.y)) {
            kill(road.x, road.y, data::KillByRoad::West);
        }
        if (hasRoad(road.x + 1, road.y)) {
            kill(road.x + 1, road.y, data::KillByRoad::West);
        }
    }

    bool World::handOverBuildWare(EntityId<Unit> builder, std::uint8_t ware) {
        Unit* unit = m_units.isAlive(builder) ? m_units.get(builder) : nullptr;
        auto* task = unit != nullptr ? std::get_if<BuildTask>(&unit->task) : nullptr;
        // F9: the step names the wait from the start of the phase before it (the road's 3, the wine's 4)
        // on, so the ware is taken during that phase's stay.
        if (task == nullptr || task->phase != BuildPhase::FieldWork || !task->wareDemand ||
            task->step != fieldWorkWaitStep(task->kind) || buildDemandWare(*task) != ware) {
            return false;
        }
        task->wareDemand = false;
        task->wareInTransit = false; // the carrier's record closes without reopening the demand
        ++task->step;
        unit->action = StayAction{}; // the stay is cut: phase 5 runs at the next update
        return true;
    }

}
