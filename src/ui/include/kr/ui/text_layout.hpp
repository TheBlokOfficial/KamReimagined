#pragma once

#include <kr/data/fntx_file.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace kr::ui {

    // Text layout in pixels, integers only (docs/research/kam-remake/gui-fonts.md sections 2-3,
    // ADR-0010 point 7). Pure functions: no GL, no state. The result refers to glyphs of the font it was laid
    // out with, so the font must outlive the layout.
    //
    // Text is UTF-8. '|' and '\n' end a line, '\t' advances to the next multiple of kTabWidth, a space
    // advances by the font's wordSpacing and has no glyph. "[$BBGGRR]" switches the colour from the next
    // character on and "[]" restores the default; tags take no width and the colour carries across line ends
    // and wraps.

    inline constexpr int kTabWidth = 30;

    // Colours are 0xAABBGGRR as in KaM Remake's TColor4; a colour tag always gives alpha 0xFF.
    inline constexpr std::uint32_t kWhite = 0xFFFFFFFFU;

    enum class TextAlign : std::uint8_t {
        Left,
        Center, // x = (boxWidth - lineWidth) / 2, truncating like Delphi `div`
        Right,
    };

    // How "[$BBGGRR]" and "[]" are treated. Apply removes the tags and colours the text after them. Show
    // draws the tags as characters and colours what follows a colour tag from the character after it, a
    // reset from its own "[" (an edit that shows the markup it holds). Ignore draws them as plain text with
    // no colour.
    enum class MarkupMode : std::uint8_t {
        Apply,
        Show,
        Ignore,
    };

    struct TextOptions {
        TextAlign align = TextAlign::Left;
        int boxWidth = 0;  // alignment reference; also the wrap width when `wrap` is set
        bool wrap = false; // break lines wider than boxWidth at spaces and tabs, else inside the word
        std::uint32_t defaultColor = kWhite;
        MarkupMode markup = MarkupMode::Apply;
        // Every line made by a wrap, not one after "|" or "\n", starts 3 word spacings in, and the wrap width
        // counts that indent.
        bool indentAfterWrap = false;
        // Read by the drawing, not by layoutText: only this many lines are drawn, 0 for all of them.
        int maxLines = 0;
        // Records the displayed text and per-character boundaries for selection.
        bool trackCarets = false;
    };

    // One glyph to draw: its atlas rectangle is `glyph->atlas*`, `x`/`y` are the top-left corner of the
    // bitmap relative to the layout origin (glyph->yOffset already applied).
    struct PlacedGlyph {
        const data::FntxGlyph* glyph = nullptr;
        int x = 0;
        int y = 0;
        std::uint32_t color = kWhite;
    };

    // A laid-out line. Its glyphs are TextLayout::glyphs[firstGlyph, firstGlyph + glyphCount); a line of only
    // spaces has none.
    struct TextLine {
        std::size_t firstGlyph = 0;
        std::size_t glyphCount = 0;
        int x = 0;     // left edge after alignment
        int y = 0;     // top of the text cell
        int width = 0; // advance width, without the trailing charSpacing
        std::size_t firstCaret = 0;
    };

    // A character boundary, including the start and end of each visual line.
    struct TextCaret {
        std::size_t byteOffset = 0; // into TextLayout::plainText
        int x = 0;                  // pixels after alignment
    };

    struct TextLayout {
        std::vector<PlacedGlyph> glyphs;
        // Filled only with trackCarets. Plain text separates visual lines with '\n'.
        std::string plainText;
        std::vector<TextCaret> carets;
        std::vector<TextLine> lines; // empty for empty text
        int width = 0;               // widest line
        int height = 0;              // lines.size() * font.lineHeight()
    };

    // `atlasSet` is the mode the font was read with. A character missing from the font is drawn as glyph 0
    // with FntxAtlasSet::All; with FirstOnly it is an empty character that only advances by
    // max(0, charSpacing), as in a KaM Remake locale that does not load the full fonts.
    [[nodiscard]] TextLayout layoutText(const data::FntxFont& font, data::FntxAtlasSet atlasSet,
                                        std::string_view text, const TextOptions& options = {});

    // Width and height of the text without wrapping, for sizing a box around it.
    struct TextSize {
        int width = 0;
        int height = 0;
    };
    [[nodiscard]] TextSize measureText(const data::FntxFont& font, data::FntxAtlasSet atlasSet,
                                       std::string_view text, const TextOptions& options = {});

}
