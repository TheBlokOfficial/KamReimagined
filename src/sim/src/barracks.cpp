#include "door_walk.hpp"
#include "footprint_pos.hpp"

#include <kr/sim/placement.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <variant>
#include <vector>

// The barracks equips its recruits as warriors (economy-g4-people.md B4-B6): the recruit goes without a
// trace and the warrior appears inside, to step out and become a group on the street.

namespace kr::sim {

    namespace {

        // B5: the most warriors one command equips.
        constexpr std::uint8_t kMaxEquipCount = 100;
        // B6: how far, in tiles, a warrior on the street looks for a group of his kind to join.
        constexpr std::int32_t kJoinRadius = 5;

    }

    bool World::canEquip(const House& house, std::uint8_t unitType) const noexcept {
        if (house.recruits.empty() || unitType >= m_equipCosts.size() || unitLocked(house.owner, unitType)) {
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
            Unit& equipped = *m_units.get(warrior);
            equipped.joinsGroupOnExit = true;
            equipped.equippedIn = command.house;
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
            ++m_handStats[house->owner].warriorsEquipped;
            m_events.emplace_back(UnitTrained{.unit = warrior, .house = command.house});
        }
    }

    bool World::canSetRallyPoint(EntityId<House> id, TilePos tile) const noexcept {
        const House* house = m_houses.isAlive(id) ? m_houses.get(id) : nullptr;
        return house != nullptr && canSetRallyPoint(*house, tile);
    }

    bool World::canSetRallyPoint(const House& house, TilePos tile) const noexcept {
        if (house.buildState != BuildState::Done || !isBarracks(house) ||
            !terrain().containsTile(tile.x, tile.y)) {
            return false;
        }
        // Refused on ground the owner has never explored, whatever lies there, so the answer tells nothing
        // of what it has not seen.
        if (!m_fog.isExplored(house.owner, tile)) {
            return false;
        }
        // On a grey tile only what the owner remembers: the live route may differ unseen.
        if (!m_fog.isVisible(house.owner, tile)) {
            return believesPassable(house.owner, tile, Passability::Walk);
        }
        if (!m_terrainState.passability().passable(tile.x, tile.y, Passability::Walk)) {
            return false;
        }
        const TilePos door = doorOf(*this, house);
        const AreaId area = m_terrainState.passability().walkConnectAt(tile.x, tile.y, Passability::Walk);
        // X2: the walk may start below the door or beside that tile, in this order.
        return std::ranges::any_of(
            std::array{door, TilePos{.x = door.x - 1, .y = door.y}, TilePos{.x = door.x + 1, .y = door.y}},
            [&](TilePos start) {
                return terrain().containsTile(start.x, start.y) &&
                       m_terrainState.passability().passable(start.x, start.y, Passability::Walk) &&
                       m_terrainState.passability().walkConnectAt(start.x, start.y, Passability::Walk) ==
                           area;
            });
    }

    bool World::changeHouse(std::uint8_t hand, House& house, const SetRallyPoint& command) const noexcept {
        if (house.owner != hand || !canSetRallyPoint(house, command.tile)) {
            return false;
        }
        const TilePos door = doorOf(*this, house);
        // Remake keeps an unset point as the door tile, so setting it there unsets it.
        house.rallyPoint = command.tile == door ? std::nullopt : std::optional{command.tile};
        return true;
    }

    void World::apply(std::uint8_t hand, const SetRallyPoint& command) {
        static_cast<void>(applyHouseCommand(hand, command));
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
        const EntityId<House> barracksId = unit.equippedIn;
        unit.equippedIn = {};
        if (!unit.group.empty() || isDeadOrDying(unit)) {
            return;
        }
        if (const EntityId<Group> nearest = nearestJoinableGroup(id, unit); !nearest.empty()) {
            addGroupMember(nearest, id, unit);
            return;
        }
        if (m_groups.capacityLeft() == 0) {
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
                                           .offenders = {},
                                           .targetUnit = {},
                                           .targetGroup = {},
                                           .followTicker = 0,
                                           .orderFacing = true,
                                           .orderTileSet = true,
                                           .targetHouse = {},
                                           .hungerTimer = 0});
        // B7: in the tick the group forms, with no stand first; a joiner follows his group instead.
        const House* barracks = m_houses.isAlive(barracksId) ? m_houses.get(barracksId) : nullptr;
        if (barracks != nullptr && isBarracks(*barracks) && barracks->rallyPoint &&
            canGroupWalkTo(unit.group, *barracks->rallyPoint)) {
            static_cast<void>(orderGroupWalk(unit.group, *barracks->rallyPoint, std::nullopt,
                                             orderSourceOf(m_handControllers[unit.owner])));
        }
    }

    EntityId<Group> World::nearestJoinableGroup(EntityId<Unit> id, const Unit& unit) const {
        const auto& types = m_unitDefinitions.types.types;
        const std::optional<data::UnitGroupType> groupType =
            types[static_cast<std::size_t>(unit.type)].groupType;
        if (!groupType) {
            return {};
        }
        const TilePos from = unit.tile;
        const std::int32_t x0 = std::max(from.x - kJoinRadius, 0);
        const std::int32_t x1 = std::min(from.x + kJoinRadius, m_terrainState.passability().width() - 1);
        const std::int32_t y0 = std::max(from.y - kJoinRadius, 0);
        const std::int32_t y1 = std::min(from.y + kJoinRadius, m_terrainState.passability().height() - 1);
        EntityId<Group> best;
        std::int32_t bestDistance = kJoinRadius * kJoinRadius + 1;
        // A unit stepping between two tiles is seen on each; the strict (distance, slot, generation) order
        // keeps the pick independent of the scan order.
        for (std::int32_t y = y0; y <= y1; ++y) {
            for (std::int32_t x = x0; x <= x1; ++x) {
                const EntityId<Unit> otherId = unitAt({x, y});
                const Unit* other = otherId.empty() || otherId == id ? nullptr : m_units.get(otherId);
                if (other == nullptr || other->owner != unit.owner || other->group.empty() ||
                    other->insideHouse || isDeadOrDying(*other) ||
                    types[static_cast<std::size_t>(other->type)].groupType != groupType) {
                    continue;
                }
                const Group* group = m_groups.isAlive(other->group) ? m_groups.get(other->group) : nullptr;
                if (group == nullptr || group->members.size() >= Group::kMaxMembers) {
                    continue;
                }
                const std::int32_t dx = x - from.x;
                const std::int32_t dy = y - from.y;
                const std::int32_t distance = dx * dx + dy * dy;
                const EntityId<Group> candidate = other->group;
                if (distance < bestDistance ||
                    (distance == bestDistance &&
                     (candidate.slot < best.slot ||
                      (candidate.slot == best.slot && candidate.generation < best.generation)))) {
                    best = candidate;
                    bestDistance = distance;
                }
            }
        }
        return best;
    }

    void World::addGroupMember(EntityId<Group> groupId, EntityId<Unit> id, Unit& unit) {
        Group& group = *m_groups.get(groupId);
        group.members.push_back(id);
        unit.group = groupId;
        if (!group.manualFormation) {
            const std::size_t count = group.members.size();
            std::size_t perRow = 1;
            while (perRow * perRow < count) {
                ++perRow;
            }
            const std::size_t limit = std::min<std::size_t>({count, std::numeric_limits<std::uint8_t>::max(),
                                                             static_cast<std::size_t>(kMaxGroupParameter)});
            group.unitsPerRow = static_cast<std::uint8_t>(std::clamp<std::size_t>(perRow, 1, limit));
        }
        orderRepeat(group, false);
        // A repeat that gives no orders (a storm, a target gone) still sends the newcomer to his slot.
        if (!std::holds_alternative<MemberOrderTask>(unit.task)) {
            const auto slot = std::ranges::find(group.members, id);
            orderMember(group, static_cast<std::size_t>(slot - group.members.begin()), false);
        }
    }

}
