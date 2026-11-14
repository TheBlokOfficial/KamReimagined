#include <kr/sim/world.hpp>

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

// The barracks equips its recruits as warriors (economy-g4-people.md B4-B6): the recruit goes without a
// trace and the warrior appears inside, to step out and become a group on the street.

namespace kr::sim {

    namespace {

        // B5: the most warriors one command equips.
        constexpr std::uint8_t kMaxEquipCount = 100;

    }

    bool World::canEquip(const House& house, std::uint8_t unitType) const noexcept {
        if (house.recruits.empty() || unitType >= m_equipCosts.size()) {
            return false;
        }
        return std::ranges::all_of(m_equipCosts[unitType], [&](std::uint8_t ware) {
            return ware < kWareCount && house.stock[ware] >= 1;
        });
    }

    void World::apply(std::uint8_t hand, const EquipWarriors& command) {
        House* house = m_houses.isAlive(command.house) ? m_houses.get(command.house) : nullptr;
        if (house == nullptr || house->owner != hand || house->buildState != BuildState::Done ||
            !isBarracks(*house) || command.unitType >= m_unitDefinitions.types.types.size()) {
            return;
        }
        const std::vector<std::string>& equips = m_houseTypes.types[house->type].equips;
        if (std::ranges::find(equips, m_unitDefinitions.types.types[command.unitType].key) == equips.end()) {
            return;
        }
        const std::uint8_t count = std::min(command.count, kMaxEquipCount);
        for (std::uint8_t i = 0; i < count && canEquip(*house, command.unitType); ++i) {
            // The warrior first: a full unit pool stops here, before the recruit and the wares are spent.
            const EntityId<Unit> warrior =
                spawnInHouse(static_cast<UnitType>(command.unitType), house->owner, command.house,
                             m_unitDefinitions.types.rules.trainedCondition);
            if (warrior.empty()) {
                return;
            }
            m_units.get(warrior)->joinsGroupOnExit = true;
            for (const std::uint8_t ware : m_equipCosts[command.unitType]) {
                --house->stock[ware];
            }
            // The recruit leaves with no death and no event: its link and list entry go, then its slot.
            const EntityId<Unit> recruit = house->recruits.front();
            const Unit& removed = *m_units.get(recruit);
            releaseWorker(recruit);
            dropDelivery(removed);
            dropBuild(recruit);
            vanish(recruit, removed);
            m_events.emplace_back(UnitTrained{.unit = warrior, .house = command.house});
        }
    }

    bool World::placeRecruit(EntityId<House> id) {
        House* house = m_houses.isAlive(id) ? m_houses.get(id) : nullptr;
        if (house == nullptr || house->buildState != BuildState::Done || !isBarracks(*house) ||
            house->type >= m_houseEconomy.size() || !m_houseEconomy[house->type].resident) {
            return false;
        }
        const EntityId<Unit> recruit =
            spawnInHouse(static_cast<UnitType>(*m_houseEconomy[house->type].resident), house->owner, id, 0);
        if (recruit.empty()) {
            return false;
        }
        Unit& placed = *m_units.get(recruit);
        placed.condition = startCondition(recruit);
        placed.home = id;
        house->recruits.push_back(recruit);
        return true;
    }

    void World::joinGroupOnExit(EntityId<Unit> id, Unit& unit) {
        if (!unit.joinsGroupOnExit) {
            return;
        }
        unit.joinsGroupOnExit = false;
        if (!unit.group.empty() || isDeadOrDying(unit) || m_groups.capacityLeft() == 0) {
            return;
        }
        unit.group = m_groups.create(Group{.owner = unit.owner,
                                           .direction = Direction::S,
                                           .unitsPerRow = 1,
                                           .bornTick = m_tick,
                                           .members = {id},
                                           .order = GroupOrder::None,
                                           .orderTile = unit.tile,
                                           .orderKind = GroupOrderKind::None,
                                           .pushbackCount = 0,
                                           .manualFormation = false,
                                           .laneStart = {},
                                           .laneRoute = {},
                                           .laneOffsets = {},
                                           .offenders = {},
                                           .pruneGrace = false,
                                           .targetUnit = {},
                                           .targetGroup = {},
                                           .followTicker = 0,
                                           .orderFacing = true,
                                           .orderTileSet = true,
                                           .targetHouse = {}});
    }

}
