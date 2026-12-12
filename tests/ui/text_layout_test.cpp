// Text layout (ADR-0010 point 7, docs/research/kam-remake/gui-fonts.md sections 2-3). Synthetic font for the
// rules, the real outline font (needs KR_KAM_REMAKE_DIR) for the measured metrics.

#include <kr/ui/text_layout.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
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
using kr::ui::TextLayout;
using kr::ui::TextOptions;

namespace {

    FntxGlyph makeGlyph(char32_t code, std::uint16_t width) {
        FntxGlyph glyph;
        glyph.codePoint = static_cast<std::uint16_t>(code);
        glyph.width = width;
        glyph.height = 8;
        glyph.yOffset = 2;
        return glyph;
    }

    // Line height 15; advances: a 6, b 8, replacement glyph 7, space 4 (all including charSpacing 1).
    FntxFont syntheticFont() {
        FntxFont font;
        font.baseHeight = 10;
        font.wordSpacing = 4;
        font.charSpacing = 1;
        font.lineSpacing = 5;
        font.glyphs = {makeGlyph(0, 6), makeGlyph(U'a', 5), makeGlyph(U'b', 7)};
        return font;
    }

    TextOptions wrapped(int width) {
        TextOptions options;
        options.boxWidth = width;
        options.wrap = true;
        return options;
    }

}

TEST_CASE("line width excludes the trailing charSpacing and a space advances by wordSpacing", "[ui][text]") {
    const FntxFont font = syntheticFont();
    CHECK(measureText(font, FntxAtlasSet::All, "ab").width == 13);
    CHECK(measureText(font, FntxAtlasSet::All, "a b").width == 17);
    CHECK(measureText(font, FntxAtlasSet::All, "ab").height == 15);
    CHECK(measureText(font, FntxAtlasSet::All, "").height == 0);
}

TEST_CASE("a missing character is glyph 0 with all atlases and an empty advance with the first only",
          "[ui][text]") {
    const FntxFont font = syntheticFont();
    const TextLayout all = layoutText(font, FntxAtlasSet::All, "z");
    REQUIRE(all.glyphs.size() == 1);
    CHECK(all.glyphs[0].glyph->codePoint == 0);
    CHECK(all.width == 6);

    const TextLayout first = layoutText(font, FntxAtlasSet::FirstOnly, "za");
    REQUIRE(first.glyphs.size() == 1);
    CHECK(first.glyphs[0].x == 1);
    CHECK(first.width == 6);
}

TEST_CASE("colour tags take no width and '|' starts a new line", "[ui][text]") {
    const FntxFont font = syntheticFont();
    const TextLayout layout = layoutText(font, FntxAtlasSet::All, "[$0000FF]a[]b|a");
    REQUIRE(layout.glyphs.size() == 3);
    CHECK(layout.glyphs[0].color == 0xFF0000FFU);
    CHECK(layout.glyphs[1].color == kr::ui::kWhite);
    CHECK(layout.glyphs[1].x == 6);
    REQUIRE(layout.lines.size() == 2);
    CHECK(layout.lines[0].width == 13);
    CHECK(layout.lines[1].y == 15);
    CHECK(layout.glyphs[2].y == 17);
}

TEST_CASE("alignment is per line with truncating division", "[ui][text]") {
    const FntxFont font = syntheticFont();
    TextOptions options;
    options.boxWidth = 40;
    options.align = TextAlign::Center;
    TextLayout layout = layoutText(font, FntxAtlasSet::All, "ab|a", options);
    CHECK(layout.lines[0].x == 13); // (40 - 13) / 2
    CHECK(layout.lines[1].x == 17); // (40 - 5) / 2
    CHECK(layout.glyphs[0].x == 13);

    options.align = TextAlign::Right;
    layout = layoutText(font, FntxAtlasSet::All, "ab", options);
    CHECK(layout.lines[0].x == 27);

    options.boxWidth = 0;
    options.align = TextAlign::Center;
    CHECK(layoutText(font, FntxAtlasSet::All, "ab", options).lines[0].x == -6); // Delphi `div` rounds to zero
}

TEST_CASE("wrapping breaks at the last space and carries the colour to the next line", "[ui][text]") {
    const FntxFont font = syntheticFont();
    const TextLayout layout = layoutText(font, FntxAtlasSet::All, "[$0000FF]aa bb", wrapped(20));
    REQUIRE(layout.lines.size() == 2);
    CHECK(layout.lines[0].glyphCount == 2);
    CHECK(layout.lines[1].glyphCount == 2);
    CHECK(layout.lines[1].y == 15);
    CHECK(layout.glyphs[2].x == 0);
    CHECK(layout.glyphs[2].color == 0xFF0000FFU);
}

TEST_CASE("wrapping breaks inside a word that has no space", "[ui][text]") {
    const FntxFont font = syntheticFont();
    const TextLayout layout = layoutText(font, FntxAtlasSet::All, "aaaa", wrapped(14));
    REQUIRE(layout.lines.size() == 2);
    CHECK(layout.lines[0].glyphCount == 2);
    CHECK(layout.lines[1].glyphCount == 2);
}

TEST_CASE("KaM Remake outline font line widths", "[ui][text][kam-remake]") {
    const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
    if (dir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR not set");
    }
    auto result = kr::data::readFntx(std::filesystem::path(dir) / "data" / "gfx" / "fonts" / "outline.fntx");
    REQUIRE(result.ok());
    const FntxFont font = std::move(result.font);

    // charSpacing -2, wordSpacing 6, 'A' is 15 wide, 'a' 10 wide, line height 14 + 5.
    CHECK(measureText(font, FntxAtlasSet::All, "A").width == 15);
    CHECK(measureText(font, FntxAtlasSet::All, "Aa").width == 23);
    CHECK(measureText(font, FntxAtlasSet::All, "A A").width == 34);
    CHECK(measureText(font, FntxAtlasSet::All, "A|Aa").height == 38);
}

TEST_CASE("every line loses the last charSpacing and a tab that ends the text loses its advance",
          "[ui][text]") {
    const FntxFont font = syntheticFont();
    CHECK(measureText(font, FntxAtlasSet::All, "a ").width == 9);    // 6 + 4 - 1
    CHECK(measureText(font, FntxAtlasSet::All, "a\t").width == 5);   // 6 + 24 - 1 - 24
    CHECK(measureText(font, FntxAtlasSet::All, "a\tb").width == 37); // the tab inside the text stays
}

TEST_CASE("a space that sticks out past the wrap width breaks the line at that blank", "[ui][text]") {
    const FntxFont font = syntheticFont();

    const TextLayout twoSpaces = layoutText(font, FntxAtlasSet::All, "b  b", wrapped(10));
    REQUIRE(twoSpaces.lines.size() == 3);
    CHECK(twoSpaces.lines[0].glyphCount == 1);
    CHECK(twoSpaces.lines[1].glyphCount == 0);
    CHECK(twoSpaces.lines[2].glyphCount == 1);

    CHECK(layoutText(font, FntxAtlasSet::All, "aa ", wrapped(14)).lines.size() == 2);
}

TEST_CASE("shown markup draws the tags, a colour from the character after it and a reset from its bracket",
          "[ui][text]") {
    const FntxFont font = syntheticFont();
    TextOptions options;
    options.markup = kr::ui::MarkupMode::Show;
    const TextLayout layout = layoutText(font, FntxAtlasSet::All, "a[$0000FF]b[]a", options);
    // 'a', 9 tag characters, 'b', 2 tag characters, 'a'; the missing '[', '$', digits and ']' are glyph 0.
    REQUIRE(layout.glyphs.size() == 14);
    CHECK(layout.glyphs[0].color == kr::ui::kWhite);
    CHECK(layout.glyphs[9].color == kr::ui::kWhite);
    CHECK(layout.glyphs[10].color == 0xFF0000FFU);
    CHECK(layout.glyphs[11].color == kr::ui::kWhite);
    CHECK(layout.glyphs[13].color == kr::ui::kWhite);
}

TEST_CASE("ignored markup is plain text without colour", "[ui][text]") {
    const FntxFont font = syntheticFont();
    TextOptions options;
    options.markup = kr::ui::MarkupMode::Ignore;
    const TextLayout layout = layoutText(font, FntxAtlasSet::All, "[$0000FF]a", options);
    REQUIRE(layout.glyphs.size() == 10);
    CHECK(layout.glyphs[9].color == kr::ui::kWhite);
    CHECK(layout.width == 9 * 7 + 5);
}

TEST_CASE("a wrapped line is indented by three word spacings, one after a break is not", "[ui][text]") {
    const FntxFont font = syntheticFont();
    TextOptions options = wrapped(40);
    options.indentAfterWrap = true;
    // "aaaaaa" is 36 wide; the second "aa" wraps at the space and starts at x = 12.
    const TextLayout layout = layoutText(font, FntxAtlasSet::All, "aaaaaa aa|aaaa", options);
    REQUIRE(layout.lines.size() == 3);
    CHECK(layout.glyphs[layout.lines[0].firstGlyph].x == 0);
    CHECK(layout.glyphs[layout.lines[1].firstGlyph].x == 12);
    CHECK(layout.glyphs[layout.lines[2].firstGlyph].x == 0);
}

TEST_CASE("the wrap width counts the indent", "[ui][text]") {
    const FntxFont font = syntheticFont();
    TextOptions options = wrapped(30);
    options.indentAfterWrap = true;
    // Line 2 starts at 12, so 'aaa' (18) fits to 30 and a fourth 'a' (+6) does not.
    const TextLayout layout = layoutText(font, FntxAtlasSet::All, "aaaaa aaaa", options);
    REQUIRE(layout.lines.size() == 3);
}
