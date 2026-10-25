#pragma once

#include <kr/sim/direction.hpp>

#include <cstdint>

namespace kr::sim {

    class World;
    struct Unit;

    // How one hand sees another (ADR-0011 pkt 3). KaM Remake has no neutral relation.
    enum class Alliance : std::uint8_t { Ally, Enemy };

    // The soft combat rules (ADR-0011 pkt 16): one function per rule, which World's combat hooks only call.

    // Whether a unit of `owner` treats units of `other` as enemies: `owner`'s view, which `other`'s need not
    // match (World::alliance). Animals (kNatureOwner) are never anyone's enemy and have none, whatever the
    // matrix says (combat-alliances.md §4).
    [[nodiscard]] bool isEnemy(const World& world, std::uint8_t owner, std::uint8_t other) noexcept;

    // Whether `hand` sees `tile` without fog. Always true until the fog ADR (Q8). Called only from this
    // policy.
    [[nodiscard]] bool fullyRevealed(const World& world, std::uint8_t hand, TilePos tile) noexcept;

    // Whether `unit` can be targeted at all (outside houses and the like). Always true until the task ADR
    // (Q11). Called only from this policy.
    [[nodiscard]] bool isVisible(const Unit& unit) noexcept;

    // Whether `unit` may start a fight on its own (S1, S2, a victim's call for help, S13). Always true, as in
    // KaM Remake r16397; the forced-fight deviation candidate changes only this and acceptsGroupOrder().
    [[nodiscard]] bool mayAutoEngage(const Unit& unit) noexcept;

    struct GroupOrderContext;
    // S21: whether a group that lost a member repeats its order to close the gap (KaM Remake
    // OrderRepeat(False)); only outside a fight, which keeps the formation where the fight put it.
    [[nodiscard]] bool repeatAfterMemberDied(const GroupOrderContext& context) noexcept;

}
