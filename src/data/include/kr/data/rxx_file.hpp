#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace kr::data {

    // Reader for KaM Remake .rxx sprite archives (docs/research/kam-remake/data-formats.md, section 2).
    // Used by the asset importer (ADR-0003) and, until the importer covers them, by the game, which reads the
    // archives from the Remake installation at runtime (ADR-0010 pkt 12).
    //
    // File layout: optional header ("RXX1" + 32 B metadata, or "RXX2" + u16 length + metadata text), then
    // a single zlib stream holding: i32 count, u8 flag[count], and for every flag == 1 sprite: u16 width,
    // u16 height, i16 pivotX, i16 pivotY, [Units only: i16 left, top, right, bottom], u8 rgba[4 * w * h],
    // u8 hasMask, [u8 mask[w * h] when hasMask]. All values little-endian.

    enum class RxxFormat : std::uint8_t {
        Headerless, // zlib stream from byte 0 (files written before RXX1)
        Rxx1,       // "RXX1" + 32 bytes of metadata
        Rxx2,       // "RXX2" + u16 length + metadata text
    };

    // Nothing in the file says whether sprites carry the extra bounds rectangle; KaM Remake decides by the
    // archive type (only Units.rxx / Units_a.rxx have it), so the caller has to tell the reader.
    enum class RxxLayout : std::uint8_t {
        Standard,
        WithBodyBounds,
    };

    // Rectangle of the sprite without its shadow, in sprite pixel coordinates (KaM Remake: SizeNoShadow).
    // Units use it for selection hit-testing.
    struct SpriteBounds {
        std::int16_t left = 0;
        std::int16_t top = 0;
        std::int16_t right = 0;
        std::int16_t bottom = 0;

        friend bool operator==(const SpriteBounds&, const SpriteBounds&) = default;
    };

    struct RxxSprite {
        std::int32_t index = 0; // 1-based, the same numbering KaM Remake uses everywhere
        bool present = false;   // false: empty slot, every other field stays zero / empty

        std::uint16_t width = 0;
        std::uint16_t height = 0;
        // Offset of the top-left pixel from the sprite's anchor point (usually negative).
        std::int16_t pivotX = 0;
        std::int16_t pivotY = 0;
        std::optional<SpriteBounds> bodyBounds; // set only when read with RxxLayout::WithBodyBounds

        // width * height pixels, row-major, 4 bytes each: R, G, B, A (straight alpha).
        std::vector<std::uint8_t> rgba;

        // Per pixel (width * height, row-major); empty when hasMask is false. The weight of team colour on
        // units and flags, the build-reveal order on house body sprites (255 shows first).
        bool hasMask = false;
        std::vector<std::uint8_t> mask;

        friend bool operator==(const RxxSprite&, const RxxSprite&) = default;
    };

    struct RxxFile {
        RxxFormat format = RxxFormat::Headerless;
        std::string metadata;           // raw header metadata (RXX2: build and date); empty when headerless
        std::vector<RxxSprite> sprites; // sprites[i].index == i + 1, empty slots included
    };

    enum class RxxError : std::uint8_t {
        None,
        CannotReadFile,  // file missing or unreadable
        UnknownFormat,   // neither an RXX1/RXX2 header nor a zlib stream
        TruncatedHeader, // header declares more metadata than the file holds
        CorruptStream,   // zlib rejected the compressed data
        TruncatedData,   // the (compressed or decompressed) data ends before the content it declares
        InvalidValue,    // negative sprite count, flag or hasMask other than 0/1
        LimitExceeded,   // sprite count, sprite size or total decompressed size above RxxLimits
    };

    // Upper bounds on what a file may make the reader allocate, so a small hostile or damaged file cannot ask
    // for gigabytes. The defaults leave a wide margin over every archive of the KaM Remake release (checked
    // by the opt-in real-data test, which reads them all with default limits).
    struct RxxLimits {
        std::uint32_t maxSpriteCount = std::uint32_t{1} << 20;
        std::uint16_t maxSpriteSide = 4096;
        std::size_t maxDecompressedBytes = std::size_t{1} << 30;
    };

    [[nodiscard]] std::string_view toString(RxxError error) noexcept;

    // No exceptions for format errors: the result carries either a file or the first error found.
    // (Allocation failure still throws std::bad_alloc, as everywhere else.)
    struct RxxReadResult {
        RxxError error = RxxError::None;
        RxxFile file; // meaningful only when ok()

        [[nodiscard]] bool ok() const noexcept { return error == RxxError::None; }
    };

    // Parses a whole .rxx file held in memory.
    [[nodiscard]] RxxReadResult parseRxx(std::span<const std::byte> fileBytes, RxxLayout layout,
                                         const RxxLimits& limits = {});

    // Reads `path` from disk and parses it.
    [[nodiscard]] RxxReadResult readRxx(const std::filesystem::path& path, RxxLayout layout,
                                        const RxxLimits& limits = {});

}
