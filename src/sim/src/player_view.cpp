#include <kr/sim/combat_policy.hpp>
#include <kr/sim/group_combat.hpp>
#include <kr/sim/house_cells.hpp>
#include <kr/sim/player_view.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_event.hpp>

#include <variant>

namespace kr::sim {

    std::uint32_t PlayerView::tickCount() const noexcept {
        return m_world->tickCount();
    }

    bool PlayerView::isExplored(TilePos tile) const noexcept {
        return m_world->fog().isExplored(m_hand, tile);
    }

    bool PlayerView::isVisible(TilePos tile) const noexcept {
        return m_world->fog().isVisible(m_hand, tile);
    }

    bool PlayerView::knowsUnit(EntityId<Unit> id) const noexcept {
        const Unit* unit = m_world->units().get(id);
        return unit != nullptr && m_world->units().isAlive(id) && m_world->fog().knowsUnit(m_hand, *unit);
    }

    bool PlayerView::knowsHouse(EntityId<House> id) const noexcept {
        const House* house = m_world->houses().get(id);
        return house != nullptr && m_world->houses().isAlive(id) &&
               m_world->fog().knowsHouse(m_hand, id, *house, m_world->houseTypes());
    }

    bool PlayerView::isEnemy(std::uint8_t other) const noexcept {
        return sim::isEnemy(*m_world, m_hand, other);
    }

    bool PlayerView::isAlly(std::uint8_t other) const noexcept {
        return m_hand < kMaxPlayers && other < kMaxPlayers &&
               m_world->alliance(m_hand, other) == Alliance::Ally;
    }

    void PlayerView::forEachOwnUnit(const Visitor<Unit>& visit) const {
        m_world->units().forEachAlive([&](EntityId<Unit> id, const Unit& unit) {
            if (unit.owner == m_hand && !isDeadOrDying(unit)) {
                visit(id, unit);
            }
        });
    }

    void PlayerView::forEachOwnGroup(const Visitor<Group>& visit) const {
        m_world->groups().forEachAlive([&](EntityId<Group> id, const Group& group) {
            if (group.owner == m_hand) {
                visit(id, group);
            }
        });
    }

    void PlayerView::forEachOwnHouse(const Visitor<House>& visit) const {
        m_world->houses().forEachAlive([&](EntityId<House> id, const House& house) {
            if (house.owner == m_hand) {
                visit(id, house);
            }
        });
    }

    void PlayerView::forEachKnownEnemyUnit(const Visitor<Unit>& visit) const {
        const FogState& fog = m_world->fog();
        m_world->units().forEachAlive([&](EntityId<Unit> id, const Unit& unit) {
            if (isEnemy(unit.owner) && fog.knowsUnit(m_hand, unit)) {
                visit(id, unit);
            }
        });
    }

    const Unit* PlayerView::ownLeader(EntityId<Group> id) const noexcept {
        const Group* group = m_world->groups().get(id);
        if (group == nullptr || !m_world->groups().isAlive(id) || group->owner != m_hand ||
            group->members.empty()) {
            return nullptr;
        }
        return m_world->units().get(group->members.front());
    }

    std::optional<data::UnitGroupType> PlayerView::groupType(EntityId<Group> id) const noexcept {
        const Unit* leader = ownLeader(id);
        if (leader == nullptr) {
            return std::nullopt;
        }
        return m_world->unitDefinitions().types.types[static_cast<std::size_t>(leader->type)].groupType;
    }

    std::optional<TilePos> PlayerView::leaderTile(EntityId<Group> id) const noexcept {
        const Unit* leader = ownLeader(id);
        if (leader == nullptr) {
            return std::nullopt;
        }
        return leader->tile;
    }

    bool PlayerView::canGroupWalkTo(EntityId<Group> id, TilePos tile) const noexcept {
        return ownLeader(id) != nullptr && m_world->canGroupWalkTo(id, tile);
    }

    bool PlayerView::groupInFight(EntityId<Group> id) const noexcept {
        return ownLeader(id) != nullptr && sim::groupInFight(*m_world, *m_world->groups().get(id));
    }

    void PlayerView::forEachAttackOnOwn(const std::function<void(const UnitAttacked&)>& visit) const {
        for (const WorldEvent& event : m_world->lastEvents()) {
            const auto* attacked = std::get_if<UnitAttacked>(&event);
            if (attacked == nullptr || attacked->victimHand != m_hand) {
                continue;
            }
            UnitAttacked seen = *attacked;
            if (!knowsUnit(seen.attacker)) {
                seen.attacker = {};
            }
            visit(seen);
        }
    }

    void PlayerView::forEachKnownEnemyHouse(const Visitor<House>& visit) const {
        const FogState& fog = m_world->fog();
        m_world->houses().forEachAlive([&](EntityId<House> id, const House& house) {
            if (isEnemy(house.owner) && fog.knowsHouse(m_hand, id, house, m_world->houseTypes())) {
                visit(id, house);
            }
        });
    }

    std::optional<std::int64_t> PlayerView::houseCellDistance2(EntityId<House> id,
                                                               TilePos tile) const noexcept {
        const House* house = m_world->houses().get(id);
        if (!knowsHouse(id) || house->type >= m_world->houseTypes().types.size()) {
            return std::nullopt;
        }
        return nearestCellDistance2(
            tile, houseCells(m_world->houseTypes().types[house->type].plan, {house->x, house->y}));
    }

}
