#include <kr/core/binary_stream.hpp>
#include <kr/data/rxx_file.hpp>

#include <catch2/catch_test_macros.hpp>
#include <zlib.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using kr::core::BinaryWriter;
using kr::data::parseRxx;
using kr::data::readRxx;
using kr::data::RxxError;
using kr::data::RxxFormat;
using kr::data::RxxLayout;
using kr::data::SpriteBounds;

namespace {

    struct TestSprite {
        std::uint16_t width = 0;
        std::uint16_t height = 0;
        std::int16_t pivotX = 0;
        std::int16_t pivotY = 0;
        std::optional<SpriteBounds> bounds;
        std::vector<std::uint8_t> rgba;
        std::optional<std::vector<std::uint8_t>> mask;
    };

    void writeRaw(BinaryWriter& w, const std::vector<std::uint8_t>& bytes) {
        for (const std::uint8_t b : bytes) {
            w.writeU8(b);
        }
    }

    // Uncompressed RXX content; std::nullopt entries are empty slots.
    std::vector<std::byte> buildPayload(const std::vector<std::optional<TestSprite>>& sprites) {
        BinaryWriter w;
        w.writeI32(static_cast<std::int32_t>(sprites.size()));
        for (const auto& sprite : sprites) {
            w.writeU8(sprite ? 1 : 0);
        }
        for (const auto& sprite : sprites) {
            if (!sprite) {
                continue;
            }
            w.writeU16(sprite->width);
            w.writeU16(sprite->height);
            w.writeI16(sprite->pivotX);
            w.writeI16(sprite->pivotY);
            if (sprite->bounds) {
                w.writeI16(sprite->bounds->left);
                w.writeI16(sprite->bounds->top);
                w.writeI16(sprite->bounds->right);
                w.writeI16(sprite->bounds->bottom);
            }
            writeRaw(w, sprite->rgba);
            w.writeU8(sprite->mask ? 1 : 0);
            if (sprite->mask) {
                writeRaw(w, *sprite->mask);
            }
        }
        return w.takeBuffer();
    }

    std::vector<std::byte> compress(const std::vector<std::byte>& payload) {
        uLongf size = compressBound(static_cast<uLong>(payload.size()));
        std::vector<std::byte> out(size);
        const auto* source = reinterpret_cast<const Bytef*>(payload.data());
        const int status = compress2(reinterpret_cast<Bytef*>(out.data()), &size, source,
                                     static_cast<uLong>(payload.size()), Z_BEST_COMPRESSION);
        REQUIRE(status == Z_OK);
        out.resize(size);
        return out;
    }

    void append(std::vector<std::byte>& out, std::string_view text) {
        for (const char c : text) {
            out.push_back(static_cast<std::byte>(c));
        }
    }

    std::vector<std::byte> rxx2File(std::string_view metadata, const std::vector<std::byte>& compressed) {
        std::vector<std::byte> file;
        append(file, "RXX2");
        file.push_back(static_cast<std::byte>(metadata.size() & 0xFFU));
        file.push_back(static_cast<std::byte>(metadata.size() >> 8U));
        append(file, metadata);
        file.insert(file.end(), compressed.begin(), compressed.end());
        return file;
    }

    // Two sprites around an empty slot: 2x2 with a team mask, then 1x1 without one.
    std::vector<std::optional<TestSprite>> sampleSprites() {
        TestSprite first;
        first.width = 2;
        first.height = 2;
        first.pivotX = -1;
        first.pivotY = -2;
        first.rgba = {1, 2, 3, 255, 4, 5, 6, 0, 7, 8, 9, 128, 10, 11, 12, 64};
        first.mask = std::vector<std::uint8_t>{0, 96, 192, 255};

        TestSprite third;
        third.width = 1;
        third.height = 1;
        third.pivotX = 5;
        third.pivotY = -7;
        third.rgba = {200, 100, 50, 25};

        return {first, std::nullopt, third};
    }

    void checkSampleSprites(const kr::data::RxxFile& file) {
        REQUIRE(file.sprites.size() == 3);

        const auto& first = file.sprites[0];
        CHECK(first.index == 1);
        CHECK(first.present);
        CHECK(first.width == 2);
        CHECK(first.height == 2);
        CHECK(first.pivotX == -1);
        CHECK(first.pivotY == -2);
        CHECK_FALSE(first.bodyBounds.has_value());
        CHECK(first.rgba ==
              std::vector<std::uint8_t>{1, 2, 3, 255, 4, 5, 6, 0, 7, 8, 9, 128, 10, 11, 12, 64});
        CHECK(first.hasTeamMask);
        CHECK(first.teamMask == std::vector<std::uint8_t>{0, 96, 192, 255});

        const auto& empty = file.sprites[1];
        CHECK(empty.index == 2);
        CHECK_FALSE(empty.present);
        CHECK(empty.width == 0);
        CHECK(empty.height == 0);
        CHECK(empty.rgba.empty());
        CHECK_FALSE(empty.hasTeamMask);

        const auto& third = file.sprites[2];
        CHECK(third.index == 3);
        CHECK(third.present);
        CHECK(third.pivotX == 5);
        CHECK(third.pivotY == -7);
        CHECK(third.rgba == std::vector<std::uint8_t>{200, 100, 50, 25});
        CHECK_FALSE(third.hasTeamMask);
        CHECK(third.teamMask.empty());
    }

}

TEST_CASE("RXX2 file with sprites, an empty slot and a team mask", "[data][rxx]") {
    const auto file = rxx2File("r1 test", compress(buildPayload(sampleSprites())));

    const auto result = parseRxx(file, RxxLayout::Standard);
    REQUIRE(result.ok());
    CHECK(result.file.format == RxxFormat::Rxx2);
    CHECK(result.file.metadata == "r1 test");
    checkSampleSprites(result.file);
}

TEST_CASE("RXX1 and headerless files carry the same content", "[data][rxx]") {
    const auto compressed = compress(buildPayload(sampleSprites()));

    SECTION("RXX1 skips 32 bytes of metadata") {
        std::vector<std::byte> file;
        append(file, "RXX1");
        append(file, std::string(32, 'm'));
        file.insert(file.end(), compressed.begin(), compressed.end());

        const auto result = parseRxx(file, RxxLayout::Standard);
        REQUIRE(result.ok());
        CHECK(result.file.format == RxxFormat::Rxx1);
        CHECK(result.file.metadata == std::string(32, 'm'));
        checkSampleSprites(result.file);
    }
    SECTION("headerless file is a bare zlib stream") {
        REQUIRE(compressed[0] == std::byte{0x78});
        REQUIRE(compressed[1] == std::byte{0xDA});

        const auto result = parseRxx(compressed, RxxLayout::Standard);
        REQUIRE(result.ok());
        CHECK(result.file.format == RxxFormat::Headerless);
        CHECK(result.file.metadata.empty());
        checkSampleSprites(result.file);
    }
}

TEST_CASE("Units layout reads the body bounds of every sprite", "[data][rxx]") {
    TestSprite unit;
    unit.width = 1;
    unit.height = 2;
    unit.pivotX = -3;
    unit.pivotY = -4;
    unit.bounds = SpriteBounds{-1, 2, 300, -400};
    unit.rgba = {1, 1, 1, 1, 2, 2, 2, 2};
    const auto file = rxx2File("", compress(buildPayload({std::nullopt, unit})));

    const auto result = parseRxx(file, RxxLayout::WithBodyBounds);
    REQUIRE(result.ok());
    REQUIRE(result.file.sprites.size() == 2);
    CHECK_FALSE(result.file.sprites[0].bodyBounds.has_value());
    const auto& sprite = result.file.sprites[1];
    REQUIRE(sprite.bodyBounds.has_value());
    CHECK(*sprite.bodyBounds == SpriteBounds{-1, 2, 300, -400});
    CHECK(sprite.rgba == std::vector<std::uint8_t>{1, 1, 1, 1, 2, 2, 2, 2});
}

TEST_CASE("Zero sprite count gives an empty file", "[data][rxx]") {
    const auto result = parseRxx(rxx2File("", compress(buildPayload({}))), RxxLayout::Standard);
    REQUIRE(result.ok());
    CHECK(result.file.sprites.empty());
}

TEST_CASE("Damaged RXX files are rejected with a specific error", "[data][rxx]") {
    const auto payload = buildPayload(sampleSprites());
    const auto compressed = compress(payload);

    SECTION("unknown magic") {
        std::vector<std::byte> file;
        append(file, "ABCDEFGH");
        CHECK(parseRxx(file, RxxLayout::Standard).error == RxxError::UnknownFormat);
    }
    SECTION("empty file") {
        CHECK(parseRxx({}, RxxLayout::Standard).error == RxxError::UnknownFormat);
    }
    SECTION("RXX2 metadata longer than the file") {
        std::vector<std::byte> file;
        append(file, "RXX2");
        file.push_back(std::byte{100});
        file.push_back(std::byte{0});
        append(file, "short");
        CHECK(parseRxx(file, RxxLayout::Standard).error == RxxError::TruncatedHeader);
    }
    SECTION("compressed stream cut short") {
        auto file = rxx2File("", compressed);
        file.resize(file.size() - compressed.size() / 2);
        CHECK(parseRxx(file, RxxLayout::Standard).error == RxxError::TruncatedData);
    }
    SECTION("decompressed content shorter than declared") {
        auto shortPayload = payload;
        shortPayload.resize(payload.size() - 3);
        const auto result = parseRxx(rxx2File("", compress(shortPayload)), RxxLayout::Standard);
        CHECK(result.error == RxxError::TruncatedData);
    }
    SECTION("standard file read with the Units layout runs out of data") {
        CHECK(parseRxx(rxx2File("", compressed), RxxLayout::WithBodyBounds).error != RxxError::None);
    }
    SECTION("invalid deflate block type") {
        auto broken = compressed;
        broken[2] = std::byte{0xFF}; // first block header: final, block type 3 (reserved)
        CHECK(parseRxx(rxx2File("", broken), RxxLayout::Standard).error == RxxError::CorruptStream);
    }
    SECTION("negative sprite count") {
        BinaryWriter w;
        w.writeI32(-1);
        const auto result = parseRxx(rxx2File("", compress(w.buffer())), RxxLayout::Standard);
        CHECK(result.error == RxxError::InvalidValue);
    }
    SECTION("flag other than 0 or 1") {
        auto badFlag = payload;
        badFlag[4] = std::byte{2};
        CHECK(parseRxx(rxx2File("", compress(badFlag)), RxxLayout::Standard).error == RxxError::InvalidValue);
    }
    SECTION("hasMask other than 0 or 1") {
        auto badMask = payload;
        // count, 3 flags, 8-byte sprite record, 16 bytes of pixels, then hasMask.
        badMask[4 + 3 + 8 + 16] = std::byte{7};
        CHECK(parseRxx(rxx2File("", compress(badMask)), RxxLayout::Standard).error == RxxError::InvalidValue);
    }
}

TEST_CASE("Tiny files declaring huge content are stopped by the limits", "[data][rxx]") {
    SECTION("sprite count bomb fails before allocating the flags") {
        BinaryWriter w;
        w.writeI32(INT32_MAX);
        const auto result = parseRxx(rxx2File("", compress(w.buffer())), RxxLayout::Standard);
        CHECK(result.error == RxxError::LimitExceeded);
    }
    SECTION("sprite dimension bomb fails before allocating the pixels") {
        BinaryWriter w;
        w.writeI32(1);
        w.writeU8(1);
        w.writeU16(0xFFFF);
        w.writeU16(0xFFFF);
        w.writeI16(0);
        w.writeI16(0);
        const auto result = parseRxx(rxx2File("", compress(w.buffer())), RxxLayout::Standard);
        CHECK(result.error == RxxError::LimitExceeded);
    }
}

TEST_CASE("Custom limits are enforced at their exact boundary", "[data][rxx]") {
    const auto payload = buildPayload(sampleSprites());
    const auto file = rxx2File("", compress(payload));
    kr::data::RxxLimits limits;

    SECTION("sprite count") {
        limits.maxSpriteCount = 3;
        CHECK(parseRxx(file, RxxLayout::Standard, limits).ok());
        limits.maxSpriteCount = 2;
        CHECK(parseRxx(file, RxxLayout::Standard, limits).error == RxxError::LimitExceeded);
    }
    SECTION("sprite side") {
        limits.maxSpriteSide = 2;
        CHECK(parseRxx(file, RxxLayout::Standard, limits).ok());
        limits.maxSpriteSide = 1;
        CHECK(parseRxx(file, RxxLayout::Standard, limits).error == RxxError::LimitExceeded);
    }
    SECTION("total decompressed bytes") {
        limits.maxDecompressedBytes = payload.size();
        CHECK(parseRxx(file, RxxLayout::Standard, limits).ok());
        limits.maxDecompressedBytes = payload.size() - 1;
        CHECK(parseRxx(file, RxxLayout::Standard, limits).error == RxxError::LimitExceeded);
    }
}

TEST_CASE("Missing file reports CannotReadFile", "[data][rxx]") {
    CHECK(readRxx("this/file/does/not/exist.rxx", RxxLayout::Standard).error == RxxError::CannotReadFile);
}
