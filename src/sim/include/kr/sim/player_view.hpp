#pragma once

#include <kr/sim/direction.hpp>
#include <kr/sim/entity_id.hpp>

#include <cstdint>
#include <functional>

namespace kr::sim {

    class World;
    struct Group;
    struct House;
    struct Unit;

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

    private:
        const World* m_world;
        std::uint8_t m_hand;
    };

}
