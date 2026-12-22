#pragma once

#include <kr/core/random.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/direction.hpp>
#include <kr/sim/entity_id.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <span>

namespace kr::sim {

    class World;
    struct Group;
    struct House;
    struct Unit;
    struct UnitAttacked;

    // What one hand may read of the world (ADR-0030 "Same interface as a human"): its own units, groups and
    // houses, and everything else only through the fog queries the order rules use. A controller gets this
    // and a command sink, never a World; the header does not include world.hpp, so the `ai` module cannot
    // reach World through it. Non-owning: the world must outlive the view.
    class PlayerView {
    public:
        template <class T> using Visitor = std::function<void(EntityId<T>, const T&)>;

        PlayerView(const World& world, std::uint8_t hand) noexcept : m_world(&world), m_hand(hand) {}

        [[nodiscard]] std::uint8_t hand() const noexcept { return m_hand; }
        [[nodiscard]] std::uint32_t tickCount() const noexcept;

        // FogState::isExplored and isVisible for this hand.
        [[nodiscard]] bool isExplored(TilePos tile) const noexcept;
        [[nodiscard]] bool isVisible(TilePos tile) const noexcept;
        // The knowledge gates of the attack orders (FogState::knowsUnit, knowsHouse): false for a dead,
        // dying, stale or freed id.
        [[nodiscard]] bool knowsUnit(EntityId<Unit> id) const noexcept;
        [[nodiscard]] bool knowsHouse(EntityId<House> id) const noexcept;

        // How this hand sees `other`, one side only (World::alliance). Animals (kNatureOwner) are neither:
        // isEnemy() as combat asks it, isAlly() true only for a hand below kMaxPlayers, this one included.
        [[nodiscard]] bool isEnemy(std::uint8_t other) const noexcept;
        [[nodiscard]] bool isAlly(std::uint8_t other) const noexcept;

        // The hand's own living units, groups and houses, by slot order.
        void forEachOwnUnit(const Visitor<Unit>& visit) const;
        void forEachOwnGroup(const Visitor<Group>& visit) const;
        void forEachOwnHouse(const Visitor<House>& visit) const;
        // The living units and houses of the hands this one sees as enemies that it knows (knowsUnit,
        // knowsHouse), by slot order.
        void forEachKnownEnemyUnit(const Visitor<Unit>& visit) const;
        void forEachKnownEnemyHouse(const Visitor<House>& visit) const;
        // The squared Euclidean distance from `tile` to the nearest footprint cell of a living house this
        // hand knows (0 on the footprint), as KaM Remake's GetDistance measures houses; none otherwise.
        [[nodiscard]] std::optional<std::int64_t> houseCellDistance2(EntityId<House> id,
                                                                     TilePos tile) const noexcept;

        // Of a living own group, none for any other id: its warriors' group type (units.json `groupType`
        // of the flag bearer) and the flag bearer's tile.
        [[nodiscard]] std::optional<data::UnitGroupType> groupType(EntityId<Group> id) const noexcept;
        [[nodiscard]] std::optional<TilePos> leaderTile(EntityId<Group> id) const noexcept;
        // World::canGroupWalkTo for a living own group; false for any other id.
        [[nodiscard]] bool canGroupWalkTo(EntityId<Group> id, TilePos tile) const noexcept;
        // groupInFight (group_combat.hpp), the input of the order gate, for a living own group; false for any
        // other id.
        [[nodiscard]] bool groupInFight(EntityId<Group> id) const noexcept;

        // The last tick's UnitAttacked events whose victim is this hand's unit, reciprocal ones included, in
        // the order the tick raised them (ADR-0030 "the hand's events of the last tick, filtered"). The
        // attacker's id is empty unless this hand knows it (knowsUnit), as an attack order needs it; its
        // hand and kind stay, as Remake's notification gives them.
        void forEachAttackOnOwn(const std::function<void(const UnitAttacked&)>& visit) const;

        // Rules data, not state: the unit types by id (keys, group types, kinds) and the condition rules.
        [[nodiscard]] const data::UnitTypeTable& unitTypes() const noexcept;
        // Of a living own house, false for any other id: its type equips warriors (a barracks), and its
        // `equips` list names `unitType` and the hand has no unit lock on it, as EquipWarriors requires.
        [[nodiscard]] bool isBarracks(EntityId<House> id) const noexcept;
        [[nodiscard]] bool barracksEquips(EntityId<House> id, std::uint8_t unitType) const noexcept;
        // The ware ids one warrior of `unitType` costs, one piece each (a ware id >= kWareCount is never in
        // stock); empty for an unknown type.
        [[nodiscard]] std::span<const std::uint8_t> equipCost(std::uint8_t unitType) const noexcept;
        // The RngDomain::Ai stream of `subject` and `salt` on this tick, keyed by the match seed: the same
        // tick, subject and salt always give the same numbers, so a controller keeps no RNG state.
        [[nodiscard]] core::RandomStream aiRandom(std::uint32_t subject,
                                                  std::uint16_t salt = 0) const noexcept;

    private:
        // The living own group's flag bearer, null for any other id.
        [[nodiscard]] const Unit* ownLeader(EntityId<Group> id) const noexcept;

        const World* m_world;
        std::uint8_t m_hand;
    };

}
