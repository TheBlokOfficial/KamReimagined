// Real KaM Remake fonts. Runs only when KR_KAM_REMAKE_DIR points at a KaM Remake installation
// (e.g. KR_KAM_REMAKE_DIR="D:\Games\KaM Remake"); otherwise the test is skipped.

#include <kr/data/fntx_file.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <string_view>

namespace fs = std::filesystem;

using kr::data::FntxAtlasSet;
using kr::data::FntxFont;
using kr::data::FntxGlyph;
using kr::data::readFntx;

TEST_CASE("KaM Remake UI fonts parse and every glyph rectangle matches its width",
          "[data][fntx][kam-remake]") {
    const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
    if (dir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR not set");
    }

    for (const char* name : {"outline", "grey", "metal", "game", "mini"}) {
        INFO("font " << name);
        const auto result =
            readFntx(fs::path(dir) / "data" / "gfx" / "fonts" / (std::string(name) + ".fntx"));
        REQUIRE(result.ok());
        const FntxFont& font = result.font;
        REQUIRE_FALSE(font.atlases.empty());
        REQUIRE_FALSE(font.glyphs.empty());
        CHECK(font.fallbackGlyph() != nullptr);
        for (const auto& atlas : font.atlases) {
            REQUIRE(atlas.size() == std::size_t{font.atlasWidth} * font.atlasHeight * 4);
        }
        // Letters of the default language (Polish) must be drawable; the space has no glyph, its advance is
        // wordSpacing.
        for (const char32_t c : std::u32string_view(U"ąćęłńóśźżĄĆĘŁŃÓŚŹŻAaz")) {
            INFO("code point " << static_cast<std::uint32_t>(c));
            CHECK(font.findGlyph(c) != nullptr);
        }
        for (const FntxGlyph& glyph : font.glyphs) {
            INFO("code point " << glyph.codePoint);
            CHECK(glyph.atlasWidth == glyph.width);
        }
    }
}

TEST_CASE("KaM Remake outline font in FirstOnly mode keeps one atlas with the Polish letters",
          "[data][fntx][kam-remake]") {
    const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
    if (dir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR not set");
    }

    const auto result =
        readFntx(fs::path(dir) / "data" / "gfx" / "fonts" / "outline.fntx", FntxAtlasSet::FirstOnly);
    REQUIRE(result.ok());
    CHECK(result.font.atlases.size() == 1);
    for (const char32_t c : std::u32string_view(U"ąćęłńóśźżĄĆĘŁŃÓŚŹŻAaz")) {
        INFO("code point " << static_cast<std::uint32_t>(c));
        const FntxGlyph* glyph = result.font.findGlyph(c);
        REQUIRE(glyph != nullptr);
        CHECK(glyph->atlasIndex == 0);
    }
}

TEST_CASE("KaM Remake UI fonts in FirstOnly mode have the Polish letters of our own texts",
          "[data][fntx][kam-remake]") {
    const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
    if (dir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR not set");
    }

    for (const char* name : {"outline", "grey", "metal", "game", "mini", "antiqua"}) {
        const auto result = readFntx(fs::path(dir) / "data" / "gfx" / "fonts" / (std::string(name) + ".fntx"),
                                     FntxAtlasSet::FirstOnly);
        REQUIRE(result.ok());
        for (const char32_t c : std::u32string_view(U"ąćęłńóśźżĄĆĘŁŃÓŚŹŻ()")) {
            INFO(name << " code point " << static_cast<std::uint32_t>(c));
            CHECK(result.font.findGlyph(c) != nullptr);
        }
    }
}
