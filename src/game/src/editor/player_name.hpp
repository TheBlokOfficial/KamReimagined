#pragma once

#include <kr/data/localized_texts.hpp>

#include <cstdint>
#include <string>

namespace kr::game {

    // "Player 3" in the language of `texts`; `player` counts from 0, the name from 1.
    [[nodiscard]] inline std::string playerName(const data::LocalizedTexts& texts, std::uint8_t player) {
        constexpr std::uint32_t kPlayerText = 273; // "Player %d"
        std::string name = texts.text(kPlayerText);
        if (const std::size_t at = name.find("%d"); at != std::string::npos) {
            name.replace(at, 2, std::to_string(player + 1));
        }
        return name;
    }

}
