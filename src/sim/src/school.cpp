#include <kr/core/fixed.hpp>
#include <kr/core/random.hpp>
#include <kr/sim/rng_domain.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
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

    bool World::schoolEnqueue(std::uint8_t hand, const SchoolEnqueue& command) {
        House* house = m_houses.isAlive(command.house) ? m_houses.get(command.house) : nullptr;
        if (house == nullptr || house->owner != hand || house->buildState != BuildState::Done ||
            command.count == 0) {
            return false;
        }
        const data::HouseTypeDefinition& type = m_houseTypes.types[house->type];
        if (type.trains.empty() || !trains(type, command.unitType, m_unitDefinitions.types)) {
            return false;
        }
        // S2: the first free waiting slots; a full queue ignores the rest. moveTo waits for S5.
        std::uint8_t left = command.count;
        for (std::size_t slot = 1; slot < kSchoolQueueSlots && left > 0; ++slot) {
            if (house->schoolQueue[slot] == kNoTrainee) {
                house->schoolQueue[slot] = command.unitType;
                --left;
            }
        }
        startTraining(*house);
        return true;
    }

    void World::apply(std::uint8_t hand, const SchoolEnqueue& command) {
        static_cast<void>(schoolEnqueue(hand, command));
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

    std::int32_t World::startCondition(EntityId<Unit> unit) const noexcept {
        const data::UnitRules& rules = m_unitDefinitions.types.rules;
        core::RandomStream random(
            core::RngKey{.seed = m_seed,
                         .domain = static_cast<std::uint16_t>(RngDomain::StartCondition),
                         .salt = 0,
                         .subject = unit.slot,
                         .nonce = m_tick});
        const core::Fixed fraction =
            core::Fixed::fromRatio(rules.startPermille, 1000) +
            random.signedFixed(core::Fixed::fromRatio(rules.startSpreadPermille, 1000));
        return (rules.maxCondition * fraction).roundToInt();
    }

    EntityId<Unit> World::spawnInHouse(UnitType type, std::uint8_t owner, EntityId<House> house,
                                       std::int32_t condition) {
        const House* home = m_houses.isAlive(house) ? m_houses.get(house) : nullptr;
        if (home == nullptr || !m_unitDefinitions.knows(type) || owner >= kMaxPlayers ||
            m_units.capacityLeft() == 0) {
            return {};
        }
        const TilePos entrance{.x = home->x + m_houseTypes.types[home->type].entranceOffsetX(), .y = home->y};
        return createUnit(type, owner, entrance, Direction::S, condition, 0, {}, house);
    }

}
