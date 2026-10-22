// Metrics of the real KaM Remake UI fonts, measured from the installation (ADR-0010 point 7,
// docs/research/kam-remake/gui-fonts.md section 1). Runs only when KR_KAM_REMAKE_DIR points at a KaM Remake
// installation; otherwise the tests are skipped.

#include <kr/data/fntx_file.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>

namespace fs = std::filesystem;

using kr::data::FntxFont;
using kr::data::FntxGlyph;
using kr::data::readFntx;

namespace {

    struct FontMetrics {
        const char* name;
        int baseHeight;
        int charSpacing;
        int wordSpacing;
    };

    constexpr FontMetrics kFonts[] = {
        {"outline", 14, -2, 6}, {"grey", 13, -1, 5}, {"metal", 13, 1, 6},
        {"game", 13, 1, 5},     {"mini", 8, 1, 4},
    };

    // Polish diacritics ą ć ę ł ń ó ś ź ż and their capitals, as UTF-16 code units.
    constexpr std::u32string_view kPolishLetters = U"ąćęłńóśźżĄĆĘŁŃÓŚŹ"
                                                   U"Ż";

    FntxFont loadFont(const char* name) {
        const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
        if (dir == nullptr) {
            SKIP("KR_KAM_REMAKE_DIR not set");
        }
        auto result = readFntx(fs::path(dir) / "data" / "gfx" / "fonts" / (std::string(name) + ".fntx"));
        REQUIRE(result.ok());
        return std::move(result.font);
    }

}

TEST_CASE("KaM Remake fonts have the measured spacing and 256x512 atlases", "[data][fntx][kam-remake]") {
    for (const FontMetrics& expected : kFonts) {
        INFO("font " << expected.name);
        const FntxFont font = loadFont(expected.name);
        CHECK(font.baseHeight == expected.baseHeight);
        CHECK(font.charSpacing == expected.charSpacing);
        CHECK(font.wordSpacing == expected.wordSpacing);
        CHECK(int{font.lineSpacing} == 5);
        CHECK(font.lineHeight() == expected.baseHeight + 5);
        CHECK(font.atlasWidth == 256);
        CHECK(font.atlasHeight == 512);
    }
}

TEST_CASE("KaM Remake outline font glyph metrics", "[data][fntx][kam-remake]") {
    const FntxFont font = loadFont("outline");

    const FntxGlyph* upperA = font.findGlyph(U'A');
    REQUIRE(upperA != nullptr);
    CHECK(upperA->width == 15);
    CHECK(upperA->height == 14);
    CHECK(upperA->yOffset == 0);

    const FntxGlyph* lowerA = font.findGlyph(U'a');
    REQUIRE(lowerA != nullptr);
    CHECK(lowerA->width == 10);
    CHECK(lowerA->height == 10);
    CHECK(lowerA->yOffset == 4);

    // The ogonek makes the bitmap taller but it stays on the same baseline.
    const FntxGlyph* ogonekA = font.findGlyph(U'ą');
    REQUIRE(ogonekA != nullptr);
    CHECK(ogonekA->width == 10);
    CHECK(ogonekA->height == 12);
    CHECK(ogonekA->yOffset == 4);
}

TEST_CASE("KaM Remake fonts keep the replacement glyph and the Polish letters in atlas 0",
          "[data][fntx][kam-remake]") {
    for (const FontMetrics& expected : kFonts) {
        INFO("font " << expected.name);
        const FntxFont font = loadFont(expected.name);
        CHECK(font.fallbackGlyph() != nullptr);
        for (const char32_t c : kPolishLetters) {
            INFO("code point " << static_cast<std::uint32_t>(c));
            const FntxGlyph* glyph = font.findGlyph(c);
            REQUIRE(glyph != nullptr);
            CHECK(glyph->atlasIndex == 0);
        }
    }
}
