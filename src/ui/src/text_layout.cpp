#include <kr/ui/text_layout.hpp>

#include <algorithm>

namespace kr::ui {

    namespace {

        using data::FntxAtlasSet;
        using data::FntxFont;
        using data::FntxGlyph;

        constexpr std::size_t kNone = static_cast<std::size_t>(-1);

        enum class Kind : std::uint8_t { Glyph, Space, Tab, LineEnd };

        // One character of the text after tag parsing. Colour tags are gone; their colour sits on the
        // characters that follow, which is how it survives a line break.
        struct Item {
            std::string_view bytes;
            Kind kind = Kind::Glyph;
            const FntxGlyph* glyph = nullptr; // nullptr: nothing to draw
            int advance = 0;                  // Glyph and Space; a Tab depends on the position
            std::uint32_t color = kWhite;

            [[nodiscard]] bool breakable() const noexcept { return kind == Kind::Space || kind == Kind::Tab; }
        };

        struct Range {
            std::size_t begin;
            std::size_t end;
            int indent = 0; // pixels before the first character: a line made by a wrap, with indentAfterWrap
        };

        // Next code point of UTF-8 `text` at `pos`; malformed input gives U+FFFD (a missing glyph).
        char32_t decodeUtf8(std::string_view text, std::size_t& pos) {
            const auto byte = static_cast<unsigned char>(text[pos++]);
            int extra = 0;
            char32_t cp = byte;
            if (byte >= 0xF0 && byte < 0xF8) {
                extra = 3;
                cp = byte & 0x07U;
            } else if (byte >= 0xE0) {
                extra = byte < 0xF0 ? 2 : -1;
                cp = byte & 0x0FU;
            } else if (byte >= 0xC0) {
                extra = 1;
                cp = byte & 0x1FU;
            } else if (byte >= 0x80) {
                extra = -1;
            }
            if (extra < 0) {
                return U'�';
            }
            for (int i = 0; i < extra; ++i) {
                if (pos >= text.size() || (static_cast<unsigned char>(text[pos]) & 0xC0U) != 0x80U) {
                    return U'�';
                }
                cp = (cp << 6U) | (static_cast<unsigned char>(text[pos++]) & 0x3FU);
            }
            return cp;
        }

        int hexDigit(char c) {
            if (c >= '0' && c <= '9') {
                return c - '0';
            }
            if (c >= 'a' && c <= 'f') {
                return c - 'a' + 10;
            }
            if (c >= 'A' && c <= 'F') {
                return c - 'A' + 10;
            }
            return -1;
        }

        // Length of a colour tag at the start of `rest` (sets `color`), or 0 when it is not one.
        std::size_t parseColorTag(std::string_view rest, std::uint32_t defaultColor, std::uint32_t& color) {
            if (rest.starts_with("[]")) {
                color = defaultColor;
                return 2;
            }
            if (rest.size() < 9 || !rest.starts_with("[$") || rest[8] != ']') {
                return 0;
            }
            std::uint32_t value = 0;
            for (std::size_t i = 2; i < 8; ++i) {
                const int digit = hexDigit(rest[i]);
                if (digit < 0) {
                    return 0;
                }
                value = (value << 4U) | static_cast<std::uint32_t>(digit);
            }
            color = 0xFF000000U | value;
            return 9;
        }

        std::vector<Item> parseItems(const FntxFont& font, FntxAtlasSet atlasSet, std::string_view text,
                                     std::uint32_t defaultColor, MarkupMode markup) {
            const int charSpacing = font.charSpacing;
            std::vector<Item> items;
            items.reserve(text.size());
            std::uint32_t color = defaultColor;
            const auto push = [&](char32_t cp, std::string_view bytes) {
                Item item;
                item.bytes = bytes;
                item.color = color;
                if (cp == U'|' || cp == U'\n') {
                    item.kind = Kind::LineEnd;
                } else if (cp == U'\r') {
                    return;
                } else if (cp == U'\t') {
                    item.kind = Kind::Tab;
                } else if (cp == U' ') {
                    item.kind = Kind::Space;
                    item.advance = font.wordSpacing;
                } else {
                    item.glyph = font.findGlyph(cp);
                    if (item.glyph == nullptr && atlasSet == FntxAtlasSet::All) {
                        item.glyph = font.fallbackGlyph();
                    }
                    item.advance =
                        std::max(0, (item.glyph != nullptr ? int{item.glyph->width} : 0) + charSpacing);
                }
                items.push_back(item);
            };
            std::size_t pos = 0;
            while (pos < text.size()) {
                if (text[pos] == '[' && markup != MarkupMode::Ignore) {
                    std::uint32_t tagColor = color;
                    if (const std::size_t tag = parseColorTag(text.substr(pos), defaultColor, tagColor);
                        tag > 0) {
                        if (markup == MarkupMode::Apply) {
                            color = tagColor;
                        } else {
                            // A visible reset tag previews the default colour at its opening bracket.
                            if (tag == 2) {
                                color = tagColor;
                            }
                            for (std::size_t i = 0; i < tag; ++i) {
                                push(static_cast<char32_t>(text[pos + i]), text.substr(pos + i, 1));
                            }
                            color = tagColor;
                        }
                        pos += tag;
                        continue;
                    }
                }
                const std::size_t begin = pos;
                const char32_t cp = decodeUtf8(text, pos);
                push(cp, text.substr(begin, pos - begin));
            }
            return items;
        }

        int advanceAt(const Item& item, int x) {
            return item.kind == Kind::Tab ? (x / kTabWidth + 1) * kTabWidth - x : item.advance;
        }

        // Splits at line ends and, when `wrapWidth > 0`, where a line would overflow it: at the last space or
        // tab (which is dropped), else before the character that does not fit. Like KaM Remake the overflow
        // test counts every character's charSpacing and tabs (KM_ResFonts.pas WordWrap), and it runs after
        // every character: a space or tab that itself sticks out breaks the line at that blank.
        std::vector<Range> splitLines(const std::vector<Item>& items, int wrapWidth, int indent) {
            std::vector<Range> lines;
            std::size_t begin = 0;
            std::size_t breakAt = kNone;
            int lineIndent = 0;
            int x = 0;
            for (std::size_t i = 0; i < items.size(); ++i) {
                const Item& item = items[i];
                if (item.kind == Kind::LineEnd) {
                    lines.push_back({begin, i, lineIndent});
                    begin = i + 1;
                    breakAt = kNone;
                    lineIndent = 0;
                    x = 0;
                    continue;
                }
                int advance = advanceAt(item, x);
                if (item.breakable() && wrapWidth > 0 && x + advance > wrapWidth) {
                    lines.push_back({begin, i, lineIndent});
                    begin = i + 1;
                    breakAt = kNone;
                    lineIndent = indent;
                    x = indent;
                    continue;
                }
                while (wrapWidth > 0 && !item.breakable() && x + advance > wrapWidth) {
                    std::size_t next = i;
                    if (breakAt != kNone) {
                        lines.push_back({begin, breakAt, lineIndent});
                        next = breakAt + 1;
                    } else if (i > begin) {
                        lines.push_back({begin, i, lineIndent});
                    } else {
                        break;
                    }
                    begin = next;
                    breakAt = kNone;
                    lineIndent = indent;
                    x = indent;
                    for (std::size_t j = begin; j < i; ++j) {
                        x += advanceAt(items[j], x);
                        if (items[j].breakable()) {
                            breakAt = j;
                        }
                    }
                    advance = advanceAt(item, x);
                }
                x += advance;
                if (item.breakable()) {
                    breakAt = i;
                }
            }
            if (!items.empty()) {
                lines.push_back({begin, items.size(), lineIndent});
            }
            return lines;
        }

    }

    TextLayout layoutText(const FntxFont& font, FntxAtlasSet atlasSet, std::string_view text,
                          const TextOptions& options) {
        const std::vector<Item> items =
            parseItems(font, atlasSet, text, options.defaultColor, options.markup);
        const int wrapWidth = options.wrap ? options.boxWidth : 0;
        const int lineHeight = font.lineHeight();

        TextLayout layout;
        for (const Range& range :
             splitLines(items, wrapWidth, options.indentAfterWrap ? 3 * font.wordSpacing : 0)) {
            TextLine line;
            line.firstGlyph = layout.glyphs.size();
            line.firstCaret = layout.carets.size();
            if (options.trackCarets && !layout.lines.empty()) {
                layout.plainText += '\n';
            }
            line.y = static_cast<int>(layout.lines.size()) * lineHeight;

            // Tab stops belong to the line, so its eventual alignment cannot change their spacing.
            int x = range.indent;
            int tabAdvance = 0; // advance of the last character, used only when it is a tab
            for (std::size_t i = range.begin; i < range.end; ++i) {
                const Item& item = items[i];
                if (options.trackCarets) {
                    layout.carets.push_back({layout.plainText.size(), x});
                    layout.plainText += item.bytes;
                }
                if (item.glyph != nullptr) {
                    layout.glyphs.push_back({item.glyph, x, line.y + item.glyph->yOffset, item.color});
                }
                tabAdvance = advanceAt(item, x);
                x += tabAdvance;
            }
            // Inter-character spacing needs a following character. A final tab has no column to align.
            const bool tailTab = range.end == items.size() && range.end > range.begin &&
                                 items[range.end - 1].kind == Kind::Tab;
            line.width = std::max(0, x - font.charSpacing - (tailTab ? tabAdvance : 0));
            line.glyphCount = layout.glyphs.size() - line.firstGlyph;

            if (options.align == TextAlign::Center) {
                line.x = (options.boxWidth - line.width) / 2;
            } else if (options.align == TextAlign::Right) {
                line.x = options.boxWidth - line.width;
            }
            for (std::size_t g = line.firstGlyph; g < layout.glyphs.size(); ++g) {
                layout.glyphs[g].x += line.x;
            }
            if (options.trackCarets) {
                layout.carets.push_back({layout.plainText.size(), line.width});
                for (std::size_t i = line.firstCaret; i < layout.carets.size(); ++i) {
                    layout.carets[i].x = std::min(layout.carets[i].x, line.width) + line.x;
                }
            }
            layout.width = std::max(layout.width, line.width);
            layout.lines.push_back(line);
        }
        layout.height = static_cast<int>(layout.lines.size()) * lineHeight;
        return layout;
    }

    TextSize measureText(const FntxFont& font, FntxAtlasSet atlasSet, std::string_view text,
                         const TextOptions& options) {
        const TextLayout layout = layoutText(font, atlasSet, text, options);
        return {layout.width, layout.height};
    }

}
