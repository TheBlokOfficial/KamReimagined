#include "footprint_pos.hpp"

#include <kr/core/fixed.hpp>
#include <kr/core/random.hpp>
#include <kr/sim/rng_domain.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <numeric>

// The school (economy-g4-people.md S1-S10, ADR-0020 points 4, 5): the trainee is a queue entry, not a unit,
// until it graduates; its gold stays in input slot 0 while it trains.

namespace kr::sim {

    namespace {

        [[nodiscard]] bool trains(const data::HouseTypeDefinition& type, std::uint8_t unitType,
                                  const data::UnitTypeTable& units) {
            return unitType < units.types.size() &&
                   std::ranges::find(type.trains, units.types[unitType].key) != type.trains.end();
        }

    }

    House* World::schoolOf(std::uint8_t hand, EntityId<House> id) {
        House* house = m_houses.isAlive(id) ? m_houses.get(id) : nullptr;
        const bool school = house != nullptr && house->owner == hand &&
                            house->buildState == BuildState::Done &&
                            !m_houseTypes.types[house->type].trains.empty();
        return school ? house : nullptr;
    }

    bool World::schoolEnqueue(std::uint8_t hand, const SchoolEnqueue& command) {
        House* house = schoolOf(hand, command.house);
        if (house == nullptr || command.count == 0 || unitLocked(hand, command.unitType) ||
            !trains(m_houseTypes.types[house->type], command.unitType, m_unitDefinitions.types)) {
            return false;
        }
        // S2: the first free waiting slots; a full queue ignores the rest.
        const bool idle = house->schoolQueue[0] == kNoTrainee;
        std::uint8_t left = command.count;
        std::size_t added = 0;
        for (std::size_t slot = 1; slot < kSchoolQueueSlots && left > 0; ++slot) {
            if (house->schoolQueue[slot] == kNoTrainee) {
                house->schoolQueue[slot] = command.unitType;
                added = slot;
                --left;
                // As in Remake, a unit put in slot 1 starts at once when the school has gold, so the same
                // order goes on to fill the slot it freed: a fill holds six units with gold and five without.
                if (slot == 1) {
                    startTraining(*house);
                    if (house->schoolQueue[1] == kNoTrainee) {
                        slot = 0;
                    }
                }
            }
        }
        std::uint16_t& training = m_handStats[house->owner].units[command.unitType].training;
        training = static_cast<std::uint16_t>(training + command.count - left);
        startTraining(*house);
        // Remake's add-then-move: the added unit moves from where the start check left it. One that is
        // already training (old position 0) stays, as SchoolMove ignores slot 0.
        if (command.count == 1 && command.moveTo != 0 && added != 0) {
            if (idle && house->schoolQueue[0] != kNoTrainee) {
                --added;
            }
            if (added != 0) {
                moveTrainee(*house, added, command.moveTo == 1 ? 0 : 1);
            }
        }
        return true;
    }

    void World::apply(std::uint8_t hand, const SchoolEnqueue& command) {
        static_cast<void>(schoolEnqueue(hand, command));
    }

    void World::apply(std::uint8_t hand, const SchoolRemove& command) {
        House* house = schoolOf(hand, command.house);
        if (house == nullptr || command.slot >= kSchoolQueueSlots ||
            house->schoolQueue[command.slot] == kNoTrainee) {
            return;
        }
        // S3: the waiting slots above the removed ones shift down. Slot 0 cancels the training at any time;
        // the gold it held stays in input slot 0 for the next start.
        auto& queue = house->schoolQueue;
        // The removed slots may hold different types, so the whole queue is counted out and back in.
        countTraining(*house, -1);
        std::size_t first = command.slot;
        std::size_t removed = 1;
        if (first == 0) {
            queue[0] = kNoTrainee;
            house->trainingStart = 0;
            first = 1;
            removed = 0;
        }
        if (command.andFollowing) {
            removed = kSchoolQueueSlots - first;
        }
        std::shift_left(queue.begin() + first, queue.end(), static_cast<std::ptrdiff_t>(removed));
        std::fill(queue.end() - removed, queue.end(), kNoTrainee);
        countTraining(*house, 1);
        startTraining(*house);
        markLogisticsDirty(); // D5: a cancel in TakeOut offers the gold it unlocked
    }

    void World::apply(std::uint8_t hand, const SchoolMove& command) {
        House* house = schoolOf(hand, command.house);
        if (house != nullptr) {
            moveTrainee(*house, command.from, command.to);
        }
    }

    void World::moveTrainee(House& house, std::size_t from, std::size_t to) {
        auto& queue = house.schoolQueue;
        if (from == 0 || from >= kSchoolQueueSlots || to >= from || queue[from] == kNoTrainee) {
            return;
        }
        // S5: slot 0 takes only a unit that replaces a different trainee; otherwise it goes to slot 1.
        if (to == 0 && (queue[0] == kNoTrainee || queue[0] == queue[from])) {
            to = 1;
        }
        // The entries from `to` up to `from` shift up one; with `to` 0 that puts the displaced trainee in
        // slot 1, to restart from zero later, and the moved unit starts at once on the gold it held.
        std::rotate(queue.begin() + to, queue.begin() + from, queue.begin() + from + 1);
        if (to == 0) {
            house.trainingStart = m_tick;
        }
        startTraining(house);
    }

    void World::startTraining(House& house) {
        if (house.buildState != BuildState::Done || m_houseTypes.types[house.type].trains.empty() ||
            house.schoolQueue[0] != kNoTrainee || house.schoolQueue[1] == kNoTrainee ||
            house.wareIn[0] == 0) {
            return;
        }
        std::shift_left(house.schoolQueue.begin(), house.schoolQueue.end(), 1);
        house.schoolQueue.back() = kNoTrainee;
        house.trainingStart = m_tick;
    }

    void World::countTraining(const House& house, std::int32_t sign) {
        if (house.owner >= kMaxPlayers) {
            return;
        }
        std::vector<UnitStats>& units = m_handStats[house.owner].units;
        for (const std::uint8_t trainee : house.schoolQueue) {
            if (trainee != kNoTrainee && trainee < units.size()) {
                units[trainee].training = static_cast<std::uint16_t>(units[trainee].training + sign);
            }
        }
    }

    void World::updateSchools() {
        m_houses.forEachAlive([this](EntityId<House> id, House& house) {
            const data::HouseTypeDefinition& type = m_houseTypes.types[house.type];
            if (house.schoolQueue[0] == kNoTrainee || type.trains.empty()) {
                return;
            }
            const std::uint32_t duration =
                std::accumulate(type.trainPhases.begin(), type.trainPhases.end(), std::uint32_t{0});
            // S6, tick E. A full unit pool keeps the trainee and its gold until there is room.
            if (m_tick - house.trainingStart < duration) {
                return;
            }
            const EntityId<Unit> unit =
                spawnInHouse(static_cast<UnitType>(house.schoolQueue[0]), house.owner, id, 0);
            if (unit.empty()) {
                return;
            }
            // S8: the start condition less the decay of a unit created at the start, and its phase.
            const data::UnitRules& rules = m_unitDefinitions.types.rules;
            const std::uint32_t period = std::max<std::uint32_t>(rules.decayPeriod, 1);
            Unit& graduate = *m_units.get(unit);
            graduate.condition =
                std::max(startCondition(unit) - static_cast<std::int32_t>(duration / period), 0);
            graduate.conditionPhase = static_cast<std::uint8_t>(house.trainingStart % period);
            // createUnit counted the graduate's quantity.
            --m_handStats[house.owner].units[house.schoolQueue[0]].training;
            ++m_handStats[house.owner].citizensTrained;
            house.schoolQueue[0] = kNoTrainee;
            house.trainingStart = 0;
            --house.wareIn[0];
            updateInputDemand(house);
            m_events.emplace_back(UnitTrained{.unit = unit, .house = id});
            startTraining(house);
        });
    }

    bool World::schoolMatchesType(const House& house) const {
        const data::HouseTypeDefinition& type = m_houseTypes.types[house.type];
        bool valid = true;
        for (std::size_t slot = 0; slot < kSchoolQueueSlots; ++slot) {
            const std::uint8_t trainee = house.schoolQueue[slot];
            valid = valid && (trainee == kNoTrainee || trains(type, trainee, m_unitDefinitions.types));
            // Waiting slots fill from slot 1 up (S2, S3).
            valid = valid && (slot < 2 || trainee == kNoTrainee || house.schoolQueue[slot - 1] != kNoTrainee);
        }
        // A trainee in slot 0 holds its gold; an empty slot 0 has no start (S4).
        return valid && (house.schoolQueue[0] == kNoTrainee
                             ? house.trainingStart == 0
                             : house.buildState == BuildState::Done && house.wareIn[0] >= 1);
    }

    std::int32_t startCondition(std::uint64_t seed, std::uint32_t subject, std::uint32_t nonce,
                                const data::UnitRules& rules) noexcept {
        core::RandomStream random(
            core::RngKey{.seed = seed,
                         .domain = static_cast<std::uint16_t>(RngDomain::StartCondition),
                         .salt = 0,
                         .subject = subject,
                         .nonce = nonce});
        const core::Fixed fraction =
            core::Fixed::fromRatio(rules.startPermille, 1000) +
            random.signedFixed(core::Fixed::fromRatio(rules.startSpreadPermille, 1000));
        return (rules.maxCondition * fraction).roundToInt();
    }

    std::int32_t World::startCondition(EntityId<Unit> unit) const noexcept {
        return sim::startCondition(m_seed, unit.slot, m_tick, m_unitDefinitions.types.rules);
    }

    EntityId<Unit> World::spawnInHouse(UnitType type, std::uint8_t owner, EntityId<House> house,
                                       std::int32_t condition) {
        const House* home = m_houses.isAlive(house) ? m_houses.get(house) : nullptr;
        if (home == nullptr || !m_unitDefinitions.knows(type) || owner >= kMaxPlayers ||
            m_units.capacityLeft() == 0) {
            return {};
        }
        const TilePos entrance =
            toTilePos(data::entranceTile(m_houseTypes.types[home->type], home->x, home->y));
        return createUnit(type, owner, entrance, Direction::S, condition, 0, {}, house);
    }

}
