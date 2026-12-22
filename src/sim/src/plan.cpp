#include "footprint_pos.hpp"

#include <kr/data/house_footprint.hpp>
#include <kr/sim/build_query.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <cstdint>
#include <span>
#include <utility>
#include <variant>
#include <vector>

namespace kr::sim {

    namespace {

        [[nodiscard]] bool isFieldKind(PlanKind kind) noexcept {
            return kind == PlanKind::Road || kind == PlanKind::Corn || kind == PlanKind::Wine;
        }

        // The index key of a tile on the map; maps are far below 2^32 tiles.
        [[nodiscard]] std::uint32_t tileKey(const Terrain& terrain, std::int32_t x, std::int32_t y) noexcept {
            return static_cast<std::uint32_t>(terrain.tileIndex(x, y));
        }

    }

    std::span<const PlanOnTile> World::plansAt(TilePos tile) const noexcept {
        if (!terrain().containsTile(tile.x, tile.y)) {
            return {};
        }
        const std::uint32_t index = tileKey(terrain(), tile.x, tile.y);
        const auto first = std::ranges::lower_bound(m_planKeys, PlanKey{.tile = index});
        const auto last = std::ranges::lower_bound(m_planKeys, PlanKey{.tile = index + 1});
        return std::span<const PlanOnTile>(m_planOnTile)
            .subspan(static_cast<std::size_t>(first - m_planKeys.begin()),
                     static_cast<std::size_t>(last - first));
    }

    template <class Visit>
    void World::forEachHousePlanKey(std::uint32_t slot, const HousePlan& plan, Visit&& visit) {
        data::forEachFootprintTile(
            m_houseTypes.types[plan.type], plan.x, plan.y, [&](data::FootprintTile at, data::HousePlanTile) {
                if (terrain().containsTile(at.x, at.y)) {
                    visit(PlanKey{.tile = tileKey(terrain(), at.x, at.y), .field = false, .slot = slot});
                }
            });
    }

    void World::indexPlan(PlanKey key, PlanOnTile plan) {
        const auto at = std::ranges::lower_bound(m_planKeys, key);
        const auto offset = at - m_planKeys.begin();
        m_planKeys.insert(at, key);
        m_planOnTile.insert(m_planOnTile.begin() + offset, plan);
    }

    void World::unindexPlan(PlanKey key) {
        const auto at = std::ranges::lower_bound(m_planKeys, key);
        if (at != m_planKeys.end() && *at == key) {
            m_planOnTile.erase(m_planOnTile.begin() + (at - m_planKeys.begin()));
            m_planKeys.erase(at);
        }
    }

    void World::rebuildPlanIndex() {
        // One sort instead of a sorted insert per key: a save may hold tens of thousands of road plans.
        std::vector<std::pair<PlanKey, PlanOnTile>> entries;
        m_housePlans.forEachAlive([&](EntityId<HousePlan> id, const HousePlan& plan) {
            forEachHousePlanKey(id.slot, plan, [&](PlanKey key) {
                entries.emplace_back(key, PlanOnTile{.kind = PlanKind::House, .hand = plan.hand});
            });
        });
        m_fieldPlans.forEachAlive([&](EntityId<FieldPlan> id, const FieldPlan& plan) {
            entries.emplace_back(
                PlanKey{.tile = tileKey(terrain(), plan.tile.x, plan.tile.y), .field = true, .slot = id.slot},
                PlanOnTile{.kind = plan.kind, .hand = plan.hand});
        });
        // Keys are unique (one per pool slot and tile), so the order does not depend on the sort.
        std::ranges::sort(entries, {}, &std::pair<PlanKey, PlanOnTile>::first);
        m_planKeys.clear();
        m_planOnTile.clear();
        m_planKeys.reserve(entries.size());
        m_planOnTile.reserve(entries.size());
        for (const auto& [key, plan] : entries) {
            m_planKeys.push_back(key);
            m_planOnTile.push_back(plan);
        }
    }

    bool World::plansMatchWorld() const {
        bool valid = builderLinksHold();
        // The anchor bound keeps the footprint arithmetic from overflowing.
        constexpr auto margin = static_cast<std::int32_t>(data::kHousePlanSize);
        m_housePlans.forEach([&](EntityId<HousePlan>, const HousePlan& plan) {
            valid = valid && plan.hand < kMaxPlayers && plan.type < m_houseTypes.types.size() &&
                    plan.x >= -margin && plan.x <= terrain().width() + margin && plan.y >= -margin &&
                    plan.y <= terrain().height() + margin;
            if (valid) {
                data::forEachFootprintTile(m_houseTypes.types[plan.type], plan.x, plan.y,
                                           [&](data::FootprintTile at, data::HousePlanTile) {
                                               valid = valid && terrain().containsTile(at.x, at.y);
                                           });
            }
        });
        m_fieldPlans.forEach([&](EntityId<FieldPlan>, const FieldPlan& plan) {
            valid = valid && plan.hand < kMaxPlayers && isFieldKind(plan.kind) &&
                    terrain().containsTile(plan.tile.x, plan.tile.y);
        });
        return valid;
    }

    bool World::builderLinksHold() const {
        bool valid = true;
        // A plan's builder is a living builder of its hand whose task targets the plan; a dying plan has
        // none.
        const auto holdsTask = [&](EntityId<Unit> id, std::uint8_t hand, const auto& matches) {
            const Unit* unit = m_units.isAlive(id) ? m_units.get(id) : nullptr;
            const auto* task = unit != nullptr ? std::get_if<BuildTask>(&unit->task) : nullptr;
            return task != nullptr && m_builderType.has_value() && unit->type == *m_builderType &&
                   unit->owner == hand && matches(*task);
        };
        m_housePlans.forEach([&](EntityId<HousePlan> id, const HousePlan& plan) {
            valid = valid &&
                    (plan.builder.empty() || (m_housePlans.isAlive(id) &&
                                              holdsTask(plan.builder, plan.hand, [&](const BuildTask& task) {
                                                  return task.kind == PlanKind::House && task.housePlan == id;
                                              })));
        });
        m_fieldPlans.forEach([&](EntityId<FieldPlan> id, const FieldPlan& plan) {
            valid = valid &&
                    (plan.builder.empty() || (m_fieldPlans.isAlive(id) &&
                                              holdsTask(plan.builder, plan.hand, [&](const BuildTask& task) {
                                                  return task.kind == plan.kind && task.fieldPlan == id;
                                              })));
        });
        // Every task's plan lives and names its builder, so no two builders share a plan. A digging task's
        // site lives Fenced in the builder's hand, and no other task names it; a hitting task's lives Wood or
        // Stone there (Done for a repair), named by at most its type's maxBuilders tasks (S18).
        std::vector<std::uint32_t> sites;
        std::vector<std::pair<std::uint32_t, std::uint8_t>> hitSites; // slot, maxBuilders
        std::vector<std::pair<std::uint32_t, TileLock>> workLocks;    // tile index, lock
        m_units.forEachAlive([&](EntityId<Unit> id, const Unit& unit) {
            const auto* task = std::get_if<BuildTask>(&unit.task);
            if (task == nullptr) {
                return;
            }
            // F6: a field's work holds no plan or site, only its tile's lock until the last phase.
            if (task->phase == BuildPhase::FieldWork) {
                if (!terrain().containsTile(task->tile.x, task->tile.y)) {
                    valid = false;
                } else if (task->step < fieldWorkSteps(task->kind)) {
                    const TileLock lock = fieldWorkLock(task->kind);
                    valid = valid && terrain().lockAt(task->tile.x, task->tile.y) == lock;
                    workLocks.emplace_back(tileKey(terrain(), task->tile.x, task->tile.y), lock);
                }
                return;
            }
            if (task->phase != BuildPhase::Walk) {
                const House* site = m_houses.isAlive(task->site) ? m_houses.get(task->site) : nullptr;
                const bool hitting = task->phase >= BuildPhase::Approach;
                valid =
                    valid && site != nullptr && site->owner == unit.owner &&
                    (task->repair ? site->buildState == BuildState::Done
                     : hitting ? site->buildState == BuildState::Wood || site->buildState == BuildState::Stone
                               : site->buildState == BuildState::Fenced);
                if (!hitting) {
                    sites.push_back(task->site.slot);
                } else if (site != nullptr) {
                    hitSites.emplace_back(task->site.slot, m_houseTypes.types[site->type].maxBuilders);
                }
                return;
            }
            const EntityId<Unit>* builder = nullptr;
            if (task->kind == PlanKind::House && m_housePlans.isAlive(task->housePlan)) {
                builder = &m_housePlans.get(task->housePlan)->builder;
            } else if (task->kind != PlanKind::House && m_fieldPlans.isAlive(task->fieldPlan)) {
                builder = &m_fieldPlans.get(task->fieldPlan)->builder;
            }
            valid = valid && builder != nullptr && *builder == id;
        });
        std::ranges::sort(sites);
        std::ranges::sort(hitSites);
        for (auto run = hitSites.begin(); valid && run != hitSites.end();) {
            const auto end =
                std::find_if(run, hitSites.end(), [&](const auto& site) { return site != *run; });
            valid = end - run <= run->second;
            run = end;
        }
        // The other direction: every RoadWork or FieldWork lock belongs to exactly one such task, since
        // nothing else clears it.
        std::ranges::sort(workLocks);
        const auto tileOf = [](const auto& work) { return work.first; };
        valid = valid && std::ranges::adjacent_find(workLocks, {}, tileOf) == workLocks.end();
        const std::span<const std::uint8_t> locks = terrain().locks();
        for (std::size_t index = 0; valid && index < locks.size(); ++index) {
            const auto lock = static_cast<TileLock>(locks[index]);
            if (lock == TileLock::RoadWork || lock == TileLock::FieldWork) {
                valid =
                    std::ranges::binary_search(workLocks, std::pair{static_cast<std::uint32_t>(index), lock});
            }
        }
        return valid && std::ranges::adjacent_find(sites) == sites.end();
    }

    EntityId<HousePlan> World::placeHousePlan(std::uint8_t hand, std::uint8_t type, std::int32_t x,
                                              std::int32_t y) {
        if (hand >= kMaxPlayers) {
            return {};
        }
        EntityId<HousePlan> id;
        if (checkHousePlan(*this, WorldBuildInputs(*this), hand, type, x, y).valid) {
            id = m_housePlans.create(HousePlan{.hand = hand, .type = type, .x = x, .y = y});
        }
        if (id.empty()) {
            m_events.emplace_back(
                PlanRejected{.hand = hand, .kind = PlanKind::House, .x = x, .y = y, .type = type});
            return {};
        }
        forEachHousePlanKey(id.slot, *m_housePlans.get(id),
                            [&](PlanKey key) { indexPlan(key, {.kind = PlanKind::House, .hand = hand}); });
        ++m_handStats[hand].houses[type].wip;
        m_events.emplace_back(
            PlanPlaced{.hand = hand, .kind = PlanKind::House, .x = x, .y = y, .type = type});
        return id;
    }

    bool World::housePlanHolds(EntityId<HousePlan> id, bool live) {
        const HousePlan plan = *m_housePlans.get(id);
        forEachHousePlanKey(id.slot, plan, [&](PlanKey key) { unindexPlan(key); });
        const bool holds =
            checkHousePlan(*this, WorldBuildInputs(*this, live), plan.hand, plan.type, plan.x, plan.y).valid;
        forEachHousePlanKey(id.slot, plan, [&](PlanKey key) {
            indexPlan(key, {.kind = PlanKind::House, .hand = plan.hand});
        });
        return holds;
    }

    void World::recheckPlans() {
        // Whether `hand`'s view changed on a tile of [x0, x1] x [y0, y1], clipped to the map.
        const auto changedIn = [&](std::uint8_t hand, std::int32_t x0, std::int32_t y0, std::int32_t x1,
                                   std::int32_t y1) {
            const std::span<const std::uint32_t> tiles = m_fog.viewChanged(hand);
            x0 = std::max(x0, 0);
            x1 = std::min(x1, terrain().width() - 1);
            for (std::int32_t y = std::max(y0, 0);
                 !tiles.empty() && x0 <= x1 && y <= std::min(y1, terrain().height() - 1); ++y) {
                const auto at = std::ranges::lower_bound(tiles, tileKey(terrain(), x0, y));
                if (at != tiles.end() && *at <= tileKey(terrain(), x1, y)) {
                    return true;
                }
            }
            return false;
        };
        // Checked after collecting, so a removal never runs inside a pool walk; a removal only frees ground.
        std::vector<EntityId<HousePlan>> houses;
        m_housePlans.forEachAlive([&](EntityId<HousePlan> id, const HousePlan& plan) {
            const std::int32_t x0 = plan.x - static_cast<std::int32_t>(data::kHousePlanPositionColumn) - 1;
            const std::int32_t y0 = plan.y - static_cast<std::int32_t>(data::kHousePlanPositionRow) - 1;
            const auto edge = static_cast<std::int32_t>(data::kHousePlanSize) + 1; // the area and its ring
            if (changedIn(plan.hand, x0, y0, x0 + edge, y0 + edge)) {
                houses.push_back(id);
            }
        });
        for (const EntityId<HousePlan> id : houses) {
            if (!housePlanHolds(id, false)) {
                const HousePlan plan = *m_housePlans.get(id);
                const TilePos entrance =
                    toTilePos(data::entranceTile(m_houseTypes.types[plan.type], plan.x, plan.y));
                static_cast<void>(removeHousePlan(plan.hand, entrance));
            }
        }
        std::vector<EntityId<FieldPlan>> fields;
        m_fieldPlans.forEachAlive([&](EntityId<FieldPlan> id, const FieldPlan& plan) {
            if (changedIn(plan.hand, plan.tile.x, plan.tile.y, plan.tile.x, plan.tile.y)) {
                fields.push_back(id);
            }
        });
        for (const EntityId<FieldPlan> id : fields) {
            const FieldPlan plan = *m_fieldPlans.get(id);
            if (!fieldPlanHolds(plan)) {
                static_cast<void>(removeFieldPlan(plan.hand, plan.tile));
            }
        }
    }

    void World::openSite(EntityId<Unit> id, Unit& unit, BuildTask& task) {
        const EntityId<HousePlan> planId = task.housePlan;
        const HousePlan plan = *m_housePlans.get(planId);
        // P5 again on the live ground: the builder stands there, though the plan's far ring may lie outside
        // his sight.
        const bool holds = housePlanHolds(planId, true);
        const EntityId<House> site = holds ? m_houses.create(House{.type = plan.type,
                                                                   .owner = plan.hand,
                                                                   .x = plan.x,
                                                                   .y = plan.y,
                                                                   .workAnimStart = m_tick,
                                                                   .buildState = BuildState::Fenced})
                                           : EntityId<House>{};
        if (site.empty()) {
            if (holds) {
                dropBuild(id); // no room in the house pool: the plan stays Open
            } else {
                const TilePos entrance =
                    toTilePos(data::entranceTile(m_houseTypes.types[plan.type], plan.x, plan.y));
                static_cast<void>(removeHousePlan(plan.hand, entrance));
            }
            return;
        }
        forEachHousePlanKey(planId.slot, plan, [&](PlanKey key) { unindexPlan(key); });
        m_housePlans.get(planId)->builder = {};
        m_housePlans.kill(planId); // the site takes the plan's place in wip (ST2): no counter changes
        const data::HouseTypeDefinition& type = m_houseTypes.types[plan.type];
        data::forEachFootprintTile(type, plan.x, plan.y, [&](data::FootprintTile at, data::HousePlanTile) {
            m_terrainState.legacyTerrain().setTileLock(at.x, at.y, TileLock::Fenced);
        });
        const std::int32_t x0 = plan.x - static_cast<std::int32_t>(data::kHousePlanPositionColumn);
        const std::int32_t y0 = plan.y - static_cast<std::int32_t>(data::kHousePlanPositionRow);
        const auto size = static_cast<std::int32_t>(data::kHousePlanSize);
        m_terrainState.legacyPassability().update(terrain(), passabilityRules(),
                                                  TileRect{x0, y0, x0 + size, y0 + size});
        markLogisticsDirty();
        task = BuildTask{.kind = PlanKind::House, .phase = BuildPhase::Dig, .site = site};
        unit.thought = UnitThought::None;                         // the walk's thought ends at the site
        unit.action = StayAction{.ticksLeft = 2, .locked = true}; // S4
    }

    EntityId<FieldPlan> World::addFieldPlan(std::uint8_t hand, TilePos tile, PlanKind kind) {
        if (hand >= kMaxPlayers) {
            return {};
        }
        EntityId<FieldPlan> id;
        if (isFieldKind(kind) && canPlanField(*this, WorldBuildInputs(*this), hand, tile, kind)) {
            id = m_fieldPlans.create(FieldPlan{.hand = hand, .kind = kind, .tile = tile});
        }
        if (id.empty()) {
            m_events.emplace_back(PlanRejected{.hand = hand, .kind = kind, .x = tile.x, .y = tile.y});
            return {};
        }
        indexPlan({.tile = tileKey(terrain(), tile.x, tile.y), .field = true, .slot = id.slot},
                  {.kind = kind, .hand = hand});
        m_events.emplace_back(PlanPlaced{.hand = hand, .kind = kind, .x = tile.x, .y = tile.y});
        return id;
    }

    bool World::removeHousePlan(std::uint8_t hand, TilePos tile) {
        if (hand >= kMaxPlayers || !terrain().containsTile(tile.x, tile.y)) {
            return false;
        }
        // Own plans keep a gap (P7), so at most one of the hand's covers the tile.
        const std::uint32_t index = tileKey(terrain(), tile.x, tile.y);
        const auto first = std::ranges::lower_bound(m_planKeys, PlanKey{.tile = index});
        for (auto at = first; at != m_planKeys.end() && at->tile == index && !at->field; ++at) {
            const EntityId<HousePlan> id = m_housePlans.idAt(at->slot);
            const HousePlan plan = *m_housePlans.get(id);
            if (plan.hand != hand) {
                continue;
            }
            releasePlanBuilder(plan.builder);
            forEachHousePlanKey(id.slot, plan, [&](PlanKey key) { unindexPlan(key); });
            m_housePlans.kill(id);
            --m_handStats[hand].houses[plan.type].wip;
            m_events.emplace_back(PlanRemoved{
                .hand = hand, .kind = PlanKind::House, .x = plan.x, .y = plan.y, .type = plan.type});
            return true;
        }
        return false;
    }

    bool World::removeFieldPlan(std::uint8_t hand, TilePos tile) {
        if (hand >= kMaxPlayers || !terrain().containsTile(tile.x, tile.y)) {
            return false;
        }
        const std::uint32_t index = tileKey(terrain(), tile.x, tile.y);
        const auto first = std::ranges::lower_bound(m_planKeys, PlanKey{.tile = index, .field = true});
        for (auto at = first; at != m_planKeys.end() && at->tile == index; ++at) {
            const EntityId<FieldPlan> id = m_fieldPlans.idAt(at->slot);
            const FieldPlan plan = *m_fieldPlans.get(id);
            if (plan.hand != hand) {
                continue;
            }
            releasePlanBuilder(plan.builder);
            unindexPlan(*at);
            m_fieldPlans.kill(id);
            m_events.emplace_back(PlanRemoved{.hand = hand, .kind = plan.kind, .x = tile.x, .y = tile.y});
            return true;
        }
        return false;
    }

    void World::apply(std::uint8_t hand, const PlaceHousePlan& command) {
        static_cast<void>(placeHousePlan(hand, command.type, command.x, command.y));
    }

    void World::apply(std::uint8_t hand, const RemoveHousePlan& command) {
        static_cast<void>(removeHousePlan(hand, command.tile));
    }

    void World::apply(std::uint8_t hand, const AddFieldPlan& command) {
        static_cast<void>(addFieldPlan(hand, command.tile, command.kind));
    }

    void World::apply(std::uint8_t hand, const RemoveFieldPlan& command) {
        static_cast<void>(removeFieldPlan(hand, command.tile));
    }

}
