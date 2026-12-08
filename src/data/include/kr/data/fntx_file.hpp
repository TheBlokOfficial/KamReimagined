#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string_view>
#include <vector>

namespace kr::data {

    // Reader for KaM Remake .fntx bitmap fonts (docs/research/kam-remake/gui-fonts.md, section 1.3).
    //
    // File layout: one zlib stream holding "FNTX", i16 baseHeight, i16 wordSpacing, i16 charSpacing,
    // u8 lineSpacing, u8 used[65536] (index = UTF-16 code unit), one 24-byte record per used code in index
    // order (u16 width, u16 height, i16 yOffset, u16 atlasId, f32 u1, v1, u2, v2), u8 atlasCount, u16
    // texWidth, u16 texHeight, then atlasCount * texWidth * texHeight * 4 bytes of RGBA. All values
    // little-endian.

    struct FntxGlyph {
        std::uint16_t codePoint = 0; // UTF-16 code unit the glyph is stored under

        // Metrics as stored in the file. `width` is the advance base (before charSpacing), `height` the
        // bitmap height, `yOffset` the distance from the top of the text cell to the top of the bitmap.
        std::uint16_t width = 0;
        std::uint16_t height = 0;
        std::int16_t yOffset = 0;

        // Pixel rectangle in atlas `atlasIndex`: the file's UVs scaled by the atlas size and rounded
        // (the file stores u = x / texWidth, so the rounding recovers the original integer rectangle).
        std::uint16_t atlasIndex = 0;
        std::uint16_t atlasX = 0;
        std::uint16_t atlasY = 0;
        std::uint16_t atlasWidth = 0;
        std::uint16_t atlasHeight = 0;

        friend bool operator==(const FntxGlyph&, const FntxGlyph&) = default;
    };

    struct FntxFont {
        std::int16_t baseHeight = 0;
        std::int16_t wordSpacing = 0; // advance of the space character
        std::int16_t charSpacing = 0; // added after every character, may be negative
        std::uint8_t lineSpacing = 0;

        std::uint16_t atlasWidth = 0; // shared by every atlas
        std::uint16_t atlasHeight = 0;
        // atlases[i]: atlasWidth * atlasHeight pixels, row-major, 4 bytes each: R, G, B, A.
        std::vector<std::vector<std::uint8_t>> atlases;

        std::vector<FntxGlyph> glyphs; // sorted by codePoint, every code at most once

        // Distance between two text lines.
        [[nodiscard]] int lineHeight() const noexcept { return int{baseHeight} + int{lineSpacing}; }

        // nullptr when the font has no glyph for `codePoint` (also for code points above U+FFFF). Text layout
        // handles space, '|', tab and '\n' before calling this: a space advances by `wordSpacing` and has no
        // glyph of its own.
        [[nodiscard]] const FntxGlyph* findGlyph(char32_t codePoint) const noexcept;

        // KaM Remake draws characters missing from a font as glyph 0 (the replacement box). Returns that
        // glyph, or nullptr when the font lacks code point 0 itself.
        [[nodiscard]] const FntxGlyph* fallbackGlyph() const noexcept { return findGlyph(0); }

        friend bool operator==(const FntxFont&, const FntxFont&) = default;
    };

    enum class FntxError : std::uint8_t {
        None,
        CannotReadFile, // file missing or unreadable
        CorruptStream,  // zlib rejected the compressed data
        TruncatedData,  // the (compressed or decompressed) data ends before the content it declares
        BadMagic,       // decompressed data does not start with "FNTX"
        InvalidValue,   // glyph points at an undeclared atlas or outside it, or atlases of zero size
        LimitExceeded,  // atlas size or total decompressed size above FntxLimits
    };

    // Upper bounds on what a file may make the reader allocate. The defaults leave a wide margin over the
    // fonts of the KaM Remake release (checked by the opt-in real-data test).
    struct FntxLimits {
        std::uint16_t maxAtlasSide = 8192;
        std::size_t maxDecompressedBytes = std::size_t{1} << 27; // 128 MiB
    };

    // Which atlases of the file to load. KaM Remake loads every atlas only for locales with
    // LocaleInfo::needsFullFonts (its LoadFullFonts setting, off by default); otherwise it keeps atlas 0,
    // which holds the glyphs of the Latin-based locales such as `pol` and `eng`. Callers pick the mode from
    // LocaleInfo::needsFullFonts of the chosen locale. FirstOnly skips the glyphs of the other atlases, so
    // every kept glyph has atlasIndex 0.
    enum class FntxAtlasSet : std::uint8_t {
        All,
        FirstOnly,
    };

    [[nodiscard]] std::string_view toString(FntxError error) noexcept;

    // No exceptions for format errors, like readRxx; allocation failure still throws std::bad_alloc.
    struct FntxReadResult {
        FntxError error = FntxError::None;
        FntxFont font; // meaningful only when ok()

        [[nodiscard]] bool ok() const noexcept { return error == FntxError::None; }
    };

    // Parses a whole .fntx file held in memory.
    [[nodiscard]] FntxReadResult parseFntx(std::span<const std::byte> fileBytes,
                                           FntxAtlasSet atlasSet = FntxAtlasSet::All,
                                           const FntxLimits& limits = {});

    // Reads `path` from disk and parses it.
    [[nodiscard]] FntxReadResult readFntx(const std::filesystem::path& path,
                                          FntxAtlasSet atlasSet = FntxAtlasSet::All,
                                          const FntxLimits& limits = {});

}
