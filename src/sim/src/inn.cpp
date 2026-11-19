#include "ware_slot.hpp"

#include <kr/core/random.hpp>
#include <kr/sim/rng_domain.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <optional>
#include <variant>

// The inn (economy-g4-people.md I1-I9, ADR-0020 §9): a hungry citizen, recruit, serf or builder between tasks
// walks to the nearest own inn with food and a free slot, eats in the inputs' order and leaves.

namespace kr::sim {

    namespace {

        // economy-g4-people.md I8: the walk-out's stays inside, the extra ticks of the last one, its stand
        // outside.
        constexpr std::uint16_t kHungryStayTicks = 20;
        constexpr std::int32_t kHungryStayExtraTicks = 10;
        constexpr std::uint16_t kHungryStandTicks = 4;

        [[nodiscard]] bool isIdle(const Unit& unit) noexcept {
            const auto* stay = std::get_if<StayAction>(&unit.action);
            return stay != nullptr && stay->ticksLeft == 0 && !unit.isStepping();
        }

        // I1: a house type's worker, a barracks' resident, a serf or a builder; never a warrior.
        [[nodiscard]] bool eatsAtInn(std::span<const data::HouseEconomy> economy,
                                     std::optional<UnitType> serf, std::optional<UnitType> builder,
                                     const Unit& unit) {
            return unit.owner != kNatureOwner && unit.group.empty() && !isDeadOrDying(unit) &&
                   (unit.type == serf || unit.type == builder ||
                    std::ranges::any_of(economy, [&unit](const data::HouseEconomy& entry) {
                        return entry.worker == static_cast<std::uint8_t>(unit.type) ||
                               entry.resident == static_cast<std::uint8_t>(unit.type);
                    }));
        }

    }

    // After the action and the free unit's exit, before updateGoHome (I2: a running task is never cut).
    void World::updateEat(EntityId<Unit> id, Unit& unit) {
        auto* task = std::get_if<EatTask>(&unit.task);
        if (task == nullptr) {
            // Idle outside, or resting in its home with no task (a recruit in its barracks); a worker resting
            // in its WorkTask asks in updateWork.
            if (std::holds_alternative<NoTask>(unit.task) && isIdle(unit) &&
                (!unit.insideHouse || unit.insideOf == unit.home) && !startEat(id, unit)) {
                static_cast<void>(startHungryWalk(unit));
            }
            return;
        }
        // destroyHouse ends the visits to the inn it destroys.
        House& inn = *m_houses.get(task->inn);
        const data::HouseTypeDefinition& type = m_houseTypes.types[inn.type];
        switch (task->phase) {
        case EatPhase::Walk: {
            // A citizen setting out from its home steps out first, again while its door is blocked.
            if (unit.insideHouse) {
                static_cast<void>(leaveHouse(id));
                return;
            }
            if (!isIdle(unit)) {
                return;
            }
            const TilePos door{.x = inn.x + type.entranceOffsetX(), .y = inn.y + 1};
            if (unit.tile == door) {
                if (enterHouse(id, task->inn)) {
                    task->phase = EatPhase::Enter;
                }
                return;
            }
            // Logistics R1, R3, R4, as the walk home. The route was there at the decision (I4).
            if (!walkUnitTo(id, RouteGoal{.target = door}, RouteMode::RoadLeadIn)) {
                unit.task = NoTask{};
            }
            return;
        }
        case EatPhase::Enter: {
            if (!unit.insideHouse) {
                // An entry step that ended outside drops insideOf (finishEntry).
                if (unit.insideOf.empty() && !unit.isStepping()) {
                    unit.task = NoTask{};
                }
                return;
            }
            // I5: the slots are scanned cyclically from a random one; I7: a full inn is left at once.
            const std::uint32_t count = type.inn->eaterSlots;
            core::RandomStream random(core::RngKey{.seed = m_seed,
                                                   .domain = static_cast<std::uint16_t>(RngDomain::InnSlot),
                                                   .salt = 0,
                                                   .subject = id.slot,
                                                   .nonce = m_tick});
            const auto first = static_cast<std::uint32_t>(random.below(static_cast<std::int32_t>(count)));
            for (std::uint32_t i = 0; i < count; ++i) {
                const std::uint32_t slot = (first + i) % count;
                if (inn.eaters[slot].unit.empty()) {
                    inn.eaters[slot].unit = id;
                    *task = EatTask{
                        .inn = task->inn, .phase = EatPhase::Eat, .slot = static_cast<std::uint8_t>(slot)};
                    serveEater(id, unit, *task, inn);
                    return;
                }
            }
            *task = EatTask{.inn = task->inn, .phase = EatPhase::Leave};
            return;
        }
        case EatPhase::Eat:
            if (m_tick - inn.eaters[task->slot].mealStart >= type.inn->mealTicks) {
                serveEater(id, unit, *task, inn);
            }
            return;
        case EatPhase::Leave:
            // I5: the tick after the slot was freed, as a graduate steps out at E+1; blocked, it waits
            // inside.
            if (leaveHouse(id)) {
                unit.task = NoTask{};
            }
            return;
        }
    }

    void World::serveEater(EntityId<Unit> id, Unit& unit, EatTask& task, House& inn) {
        const data::UnitRules& rules = m_unitDefinitions.types.rules;
        const std::vector<std::uint8_t>& foods = m_houseEconomy[inn.type].inputs;
        const std::uint8_t mealsPerVisit = m_houseTypes.types[inn.type].inn->mealsPerVisit;
        InnEater& eater = inn.eaters[task.slot];
        // Each food is checked once, in the inputs' order; one skipped costs no tick (deviation #38).
        std::size_t food = task.mealsEaten == 0 ? 0 : slotOf(foods, eater.ware) + 1;
        for (; food < foods.size() && food < data::kHouseWareSlots && task.mealsEaten < mealsPerVisit;
             ++food) {
            if (unit.condition >= rules.innServesBelow || inn.wareIn[food] == 0) {
                continue;
            }
            // §3: the ware leaves the inn and the condition rises in the meal's first tick.
            const std::uint8_t ware = foods[food];
            --inn.wareIn[food];
            updateInputDemand(inn);
            unit.condition =
                std::min(unit.condition + static_cast<std::int32_t>(m_wares.types[ware].foodRestore),
                         rules.maxCondition);
            eater = InnEater{.unit = id, .mealStart = m_tick, .ware = ware};
            ++task.mealsEaten;
            return;
        }
        eater = InnEater{};
        // L14: a free seat may let the pass send a hungry free serf this tick, as a pass run every tick
        // would.
        m_logisticsDirty = true;
        task.slot = 0;
        task.phase = EatPhase::Leave;
    }

    bool World::startEat(EntityId<Unit> id, Unit& unit) {
        if (unit.condition >= m_unitDefinitions.types.rules.hungryBelow ||
            !eatsAtInn(m_houseEconomy, m_serfType, m_builderType, unit)) {
            return false;
        }
        // I2: from its home, the search starts on the tile below the door.
        TilePos from = unit.tile;
        if (unit.insideHouse) {
            const House& home = *m_houses.get(unit.insideOf);
            from = TilePos{.x = home.x + m_houseTypes.types[home.type].entranceOffsetX(), .y = home.y + 1};
        }
        const Passability passability = passabilityOf(unit.type);
        const AreaId area = m_terrain.containsTile(from.x, from.y)
                                ? m_passability.walkConnectAt(from.x, from.y, passability)
                                : kNoArea;
        // I4: by slot, so a tie goes to the lower id; food and a free slot only at this decision.
        EntityId<House> best;
        std::int64_t bestDistance = std::numeric_limits<std::int64_t>::max();
        m_houses.forEachAlive([&](EntityId<House> innId, const House& house) {
            if (house.owner != unit.owner || !innSeats(house)) {
                return;
            }
            const data::HouseTypeDefinition& type = m_houseTypes.types[house.type];
            const std::int64_t dx = house.x - from.x;
            const std::int64_t dy = house.y - from.y;
            const std::int64_t distance = dx * dx + dy * dy;
            const TilePos door{.x = house.x + type.entranceOffsetX(), .y = house.y + 1};
            const bool reachable =
                door == from || (area != kNoArea && m_terrain.containsTile(door.x, door.y) &&
                                 m_passability.walkConnectAt(door.x, door.y, passability) == area);
            if (distance < bestDistance && reachable) {
                best = innId;
                bestDistance = distance;
            }
        });
        if (best.empty()) {
            return false;
        }
        unit.task = EatTask{.inn = best};
        unit.thought = UnitThought::None;
        if (unit.insideHouse) {
            static_cast<void>(leaveHouse(id));
        }
        return true;
    }

    bool World::sendToEat(EntityId<Unit> id, Unit& unit) {
        if (!startEat(id, unit)) {
            return false;
        }
        // As an order does (assignCarrier), the decision ends the idle stay.
        if (auto* stay = std::get_if<StayAction>(&unit.action)) {
            stay->ticksLeft = 0;
        }
        return true;
    }

    bool World::startHungryWalk(Unit& unit) {
        if (!unit.insideHouse || unit.home.empty() || unit.insideOf != unit.home ||
            unit.condition >= m_unitDefinitions.types.rules.hungryBelow ||
            !eatsAtInn(m_houseEconomy, m_serfType, m_builderType, unit)) {
            return false;
        }
        unit.task = HungryWalkTask{.phase = HungryPhase::Stay1, .ticksLeft = kHungryStayTicks};
        return true;
    }

    void World::updateHungryWalk(EntityId<Unit> id, Unit& unit) {
        auto* task = std::get_if<HungryWalkTask>(&unit.task);
        if (task == nullptr) {
            return;
        }
        // The home destroyed: destroyHouse put a unit inside out with no task; outside, the loop ends where
        // the unit stands, at its step.
        if (unit.home.empty()) {
            if (!std::holds_alternative<WalkAction>(unit.action) || abandonWalk(id)) {
                unit.task = NoTask{};
            }
            return;
        }
        if (task->ticksLeft > 0 && --task->ticksLeft > 0) {
            return;
        }
        const House& home = *m_houses.get(unit.home);
        switch (task->phase) {
        case HungryPhase::Stay1:
            if (leaveHouse(id)) {
                *task = HungryWalkTask{.phase = HungryPhase::Out};
            }
            return;
        case HungryPhase::Out:
            // The step out ended in this tick's action, so the stand starts on arrival.
            if (isIdle(unit)) {
                *task = HungryWalkTask{.phase = HungryPhase::Stand, .ticksLeft = kHungryStandTicks};
            }
            return;
        case HungryPhase::Stand:
            task->phase = HungryPhase::In;
            [[fallthrough]];
        case HungryPhase::In: {
            if (unit.insideHouse) {
                // Drawn when the stay starts, in the tick the unit hides (finishEntry).
                core::RandomStream random(
                    core::RngKey{.seed = m_seed,
                                 .domain = static_cast<std::uint16_t>(RngDomain::HungryWalk),
                                 .salt = 0,
                                 .subject = id.slot,
                                 .nonce = m_tick});
                *task = HungryWalkTask{
                    .phase = HungryPhase::Stay2,
                    .ticksLeft = static_cast<std::uint16_t>(
                        kHungryStayTicks + static_cast<std::uint32_t>(random.below(kHungryStayExtraTicks)))};
                return;
            }
            if (!isIdle(unit)) {
                return;
            }
            // A side step out (Q1 row 8) leaves the unit beside the door, so it walks back below it.
            const TilePos door{.x = home.x + m_houseTypes.types[home.type].entranceOffsetX(),
                               .y = home.y + 1};
            if (unit.tile == door) {
                static_cast<void>(enterHouse(id, unit.home));
            } else if (!walkUnitTo(id, RouteGoal{.target = door}, RouteMode::RoadLeadIn)) {
                unit.task = NoTask{}; // updateGoHome takes over
            }
            return;
        }
        case HungryPhase::Stay2:
            // The loop restarts in the tick the stay ends (deviation #38); an inn found now comes first.
            if (!startEat(id, unit) && !startHungryWalk(unit)) {
                unit.task = NoTask{};
            }
            return;
        }
    }

    bool World::innSeats(const House& house) const {
        const data::HouseTypeDefinition& type = m_houseTypes.types[house.type];
        if (house.buildState != BuildState::Done || !type.inn || house.type >= m_houseEconomy.size()) {
            return false;
        }
        const std::size_t foods = std::min(m_houseEconomy[house.type].inputs.size(), data::kHouseWareSlots);
        return std::any_of(house.wareIn.begin(), house.wareIn.begin() + static_cast<std::ptrdiff_t>(foods),
                           [](std::uint16_t count) { return count > 0; }) &&
               std::any_of(house.eaters.begin(), house.eaters.begin() + type.inn->eaterSlots,
                           [](const InnEater& eater) { return eater.unit.empty(); });
    }

    void World::releaseInnSlot(EntityId<Unit> id, const Unit& unit) {
        const auto* task = std::get_if<EatTask>(&unit.task);
        if (task == nullptr || task->phase != EatPhase::Eat || !m_houses.isAlive(task->inn)) {
            return;
        }
        if (InnEater& eater = m_houses.get(task->inn)->eaters[task->slot]; eater.unit == id) {
            eater = InnEater{};
            m_logisticsDirty = true; // L14, as serveEater frees a seat
        }
    }

    bool World::eatTaskHolds(EntityId<Unit> id, const Unit& unit) const {
        const auto* task = std::get_if<EatTask>(&unit.task);
        if (task == nullptr) {
            return true;
        }
        const House* inn = m_houses.get(task->inn);
        if (inn == nullptr || inn->type >= m_houseTypes.types.size() || inn->type >= m_houseEconomy.size() ||
            !m_houseTypes.types[inn->type].inn) {
            return false;
        }
        const bool inside = unit.insideHouse && unit.insideOf == task->inn;
        switch (task->phase) {
        case EatPhase::Walk:
            // From its home, or a free serf from the house of its last hand-over, while its door is held.
            return !unit.insideHouse || !unit.insideOf.empty();
        case EatPhase::Enter:
            // Stepping in, or the step just ended outside (the next update ends the task).
            return !unit.insideHouse &&
                   (unit.insideOf == task->inn ? unit.isStepping()
                                               : unit.insideOf.empty() && !unit.isStepping());
        case EatPhase::Eat: {
            if (!inside || task->slot >= m_houseTypes.types[inn->type].inn->eaterSlots ||
                task->mealsEaten > m_houseTypes.types[inn->type].inn->mealsPerVisit) {
                return false;
            }
            const InnEater& eater = inn->eaters[task->slot];
            return eater.unit == id && eater.mealStart <= m_tick &&
                   slotOf(m_houseEconomy[inn->type].inputs, eater.ware) <
                       m_houseEconomy[inn->type].inputs.size();
        }
        case EatPhase::Leave:
            return inside;
        }
        return false;
    }

    bool World::innSlotsHold(EntityId<House> id, const House& house) const {
        const auto& type = m_houseTypes.types[house.type];
        for (std::size_t slot = 0; slot < house.eaters.size(); ++slot) {
            const EntityId<Unit> eater = house.eaters[slot].unit;
            if (eater.empty()) {
                continue;
            }
            const Unit* unit = m_units.get(eater);
            const auto* task =
                unit != nullptr && m_units.isAlive(eater) ? std::get_if<EatTask>(&unit->task) : nullptr;
            if (!type.inn || slot >= type.inn->eaterSlots || task == nullptr || task->inn != id ||
                task->phase != EatPhase::Eat || task->slot != slot) {
                return false;
            }
        }
        return true;
    }

}
