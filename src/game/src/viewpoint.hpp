#pragma once

#include <kr/sim/goal.hpp>

#include <cstdint>
#include <optional>

namespace kr::game {

    // Whose eyes the shell shows the match through: the fog drawn, the notices, messages, goals and results
    // are those of `hand`. An empty hand is an all-seeing spectator, which no screen builds yet.
    struct Viewpoint {
        std::optional<std::uint8_t> hand;

        [[nodiscard]] static constexpr Viewpoint of(std::uint8_t hand) noexcept { return {hand}; }
        [[nodiscard]] static constexpr Viewpoint spectator() noexcept { return {}; }
    };

    // Whether the player looking through `viewpoint` may give orders, `outcome` being the outcome of its
    // hand. A spectator never may. A defeated player in a multiplayer match keeps watching with the input
    // off, while a defeated solo player who continued keeps it, as in the original.
    [[nodiscard]] constexpr bool canCommand(const Viewpoint& viewpoint, sim::HandOutcome outcome,
                                            bool multiplayer) noexcept {
        return viewpoint.hand.has_value() && !(multiplayer && outcome == sim::HandOutcome::Lost);
    }

}
