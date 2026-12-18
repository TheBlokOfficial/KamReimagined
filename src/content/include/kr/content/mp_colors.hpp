#pragma once

#include <kr/data/color.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

// The flag colours of a multiplayer lobby, shared by the lobby page that offers them and every host that
// builds a lobby match from them.
namespace kr::content {

    // The 26 colours a multiplayer player can pick (ABGR), in the colour list's order after its random row.
    // The values are the colours of the original's multiplayer list.
    inline constexpr std::size_t kMpColorCount = 26;
    inline constexpr std::array<std::uint32_t, kMpColorCount> kMpColors = {
        0xFF0000EBU, 0xFF076CF8U, 0xFF00B5FFU, 0xFF07FFFFU, 0xFF0EC5A2U, 0xFF88FF88U, 0xFF07FF07U,
        0xFF00A100U, 0xFF134B00U, 0xFF7A9E00U, 0xFFFACE64U, 0xFFFB886DU, 0xFFCC6600U, 0xFF581F00U,
        0xFFCB3972U, 0xFF720468U, 0xFFDE8FFBU, 0xFFFF07FFU, 0xFF4A00A8U, 0xFF00005EU, 0xFF666690U,
        0xFF103C52U, 0xFF519EC9U, 0xFFFFFFFFU, 0xFF838383U, 0xFF1B1B1BU};

    // The colour of the lobby's colour number `index` (0 = random, n = kMpColors[n - 1]) as RGB; none for
    // random and for a number past the list.
    [[nodiscard]] constexpr std::optional<data::Rgb8> mpColor(std::uint8_t index) noexcept {
        if (index == 0 || index > kMpColorCount) {
            return std::nullopt;
        }
        const std::uint32_t abgr = kMpColors[index - 1U];
        return data::Rgb8{.r = static_cast<std::uint8_t>(abgr & 0xFFU),
                          .g = static_cast<std::uint8_t>((abgr >> 8U) & 0xFFU),
                          .b = static_cast<std::uint8_t>((abgr >> 16U) & 0xFFU)};
    }

}
