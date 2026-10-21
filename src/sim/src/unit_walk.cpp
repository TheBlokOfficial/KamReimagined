#include <kr/sim/world.hpp>

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <utility>
#include <variant>

// The unit phase of World::tick(): steps between tiles and the actions that drive them (ADR-0009 pkt 1, 2,
// 4).

namespace kr::sim {

    bool World::walkUnit(EntityId<Unit> id, std::span<const Direction> route) {
        Unit* unit = m_units.get(id);
        if (unit == nullptr || !m_units.isAlive(id) || route.size() > WalkAction::kMaxRouteLength) {
            return false;
        }
        WalkAction walk;
        walk.route.reserve(route.size());
        for (const Direction direction : route) {
            if (static_cast<std::int32_t>(direction) >= kDirectionCount) {
                return false;
            }
            walk.route.push_back(static_cast<std::uint8_t>(direction));
        }
        unit->action = std::move(walk);
        return true;
    }

    // People by slot, then animals by slot (ADR-0009 pkt 4); groups will come first once they give orders.
    // Sequential with immediate reservation: a lower slot wins a tie for a free tile, whatever its hand.
    void World::updateUnits() {
        for (const bool animals : {false, true}) {
            m_units.forEachAlive([&](EntityId<Unit> id, Unit& unit) {
                if ((unit.owner == kNatureOwner) == animals) {
                    updateUnit(id, unit);
                }
            });
        }
    }

    // Arrival, action, new step, move, task (ADR-0009 pkt 1). The action runs before the task, so a walk a
    // task creates in tick T starts moving in tick T+1, as in KaM Remake.
    void World::updateUnit(EntityId<Unit> id, Unit& unit) {
        // A VanishTask given by this update's action did its first phase on creation, like TKMTaskDie.Create;
        // its kill waits for the next tick.
        const bool vanishing = std::holds_alternative<VanishTask>(unit.task);
        if (unit.stepTotal > 0 && unit.step == unit.stepTotal) {
            completeStep(unit);
        }

        bool advance = true;
        if (auto* stay = std::get_if<StayAction>(&unit.action)) {
            // A limited stay ends in the tick its count reaches 0, since 0 means no limit.
            if (stay->ticksLeft > 0 && --stay->ticksLeft == 0) {
                unit.action = StayAction{};
                if (unit.owner == kNatureOwner && std::holds_alternative<NoTask>(unit.task)) {
                    onAnimalActionDone(unit);
                }
            }
        } else if (auto* walk = std::get_if<WalkAction>(&unit.action)) {
            if (!updateWalk(id, unit, *walk)) {
                unit.action = StayAction{};
                stand(unit);
            }
        } else if (auto* steer = std::get_if<SteerAction>(&unit.action)) {
            advance = updateSteer(id, unit, *steer);
        }

        // Every stepping tick advances the step and the walk animation; a waiting unit keeps its frame.
        if (advance && unit.isStepping()) {
            ++unit.step;
            ++unit.animStep;
        }

        if (vanishing) {
            vanish(id, unit);
        }
    }

    void World::completeStep(Unit& unit) noexcept {
        // By the tiles, not the direction, like VertexOccupancy::rebuild.
        if (unit.tile.x != unit.next.x && unit.tile.y != unit.next.y) {
            m_vertexOccupancy.leave(unit.tile, unit.next);
        }
        unit.tile = unit.next;
        unit.step = 0;
        unit.stepTotal = 0;
        unit.exchanging = false;
    }

    bool World::updateWalk(EntityId<Unit> id, Unit& unit, WalkAction& walk) {
        if (unit.isStepping()) {
            return true; // decisions are taken on nodes only
        }
        if (walk.routeIndex >= walk.route.size()) {
            return false;
        }
        const auto direction = static_cast<Direction>(walk.route[walk.routeIndex]);
        const TilePos target = neighbour(unit.tile, direction);
        const data::StepTicks ticks = m_unitDefinitions.stepTicksOf(unit.type);
        const std::uint16_t total = isDiagonal(direction) ? ticks.diagonal : ticks.straight;
        if (!m_occupancy.contains(target) || total == 0) {
            return false;
        }
        // A held tile or a crossed vertex makes the unit wait, facing the way it came and keeping its frame;
        // the interactions that resolve the wait come later (ADR-0009 pkt 3).
        if (!m_occupancy.isFree(target) ||
            (isDiagonal(direction) && !m_vertexOccupancy.canCross(unit.tile, target))) {
            return true;
        }
        startStep(id, unit, direction, total);
        ++walk.routeIndex;
        return true;
    }

    // Reserves the next tile and frees the current one at once, so a unit updated later in the same tick may
    // already take the tile this one leaves.
    void World::startStep(EntityId<Unit> id, Unit& unit, Direction direction, std::uint16_t ticks) noexcept {
        const TilePos target = neighbour(unit.tile, direction);
        unit.direction = direction;
        unit.next = target;
        unit.step = 0;
        unit.stepTotal = ticks;
        m_occupancy.clear(unit.tile);
        m_occupancy.place(target, id.slot);
        if (isDiagonal(direction)) {
            m_vertexOccupancy.enter(unit.tile, target);
        }
    }

    // A unit that stops walking shows the still frame of its direction, like a newly placed one.
    void World::stand(Unit& unit) const noexcept {
        unit.animStep = m_unitDefinitions.types.render.stillFrames[static_cast<std::size_t>(unit.direction)];
    }

}
