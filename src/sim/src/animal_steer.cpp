#include <kr/core/random.hpp>
#include <kr/sim/rng_domain.hpp>
#include <kr/sim/world.hpp>

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>

// Animals: the aimless Steer, the stuck test and the silent death (ADR-0009 pkt 9, animal-movement.md).

namespace kr::sim {

    namespace {

        // data::UnitPassability and Passability list tpWalk, tpWolf, tpFish, tpCrab in the same order.
        [[nodiscard]] Passability passabilityOf(const UnitDefinitions& definitions, UnitType type) noexcept {
            return static_cast<Passability>(
                definitions.types.types[static_cast<std::size_t>(type)].passability);
        }

        // A +-45 degree turn from `facing`, which KaM Remake weighs above the other directions.
        [[nodiscard]] bool isSideTurn(Direction facing, Direction candidate) noexcept {
            const std::int32_t offset =
                (static_cast<std::int32_t>(candidate) - static_cast<std::int32_t>(facing) + kDirectionCount) %
                kDirectionCount;
            return offset == 1 || offset == kDirectionCount - 1;
        }

    }

    bool World::canSteer(UnitType type) const noexcept {
        const data::AnimalRules& rules = m_unitDefinitions.animal;
        const data::StepTicks ticks = m_unitDefinitions.stepTicksOf(type);
        return rules.turnRange > 0 && ticks.straight > 0 && ticks.diagonal > 0 &&
               rules.sideWeight + rules.otherWeight > 0;
    }

    // KaM Remake runs the stuck test only here, never while the animal moves (animal-movement.md §Q1).
    void World::onAnimalActionDone(Unit& unit) const {
        if (isStuck(unit)) {
            unit.action = StayAction{.ticksLeft = 0, .locked = true};
            unit.task = VanishTask{};
        } else if (canSteer(unit.type)) {
            unit.action = SteerAction{};
        } else {
            unit.action = StayAction{};
        }
    }

    // CanStepTo of KaM Remake: inside the map, held by no unit, passable for the species, the corner object
    // and the crossed vertex letting a diagonal through.
    bool World::canStepTo(const Unit& unit, Direction direction) const noexcept {
        const TilePos target = neighbour(unit.tile, direction);
        if (!m_occupancy.contains(target) || !m_occupancy.isFree(target) ||
            !m_passability.passable(target.x, target.y, passabilityOf(m_unitDefinitions, unit.type))) {
            return false;
        }
        return !isDiagonal(direction) || (m_passability.canStepBetween(unit.tile, target) &&
                                          m_vertexOccupancy.canCross(unit.tile, target));
    }

    // CheckAnimalIsStuck: unlike canStepTo it ignores crossed vertices, so it may pass an animal that
    // cannot actually move.
    bool World::isStuck(const Unit& unit) const noexcept {
        const Passability passability = passabilityOf(m_unitDefinitions, unit.type);
        if (!m_passability.passable(unit.tile.x, unit.tile.y, passability)) {
            return true;
        }
        for (std::int32_t code = 0; code < kDirectionCount; ++code) {
            const TilePos target = neighbour(unit.tile, static_cast<Direction>(code));
            if (m_occupancy.contains(target) && m_occupancy.isFree(target) &&
                m_passability.passable(target.x, target.y, passability) &&
                m_passability.canStepBetween(unit.tile, target)) {
                return false;
            }
        }
        return true;
    }

    // ChooseNextStep of KaM Remake with our step: the turn draw always comes first, so an animal takes the
    // same number of draws whether or not the tile ahead is free.
    bool World::updateSteer(EntityId<Unit> id, Unit& unit, SteerAction& steer) {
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
        startStep(id, unit, direction, isDiagonal(direction) ? ticks.diagonal : ticks.straight);
        // Turning onto a diagonal takes the tick on its own (animal-movement.md §Q2), so a diagonal step of
        // an animal costs one tick more than a walker's.
        return !isDiagonal(direction);
    }

    void World::updateVanish(EntityId<Unit> id, VanishTask& vanish) noexcept {
        if (vanish.phase < VanishTask::kLastPhase) {
            ++vanish.phase;
            return;
        }
        m_units.kill(id);
    }

    void World::sweepUnits() {
        m_units.forEach([this](EntityId<Unit> id, const Unit& unit) {
            if (m_units.isAlive(id)) {
                return;
            }
            // Only animals die so far, and they belong to no group.
            assert(unit.group.empty() && "World: a dying unit still listed by its group");
            if (unit.tile.x != unit.next.x && unit.tile.y != unit.next.y) {
                m_vertexOccupancy.leave(unit.tile, unit.next);
            }
            m_occupancy.clear(unit.next);
        });
        m_units.sweep();
    }

}
