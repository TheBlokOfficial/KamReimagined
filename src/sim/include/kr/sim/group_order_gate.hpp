#pragma once

#include <kr/sim/group.hpp>

#include <cstdint>

namespace kr::sim {

    // Who plays a hand (ADR-0009 pkt 7). World keeps one per hand and derives the OrderSource of the hand's
    // commands from it, not from the command, so a client cannot claim another source.
    enum class HandController : std::uint8_t { Human, Ai };

    [[nodiscard]] constexpr OrderSource orderSourceOf(HandController controller) noexcept {
        return controller == HandController::Ai ? OrderSource::Ai : OrderSource::Player;
    }

    // What the order gate knows of a group (World::groupOrderContext).
    struct GroupOrderContext {
        bool ranged = false;            // the group's units shoot, so they may leave a fight
        bool inFight = false;           // groupInFight (group_combat.hpp): a member fights a warrior
        bool blockPlayerOrders = false; // set by scripts, once they exist
        bool stormGroup = false;        // combat storm.groupTypes allows the group's type (combat.md E15)
    };

    // KaM Remake CanTakeOrders (ADR-0009 pkt 7, movement review §8.1): melee in a fight takes no player, AI
    // or script orders, ranged units do; a script may block player orders; mission orders always pass. The
    // one place the rule lives, for command execution, scripts and UI alike.
    [[nodiscard]] bool acceptsGroupOrder(const GroupOrderContext& context, OrderSource source) noexcept;

    // The storm's own gate on top of acceptsGroupOrder (ADR-0011 pkt 14, combat.md E15, C74): only a group
    // whose type may storm, and not while it fights, whatever the order's source. For the command, scripts
    // and the UI's storm button alike.
    [[nodiscard]] bool acceptsStorm(const GroupOrderContext& context) noexcept;

}
