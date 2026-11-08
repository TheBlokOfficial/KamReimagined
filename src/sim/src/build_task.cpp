#include <kr/data/house_footprint.hpp>
#include <kr/sim/world.hpp>

#include <optional>
#include <variant>

// A builder walks to the plan it holds (ADR-0018 points 3, 8, economy-g2-construction.md A5, S4).

namespace kr::sim {

    namespace {

        [[nodiscard]] bool isIdle(const Unit& unit) noexcept {
            const auto* stay = std::get_if<StayAction>(&unit.action);
            return stay != nullptr && stay->ticksLeft == 0 && !unit.isStepping();
        }

    }

    void World::updateBuild(EntityId<Unit> id, Unit& unit) {
        auto* task = std::get_if<BuildTask>(&unit.task);
        if (task == nullptr || !isIdle(unit)) {
            return;
        }
        // Before updateDig, which ends the task on a site past Fenced.
        if (task->phase >= BuildPhase::Approach) {
            updateHit(id, unit, *task);
            return;
        }
        if (task->phase != BuildPhase::Walk) {
            updateDig(id, unit, *task);
            return;
        }
        // A5: a house plan's entrance tile itself (the house's position row, not the tile below it), a
        // field plan's own tile.
        std::optional<TilePos> target;
        if (const HousePlan* plan =
                m_housePlans.isAlive(task->housePlan) ? m_housePlans.get(task->housePlan) : nullptr) {
            const data::FootprintTile entrance =
                data::entranceTile(m_houseTypes.types[plan->type], plan->x, plan->y);
            target = TilePos{.x = entrance.x, .y = entrance.y};
        } else if (const FieldPlan* field =
                       m_fieldPlans.isAlive(task->fieldPlan) ? m_fieldPlans.get(task->fieldPlan) : nullptr) {
            target = field->tile;
        }
        if (!target) {
            dropBuild(id);
            return;
        }
        if (unit.insideHouse) {
            static_cast<void>(leaveHouse(id));
            return;
        }
        // Arrived: a house plan becomes its site (S4); the work on a field plan comes later.
        if (unit.tile == *target) {
            if (m_housePlans.isAlive(task->housePlan)) {
                openSite(id, unit, *task);
            }
            return;
        }
        // S4: no route, or the walk ended away from the target; the plan stays Open.
        if (task->walking || !walkUnitTo(id, RouteGoal{.target = *target})) {
            dropBuild(id);
            return;
        }
        task->walking = true;
    }

    void World::dropBuild(EntityId<Unit> id) {
        Unit* unit = m_units.get(id);
        const auto* task = unit != nullptr ? std::get_if<BuildTask>(&unit->task) : nullptr;
        if (task == nullptr) {
            return;
        }
        // S11: death or cancel while digging demolishes the Fenced site; the task ends first, so the
        // demolition does not touch the builder.
        if (const EntityId<House> site = task->site; task->phase == BuildPhase::Dig &&
                                                     m_houses.isAlive(site) &&
                                                     m_houses.get(site)->buildState == BuildState::Fenced) {
            unit->task = NoTask{};
            destroyHouse(site, kNoHand);
            return;
        }
        // S9, S10: the walk-out ending, or its builder lost, puts the site live with its whole wood and stone
        // cost demanded in slots 0 and 1 (L1, L2), not capped as a house's inputs are (L5).
        if (House* site = m_houses.isAlive(task->site) ? m_houses.get(task->site) : nullptr;
            task->phase == BuildPhase::WalkOut && site != nullptr && site->buildState == BuildState::Fenced) {
            site->buildState = BuildState::Wood;
            if (site->type < m_houseEconomy.size()) {
                const data::HouseBuildCost cost = m_houseEconomy[site->type].cost;
                // S15: a type that costs no wood starts in Stone.
                if (cost.wood == 0) {
                    site->buildState = BuildState::Stone;
                }
                site->openDemand[0] = m_buildWares.wood ? cost.wood : 0;
                site->openDemand[1] = m_buildWares.stone ? cost.stone : 0;
                // A type that costs nothing gets no hit, so the walk-out completes it.
                if (cost.wood + cost.stone == 0) {
                    completeSite(*site);
                }
            }
            m_logisticsDirty = true;
        }
        // get, not isAlive: a plan removed this tick still names its builder until here.
        EntityId<Unit>* builder = nullptr;
        if (HousePlan* plan = m_housePlans.get(task->housePlan); plan != nullptr) {
            builder = &plan->builder;
        } else if (FieldPlan* field = m_fieldPlans.get(task->fieldPlan); field != nullptr) {
            builder = &field->builder;
        }
        if (builder != nullptr && *builder == id) {
            *builder = {};
        }
        unit->task = NoTask{};
    }

    void World::releasePlanBuilder(EntityId<Unit> builder) {
        if (builder.empty()) {
            return;
        }
        dropBuild(builder);
        // A walk that cannot be given up yet ends on its own; the builder is free where it stops.
        static_cast<void>(abandonWalk(builder));
    }

}
