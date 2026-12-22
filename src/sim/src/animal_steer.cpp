#include <kr/core/random.hpp>
#include <kr/sim/rng_domain.hpp>
#include <kr/sim/world.hpp>

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>

// Animals: the aimless Steer, the stuck test and the silent death (ADR-0009 pkt 9, unit-animal-movement.md).

namespace kr::sim {

    namespace {

        // A +-45 degree turn from `facing`, which KaM Remake weighs above the other directions.
        [[nodiscard]] bool isSideTurn(Direction facing, Direction candidate) noexcept {
            const std::int32_t offset =
                (static_cast<std::int32_t>(candidate) - static_cast<std::int32_t>(facing) + kDirectionCount) %
                kDirectionCount;
            return offset == 1 || offset == kDirectionCount - 1;
        }

        [[nodiscard]] bool isReverse(Direction from, Direction to) noexcept {
            return (static_cast<std::int32_t>(from) + kDirectionCount / 2) % kDirectionCount ==
                   static_cast<std::int32_t>(to);
        }

    }

    bool World::canSteer(UnitType type) const noexcept {
        const data::AnimalRules& rules = m_unitDefinitions.animal;
        const data::StepTicks ticks = m_unitDefinitions.stepTicksOf(type);
        return rules.turnRange > 0 && ticks.straight > 0 && ticks.diagonal > 0 &&
               rules.sideWeight + rules.otherWeight > 0;
    }

    // KaM Remake runs the stuck test only here, never while the animal moves (unit-animal-movement.md §Q1).
    void World::onAnimalActionDone(Unit& unit) const {
        if (isStuck(unit)) {
            unit.action = StayAction{.ticksLeft = 0, .locked = true};
            unit.task = VanishTask{};
        } else if (canSteer(unit.type)) {
            // A new Steer starts its walk loop from the first frame (unit-walk-animation.md Q2).
            unit.action = SteerAction{};
            unit.animStep = 0;
        } else {
            unit.action = StayAction{};
        }
    }

    // CanStepTo of KaM Remake: inside the map, held by no unit, passable for the species, the corner object
    // and the crossed vertex letting a diagonal through.
    bool World::canStepTo(const Unit& unit, Direction direction) const noexcept {
        const TilePos target = neighbour(unit.tile, direction);
        if (!m_occupancy.contains(target) || !m_occupancy.isFree(target) ||
            !m_terrainState.passability().passable(target.x, target.y, passabilityOf(unit.type))) {
            return false;
        }
        return !isDiagonal(direction) || (m_terrainState.passability().canStepDiagonal(unit.tile, target) &&
                                          m_vertexOccupancy.canCross(unit.tile, target));
    }

    // CheckAnimalIsStuck: unlike canStepTo it ignores crossed vertices, so it may pass an animal that
    // cannot actually move.
    bool World::isStuck(const Unit& unit) const noexcept {
        const Passability passability = passabilityOf(unit.type);
        if (!m_terrainState.passability().passable(unit.tile.x, unit.tile.y, passability)) {
            return true;
        }
        for (std::int32_t code = 0; code < kDirectionCount; ++code) {
            const TilePos target = neighbour(unit.tile, static_cast<Direction>(code));
            if (m_occupancy.contains(target) && m_occupancy.isFree(target) &&
                m_terrainState.passability().passable(target.x, target.y, passability) &&
                m_terrainState.passability().canStepDiagonal(unit.tile, target)) {
                return false;
            }
        }
        return true;
    }

    // ChooseNextStep of KaM Remake with our step: the turn draw always comes first, so an animal takes the
    // same number of draws whether or not the tile ahead is free.
    bool World::updateSteer(EntityId<Unit> id, Unit& unit, SteerAction& steer, bool arrived) {
        // A reserved U-turn (step 0) takes its vertex in updateUnit, whatever the action.
        if (unit.isStepping() || !canSteer(unit.type)) {
            return true;
        }
        const data::AnimalRules& rules = m_unitDefinitions.animal;
        core::RandomStream random(core::RngKey{.seed = m_seed,
                                               .domain = static_cast<std::uint16_t>(RngDomain::Animal),
                                               .salt = 0,
                                               .subject = id.slot,
                                               .nonce = m_tick});
        steer.desire = static_cast<std::uint8_t>(steer.desire + 1);
        Direction direction = unit.direction;
        const bool turn = random.below(rules.turnRange) < steer.desire || !canStepTo(unit, direction);
        bool found = true;
        if (turn) {
            steer.desire = 0;
            std::array<std::int32_t, kDirectionCount> weights{};
            std::int32_t total = 0;
            for (std::int32_t code = 0; code < kDirectionCount; ++code) {
                const auto candidate = static_cast<Direction>(code);
                if (canStepTo(unit, candidate)) {
                    weights[static_cast<std::size_t>(code)] =
                        isSideTurn(unit.direction, candidate) ? rules.sideWeight : rules.otherWeight;
                    total += weights[static_cast<std::size_t>(code)];
                }
            }
            found = total > 0;
            if (found) {
                std::int32_t pick = random.below(total);
                std::int32_t code = 0;
                while (pick >= weights[static_cast<std::size_t>(code)]) {
                    pick -= weights[static_cast<std::size_t>(code)];
                    ++code;
                }
                direction = static_cast<Direction>(code);
            }
        }

        if (!found) {
            // Aborted after stuckTicks blocked ticks; `steer` dies with the action it belongs to.
            if (++steer.stuckFor > rules.stuckTicks) {
                onAnimalActionDone(unit);
            }
            return true;
        }
        steer.stuckFor = 0;
        const data::StepTicks ticks = m_unitDefinitions.stepTicksOf(unit.type);
        const bool uTurn = arrived && isDiagonal(direction) && isReverse(unit.direction, direction);
        startStep(id, unit, direction, isDiagonal(direction) ? ticks.diagonal : ticks.straight);
        if (uTurn) {
            // Leaving and retaking a vertex in one update shows it free to nobody, so an animal pacing one
            // diagonal would block the crossing one for good. Only this U-turn waits a tick, with the vertex
            // free; any other diagonal starts at once, as in r16397 (deviations.md #14).
            m_vertexOccupancy.leave(unit.tile, unit.next);
            return false;
        }
        return true;
    }

    // CloseUnit of KaM Remake releases the tile in the update that kills the unit, not at the end of the
    // tick.
    void World::vanish(EntityId<Unit> id, const Unit& unit) noexcept {
        // kill() takes a member out of its group at once.
        assert(unit.group.empty() && "World: a dying unit still listed by its group");
        if (unit.step > 0 && unit.tile.x != unit.next.x && unit.tile.y != unit.next.y) {
            m_vertexOccupancy.leave(unit.tile, unit.next);
        }
        if (!unit.insideHouse) {
            m_occupancy.clear(unit.next);
        }
        // A unit leaving without a death (eviction, an equipped recruit); kill() counted the dead out.
        if (unit.owner < kMaxPlayers && !isDeadOrDying(unit)) {
            --m_handStats[unit.owner].units[static_cast<std::size_t>(unit.type)].quantity;
        }
        m_units.kill(id);
    }

    void World::sweepUnits() {
        m_units.sweep();
        m_groups.sweep();
        m_projectiles.sweep();
        m_houses.sweep();
        m_deliveries.sweep();
        m_housePlans.sweep();
        m_fieldPlans.sweep();
    }

}
