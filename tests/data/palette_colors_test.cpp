#include <kr/data/palette.hpp>
#include <kr/data/player_colors.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <vector>

namespace fs = std::filesystem;

using kr::data::PaletteError;
using kr::data::parsePalette;
using kr::data::parsePlayerColors;
using kr::data::Rgb8;

TEST_CASE("parsePalette reads 256 RGB triplets at byte 48", "[data][palette]") {
    std::vector<std::byte> bytes(kr::data::kPaletteOffset + kr::data::kPaletteBytes + 5, std::byte{0xAA});
    for (std::size_t i = 0; i < kr::data::kPaletteBytes; ++i) {
        bytes[kr::data::kPaletteOffset + i] = static_cast<std::byte>(i % 251);
    }
    const auto result = parsePalette(bytes);
    INFO(result.message);
    REQUIRE(result.ok());
    CHECK(result.colors[0] == Rgb8{0, 1, 2});
    CHECK(result.colors[1] == Rgb8{3, 4, 5});
    CHECK(result.colors[255] == Rgb8{765 % 251, 766 % 251, 767 % 251});

    bytes.resize(kr::data::kPaletteOffset + kr::data::kPaletteBytes);
    CHECK(parsePalette(bytes).ok());
    bytes.pop_back();
    CHECK(parsePalette(bytes).error == PaletteError::TooShort);
    CHECK(kr::data::readPalette("does/not/exist/pal0.bbm").error == PaletteError::CannotReadFile);
}

// Opt-in: runs only when KR_KAM_REMAKE_DIR points at a KaM Remake installation.
TEST_CASE("KaM Remake pal0.bbm parses", "[data][palette][kam-remake]") {
    const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
    if (dir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR not set");
    }
    const fs::path path = fs::path(dir) / "data" / "gfx" / "pal0.bbm";
    CHECK(fs::file_size(path) >= kr::data::kPaletteOffset + kr::data::kPaletteBytes);
    const auto result = kr::data::readPalette(path);
    INFO(result.message);
    REQUIRE(result.ok());
    bool varied = false;
    for (const Rgb8& color : result.colors) {
        varied = varied || color != result.colors[0];
    }
    CHECK(varied);
}

TEST_CASE("player_colors.json holds KaM Remake's 27 default colours", "[data][players]") {
    const auto read = kr::data::readPlayerColors(KR_PLAYERS_ASSETS_DIR "/player_colors.json");
    INFO(read.error.toString());
    REQUIRE(read.ok());
    REQUIRE(read.colors.size() == 27);
    CHECK(read.colors[0] == Rgb8{0xEB, 0x00, 0x00}); // $FF0000EB: red in the lowest byte
    CHECK(read.colors[1] == Rgb8{0xF8, 0x6C, 0x07}); // $FF076CF8
    CHECK(read.colors[26] == Rgb8{0x1B, 0x1B, 0x1B});
}

TEST_CASE("parsePlayerColors rejects malformed colours", "[data][players]") {
    const auto read = parsePlayerColors(R"({"colors": ["#0a1B2c"]})");
    REQUIRE(read.ok());
    CHECK(read.colors[0] == Rgb8{0x0A, 0x1B, 0x2C});

    CHECK_FALSE(parsePlayerColors(R"({"colors": []})").ok());
    CHECK_FALSE(parsePlayerColors(R"({"colors": ["0A1B2C"]})").ok());
    CHECK_FALSE(parsePlayerColors(R"({"colors": ["#0A1B2"]})").ok());
    CHECK_FALSE(parsePlayerColors(R"({"colors": ["#0A1B2C0"]})").ok());
    CHECK_FALSE(parsePlayerColors(R"({"colors": ["#0G1B2C"]})").ok());
    CHECK_FALSE(parsePlayerColors(R"({"colors": [16711680]})").ok());
    CHECK_FALSE(parsePlayerColors(R"({"colours": ["#000000"]})").ok());
    CHECK_FALSE(kr::data::readPlayerColors("does/not/exist/player_colors.json").ok());
}
