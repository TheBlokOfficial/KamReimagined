#include <kr/core/binary_stream.hpp>
#include <kr/data/fntx_file.hpp>

#include <catch2/catch_test_macros.hpp>
#include <zlib.h>

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <vector>

using kr::core::BinaryWriter;
using kr::data::FntxAtlasSet;
using kr::data::FntxError;
using kr::data::parseFntx;
using kr::data::readFntx;

namespace {

    struct TestGlyph {
        std::uint16_t code = 0;
        std::uint16_t width = 0;
        std::uint16_t height = 0;
        std::int16_t yOffset = 0;
        std::uint16_t atlas = 0;
        float u1 = 0;
        float v1 = 0;
        float u2 = 0;
        float v2 = 0;
    };

    constexpr std::uint16_t kAtlasSide = 16;

    std::vector<std::byte> buildPayload(const std::vector<TestGlyph>& glyphs, std::uint8_t atlasCount,
                                        std::byte magicFirst = std::byte{'F'},
                                        std::uint16_t atlasSide = kAtlasSide) {
        BinaryWriter w;
        w.writeU8(static_cast<std::uint8_t>(magicFirst));
        w.writeU8('N');
        w.writeU8('T');
        w.writeU8('X');
        w.writeI16(11); // baseHeight
        w.writeI16(4);  // wordSpacing
        w.writeI16(-1); // charSpacing
        w.writeU8(5);   // lineSpacing

        std::array<std::uint8_t, 65536> used{};
        for (const TestGlyph& glyph : glyphs) {
            used[glyph.code] = 1;
        }
        for (const std::uint8_t flag : used) {
            w.writeU8(flag);
        }
        for (const TestGlyph& glyph : glyphs) {
            w.writeU16(glyph.width);
            w.writeU16(glyph.height);
            w.writeI16(glyph.yOffset);
            w.writeU16(glyph.atlas);
            for (const float uv : {glyph.u1, glyph.v1, glyph.u2, glyph.v2}) {
                w.writeU32(std::bit_cast<std::uint32_t>(uv));
            }
        }
        w.writeU8(atlasCount);
        w.writeU16(atlasSide);
        w.writeU16(atlasSide);
        for (std::size_t atlas = 0; atlas < atlasCount; ++atlas) {
            for (std::size_t i = 0; i < std::size_t{atlasSide} * atlasSide * 4; ++i) {
                w.writeU8(static_cast<std::uint8_t>(atlas * 100 + i % 7));
            }
        }
        return w.takeBuffer();
    }

    std::vector<std::byte> compress(const std::vector<std::byte>& payload) {
        uLongf size = compressBound(static_cast<uLong>(payload.size()));
        std::vector<std::byte> out(size);
        const int status = compress2(reinterpret_cast<Bytef*>(out.data()), &size,
                                     reinterpret_cast<const Bytef*>(payload.data()),
                                     static_cast<uLong>(payload.size()), Z_BEST_COMPRESSION);
        REQUIRE(status == Z_OK);
        out.resize(size);
        return out;
    }

    // UVs the way the Remake's font editor writes them: pixel / atlas side.
    TestGlyph glyphAt(std::uint16_t code, std::uint16_t atlas, int x, int y, int w, int h) {
        const auto side = static_cast<float>(kAtlasSide);
        return {code,
                static_cast<std::uint16_t>(w),
                static_cast<std::uint16_t>(h),
                -2,
                atlas,
                static_cast<float>(x) / side,
                static_cast<float>(y) / side,
                static_cast<float>(x + w) / side,
                static_cast<float>(y + h) / side};
    }

}

TEST_CASE("parseFntx reads metrics, glyph rectangles and every atlas", "[data][fntx]") {
    const std::vector<TestGlyph> glyphs = {glyphAt(0, 0, 0, 0, 5, 7), glyphAt(65, 0, 5, 3, 6, 8),
                                           glyphAt(1046, 1, 9, 5, 7, 9)};
    const auto result = parseFntx(compress(buildPayload(glyphs, 2)));
    REQUIRE(result.ok());
    const auto& font = result.font;

    CHECK(font.baseHeight == 11);
    CHECK(font.wordSpacing == 4);
    CHECK(font.charSpacing == -1);
    CHECK(font.lineSpacing == 5);
    CHECK(font.lineHeight() == 16);
    REQUIRE(font.atlases.size() == 2);
    CHECK(font.atlasWidth == kAtlasSide);
    CHECK(font.atlasHeight == kAtlasSide);
    CHECK(font.atlases[1].size() == 16 * 16 * 4);
    CHECK(font.atlases[1][0] == 100);
    CHECK(font.atlases[0][8] == 1);

    REQUIRE(font.glyphs.size() == 3);
    const auto* a = font.findGlyph(U'A');
    REQUIRE(a != nullptr);
    CHECK(a->width == 6);
    CHECK(a->height == 8);
    CHECK(a->yOffset == -2);
    CHECK(a->atlasIndex == 0);
    CHECK(a->atlasX == 5);
    CHECK(a->atlasY == 3);
    CHECK(a->atlasWidth == 6);
    CHECK(a->atlasHeight == 8);

    const auto* wide = font.findGlyph(U'Ж');
    REQUIRE(wide != nullptr);
    CHECK(wide->atlasIndex == 1);
    CHECK(wide->atlasX == 9);
}

TEST_CASE("FntxFont maps missing characters to glyph 0", "[data][fntx]") {
    const auto result =
        parseFntx(compress(buildPayload({glyphAt(0, 0, 0, 0, 5, 7), glyphAt(65, 0, 5, 3, 6, 8)}, 1)));
    REQUIRE(result.ok());
    CHECK(result.font.findGlyph(U'Z') == nullptr);
    CHECK(result.font.findGlyph(U'\U0001F600') == nullptr);
    REQUIRE(result.font.fallbackGlyph() != nullptr);
    CHECK(result.font.fallbackGlyph()->width == 5);
}

TEST_CASE("parseFntx rejects damaged files with a specific error", "[data][fntx]") {
    const std::vector<TestGlyph> glyphs = {glyphAt(65, 0, 0, 0, 6, 8)};

    SECTION("wrong signature") {
        CHECK(parseFntx(compress(buildPayload(glyphs, 1, std::byte{'X'}))).error == FntxError::BadMagic);
    }
    SECTION("not zlib") {
        const std::vector<std::byte> junk(64, std::byte{0x42});
        CHECK(parseFntx(junk).error == FntxError::CorruptStream);
    }
    SECTION("atlas data cut short") {
        auto payload = buildPayload(glyphs, 1);
        payload.resize(payload.size() - 10);
        CHECK(parseFntx(compress(payload)).error == FntxError::TruncatedData);
    }
    SECTION("glyph in a missing atlas") {
        CHECK(parseFntx(compress(buildPayload({glyphAt(65, 1, 0, 0, 6, 8)}, 1))).error ==
              FntxError::InvalidValue);
    }
    SECTION("glyph rectangle outside the atlas") {
        CHECK(parseFntx(compress(buildPayload({glyphAt(65, 0, 12, 0, 6, 8)}, 1))).error ==
              FntxError::InvalidValue);
    }
    SECTION("atlas larger than the limit") {
        kr::data::FntxLimits limits;
        limits.maxAtlasSide = 8;
        CHECK(parseFntx(compress(buildPayload(glyphs, 1)), FntxAtlasSet::All, limits).error ==
              FntxError::LimitExceeded);
    }
    SECTION("atlases of zero size") {
        CHECK(parseFntx(compress(buildPayload(glyphs, 1, std::byte{'F'}, 0))).error ==
              FntxError::InvalidValue);
    }
}

TEST_CASE("parseFntx with FirstOnly keeps atlas 0 and drops the glyphs of the others", "[data][fntx]") {
    const std::vector<TestGlyph> glyphs = {glyphAt(0, 0, 0, 0, 5, 7), glyphAt(65, 0, 5, 3, 6, 8),
                                           glyphAt(1046, 1, 9, 5, 7, 9)};

    SECTION("synthetic font with two atlases") {
        const auto result = parseFntx(compress(buildPayload(glyphs, 2)), FntxAtlasSet::FirstOnly);
        REQUIRE(result.ok());
        REQUIRE(result.font.atlases.size() == 1);
        CHECK(result.font.atlases[0][8] == 1);
        REQUIRE(result.font.glyphs.size() == 2);
        CHECK(result.font.findGlyph(U'A') != nullptr);
        CHECK(result.font.findGlyph(U'Ж') == nullptr);
        for (const auto& glyph : result.font.glyphs) {
            CHECK(glyph.atlasIndex == 0);
        }
    }
    SECTION("the data of the skipped atlases is not needed") {
        auto payload = buildPayload(glyphs, 2);
        payload.resize(payload.size() - 10); // cuts into atlas 1
        const auto compressed = compress(payload);
        CHECK(parseFntx(compressed, FntxAtlasSet::FirstOnly).ok());
        CHECK(parseFntx(compressed, FntxAtlasSet::All).error == FntxError::TruncatedData);
    }
    SECTION("glyphs are still checked against the declared atlas count") {
        CHECK(parseFntx(compress(buildPayload({glyphAt(65, 2, 0, 0, 6, 8)}, 2)), FntxAtlasSet::FirstOnly)
                  .error == FntxError::InvalidValue);
    }
}

TEST_CASE("readFntx reports a missing file", "[data][fntx]") {
    CHECK(readFntx("does/not/exist.fntx").error == FntxError::CannotReadFile);
}
