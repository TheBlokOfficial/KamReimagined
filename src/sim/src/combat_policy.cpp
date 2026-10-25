#include <kr/sim/combat_policy.hpp>
#include <kr/sim/group_order_gate.hpp>
#include <kr/sim/unit.hpp>
#include <kr/sim/world.hpp>

namespace kr::sim {

    bool isEnemy(const World& world, std::uint8_t owner, std::uint8_t other) noexcept {
        // KaM Remake checks animals before the matrix: they have no row in it.
        if (owner == kNatureOwner || other == kNatureOwner) {
            return false;
        }
        return world.alliance(owner, other) == Alliance::Enemy;
    }

    bool fullyRevealed(const World& /*world*/, std::uint8_t /*hand*/, TilePos /*tile*/) noexcept {
        return true;
    }

    bool isVisible(const Unit& /*unit*/) noexcept {
        return true;
    }

    bool mayAutoEngage(const Unit& /*unit*/) noexcept {
        return true;
    }

    bool repeatAfterMemberDied(const GroupOrderContext& context) noexcept {
        return !context.inFight;
    }

}
