#pragma once

#include <kr/data/localized_texts.hpp>

#include <cstdint>
#include <string>

namespace kr::game {

    // Remake texts for a hand's name (combat-ui-hp-owner.md 3): the local hand is TX_PLAYER_YOU, any other
    // is TX_PLAYER_CLASSIC_AI_N ("Classic AI %d").
    inline constexpr std::uint32_t kHandYouText = 272;
    inline constexpr std::uint32_t kHandClassicAiText = 1217;

    // The name the owner hint and the house page show for `hand`. `game` never sets a hand's controller, so
    // the controller does not tell a player from an AI; every hand but `localHand` is "Classic AI hand + 1".
    // Advanced AI and the names a mission gives its hands are not covered.
    [[nodiscard]] std::string handOwnerName(std::uint8_t hand, std::uint8_t localHand,
                                            const data::LocalizedTexts& texts);

}
