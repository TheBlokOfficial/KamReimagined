#pragma once

#include <kr/data/color.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>

namespace kr::data {

    // Reader for KaM palettes (data/gfx/*.bbm), docs/research/kam-remake/data-formats.md §3. The files are
    // IFF, but KaM Remake does not parse the structure: it reads 256 RGB triplets at byte 48. We do the same.

    inline constexpr std::size_t kPaletteColorCount = 256;
    inline constexpr std::size_t kPaletteOffset = 48;
    inline constexpr std::size_t kPaletteBytes = kPaletteColorCount * 3;
    // Far above a real palette (about 1.3 KB), so a bigger file is not worth loading.
    inline constexpr std::size_t kPaletteMaxFileBytes = std::size_t{1} << 20;

    using Palette = std::array<Rgb8, kPaletteColorCount>;

    enum class PaletteError : std::uint8_t {
        None,
        CannotReadFile, // file missing, unreadable or larger than kPaletteMaxFileBytes
        TooShort,       // fewer than kPaletteOffset + kPaletteBytes bytes
    };

    [[nodiscard]] std::string_view toString(PaletteError error) noexcept;

    struct PaletteResult {
        PaletteError error = PaletteError::None;
        std::string message; // empty on success
        Palette colors{};    // meaningful only when ok()

        [[nodiscard]] bool ok() const noexcept { return error == PaletteError::None; }
    };

    // Parses a whole .bbm held in memory.
    [[nodiscard]] PaletteResult parsePalette(std::span<const std::byte> fileBytes);

    // Reads `path` from disk and parses it.
    [[nodiscard]] PaletteResult readPalette(const std::filesystem::path& path);

}
