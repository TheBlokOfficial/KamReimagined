#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace kr::menu {

    // The longest multiplayer player name, in characters.
    inline constexpr std::size_t kPlayerNameMaxLength = 16;

    enum class NameError : std::uint8_t {
        None,
        Blank,    // empty, or with a space or tab at either end
        Reserved, // equals the name of a closed slot, an open slot or an AI player
        TooLong,  // longer than kPlayerNameMaxLength
        Illegal   // a character outside 32..126, or one of the sequences | [$ [] <$
    };

    // Checks a typed player name. The checks run in the order of NameError and the first failure wins.
    // `reserved` holds the texts a player may not take; each is compared after trimming. Case counts.
    [[nodiscard]] NameError validatePlayerName(std::string_view name, std::span<const std::string> reserved);

}
