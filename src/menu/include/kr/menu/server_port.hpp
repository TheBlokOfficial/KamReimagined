#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

namespace kr::menu {

    // The port the game server listens on and the client connects to unless the player types another.
    inline constexpr std::uint16_t kDefaultServerPort = 56789;

    // Reads a port typed in a text field: optional spaces around decimal digits, a value of 1..65535. Empty,
    // non-numeric, zero or out-of-range text gives nullopt, so a caller falls back to kDefaultServerPort
    // instead of failing on an empty field.
    [[nodiscard]] std::optional<std::uint16_t> parsePort(std::string_view text) noexcept;

}
