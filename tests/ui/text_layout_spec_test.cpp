// Text layout rules of ADR-0010 point 7 and docs/research/kam-remake/gui-fonts.md sections 2-3, complementing
// text_layout_test.cpp: UTF-8, tabs, colour across lines and wraps, empty lines, per-line alignment of
// wrapped text, negative charSpacing, and the metrics of the real fonts (needs KR_KAM_REMAKE_DIR).

#include <kr/ui/text_layout.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <utility>

using kr::data::FntxAtlasSet;
using kr::data::FntxFont;
using kr::data::FntxGlyph;
using kr::ui::layoutText;
using kr::ui::measureText;
using kr::ui::TextAlign;
using kr::ui::TextOptions;

namespace {

    FntxGlyph makeGlyph(std::uint16_t code, std::uint16_t width) {
        FntxGlyph glyph;
        glyph.codePoint = code;
        glyph.width = width;
        glyph.height = 8;
        return glyph;
    }

    // Line height 15; advances with charSpacing 2: a 12, b 6, U+0105 7, replacement glyph 10, space 6.
    FntxFont font(int charSpacing = 2) {
        FntxFont result;
        result.baseHeight = 10;
        result.wordSpacing = 6;
        result.charSpacing = static_cast<std::int16_t>(charSpacing);
        result.lineSpacing = 5;
        result.glyphs = {makeGlyph(0, 8), makeGlyph('a', 10), makeGlyph('b', 4), makeGlyph(0x105, 5)};
        return result;
    }

    FntxFont loadReal(const char* name, FntxAtlasSet set = FntxAtlasSet::All) {
        const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
        if (dir == nullptr) {
            SKIP("KR_KAM_REMAKE_DIR not set");
        }
        auto result = kr::data::readFntx(
            std::filesystem::path(dir) / "data" / "gfx" / "fonts" / (std::string(name) + ".fntx"), set);
        REQUIRE(result.ok());
        return std::move(result.font);
    }

}

TEST_CASE("UTF-8 text is laid out by code point and a tab advances to the next multiple of 30",
          "[ui][text]") {
    const FntxFont f = font();
    auto layout = layoutText(f, FntxAtlasSet::All, "a\xC4\x85");
    REQUIRE(layout.glyphs.size() == 2);
    CHECK(layout.glyphs[1].glyph->codePoint == 0x105);
    CHECK(layout.glyphs[1].x == 12);
    CHECK(layout.width == 17); // 12 + 7 - charSpacing

    layout = layoutText(f, FntxAtlasSet::All, "a\tb|aaa\tb");
    REQUIRE(layout.glyphs.size() == 6);
    CHECK(layout.glyphs[1].x == 30); // 12 -> 30
    CHECK(layout.glyphs[5].x == 60); // 36 -> 60
}

TEST_CASE("a colour tag is BBGGRR with alpha FF and carries across lines until [] or the end", "[ui][text]") {
    TextOptions options;
    options.defaultColor = 0xFF808080U;
    const auto layout = layoutText(font(), FntxAtlasSet::All, "[$112233]a|b[]a", options);
    REQUIRE(layout.glyphs.size() == 3);
    CHECK(layout.glyphs[0].color == 0xFF112233U);
    CHECK(layout.glyphs[1].color == 0xFF112233U);
    CHECK(layout.glyphs[2].color == 0xFF808080U);
}

TEST_CASE("an empty line between two '|' still takes a line height", "[ui][text]") {
    const auto layout = layoutText(font(), FntxAtlasSet::All, "a||b");
    REQUIRE(layout.lines.size() == 3);
    CHECK(layout.lines[1].glyphCount == 0);
    CHECK(layout.lines[2].y == 30);
    CHECK(layout.height == 45);
    CHECK(layout.width == 10); // widest line: 'a' without charSpacing
}

TEST_CASE("wrapping works on tabs, inside words and keeps the colour, each line aligned on its own",
          "[ui][text]") {
    const FntxFont f = font();
    TextOptions options;
    options.wrap = true;
    options.boxWidth = 25;
    auto layout = layoutText(f, FntxAtlasSet::All, "a\tb", options);
    REQUIRE(layout.lines.size() == 2);
    CHECK(layout.glyphs[1].x == 0);

    options.boxWidth = 26;
    layout = layoutText(f, FntxAtlasSet::All, "[$112233]aaaa", options);
    REQUIRE(layout.lines.size() == 2);
    CHECK(layout.lines[1].glyphCount == 2);
    CHECK(layout.glyphs[3].color == 0xFF112233U);

    options.boxWidth = 38;
    options.align = TextAlign::Center;
    layout = layoutText(f, FntxAtlasSet::All, "aa bb", options);
    REQUIRE(layout.lines.size() == 2);
    CHECK(layout.lines[0].x == 8);  // (38 - 22) / 2
    CHECK(layout.lines[1].x == 14); // (38 - 10) / 2
}

TEST_CASE("a missing character advances by max(0, charSpacing) with the first atlas only", "[ui][text]") {
    const FntxFont f = font(-3);
    auto layout = layoutText(f, FntxAtlasSet::FirstOnly, "za");
    REQUIRE(layout.glyphs.size() == 1);
    CHECK(layout.glyphs[0].x == 0);
    CHECK(layout.width == 10); // the 'a' bitmap width, the trailing -3 is dropped

    CHECK(measureText(f, FntxAtlasSet::All, "z").width == 8); // glyph 0 (advance 5) minus charSpacing
}

TEST_CASE("KaM Remake fonts: line width is 2*W(A) + charSpacing + wordSpacing for \"A A\"",
          "[ui][text][kam-remake]") {
    for (const char* name : {"outline", "grey", "metal", "game", "mini"}) {
        INFO("font " << name);
        const FntxFont f = loadReal(name);
        const FntxGlyph* upperA = f.findGlyph(U'A');
        const FntxGlyph* lowerA = f.findGlyph(U'a');
        REQUIRE(upperA != nullptr);
        REQUIRE(lowerA != nullptr);
        CHECK(measureText(f, FntxAtlasSet::All, "A A").width ==
              2 * upperA->width + f.charSpacing + f.wordSpacing);
        CHECK(measureText(f, FntxAtlasSet::All, "Aa").width == upperA->width + lowerA->width + f.charSpacing);
        CHECK(measureText(f, FntxAtlasSet::All, "A|A|A").height == 3 * (f.baseHeight + 5));
    }
}

TEST_CASE("KaM Remake outline font: Polish letters are in atlas 0, a foreign character is not",
          "[ui][text][kam-remake]") {
    const FntxFont f = loadReal("outline", FntxAtlasSet::FirstOnly);
    const auto polish = layoutText(f, FntxAtlasSet::FirstOnly, "\xC4\x85\xC5\x82\xC5\xBC"); // Ä… Ĺ‚ ĹĽ
    REQUIRE(polish.glyphs.size() == 3);
    for (const auto& placed : polish.glyphs) {
        CHECK(placed.glyph->codePoint != 0);
    }

    // U+2603 is missing: with atlas 0 only it is an empty character of max(0, -2) = 0 advance.
    const auto foreign = layoutText(f, FntxAtlasSet::FirstOnly,
                                    "A\xE2\x98\x83"
                                    "A");
    REQUIRE(foreign.glyphs.size() == 2);
    const int advanceA = std::max(0, f.findGlyph(U'A')->width + f.charSpacing);
    CHECK(foreign.glyphs[1].x == advanceA);
}
