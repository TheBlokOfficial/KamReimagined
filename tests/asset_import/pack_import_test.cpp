#include <kr/asset_import/pack_import.hpp>
#include <kr/data/fntx_file.hpp>
#include <kr/data/house_dat.hpp>
#include <kr/data/json.hpp>
#include <kr/data/kam_tiles.hpp>
#include <kr/data/libx_file.hpp>
#include <kr/data/locales_json.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/own_texts.hpp>
#include <kr/data/pack_file.hpp>
#include <kr/data/palette.hpp>
#include <kr/data/rxx_file.hpp>
#include <kr/data/sound_bank.hpp>
#include <kr/data/unit_dat.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <random>
#include <string>
#include <tuple>
#include <vector>

namespace fs = std::filesystem;
using kr::asset_import::EmittedItem;
using kr::asset_import::Provenance;

namespace {

    const char* kamDir() {
        return std::getenv("KR_KAM_REMAKE_DIR");
    }

    std::string tableWith(const std::string& rules) {
        return R"({"format": 1, "rules": [)" + rules + "]}";
    }

    const std::string kHousesRule =
        R"({"source": "Houses_a.rxx", "provenance": "original", "basis": "checked",
            "ranges": [{"from": 5, "to": 7, "provenance": "remake"}]})";

    // An empty directory under the system temp dir, removed on destruction. The name carries a random suffix
    // because test runs from several checkouts share one temp dir and would otherwise clobber each other.
    struct FreshDir {
        fs::path path;

        explicit FreshDir(const std::string& name) {
            std::random_device random;
            path = fs::temp_directory_path() /
                   (name + "_" + std::to_string(random()) + std::to_string(random()));
            std::error_code ignored;
            fs::remove_all(path, ignored);
        }

        FreshDir(const FreshDir&) = delete;
        FreshDir& operator=(const FreshDir&) = delete;

        ~FreshDir() {
            std::error_code ignored;
            fs::remove_all(path, ignored);
        }
    };

}

TEST_CASE("a bad provenance table is refused", "[asset_import][packs]") {
    REQUIRE(kr::asset_import::parseProvenanceTable(tableWith(kHousesRule)).ok());
    SECTION("format other than 1") {
        CHECK_FALSE(kr::asset_import::parseProvenanceTable(R"({"format": 2, "rules": []})").ok());
    }
    SECTION("unknown class") {
        CHECK_FALSE(
            kr::asset_import::parseProvenanceTable(tableWith(R"({"source": "a", "provenance": "mine"})"))
                .ok());
    }
    SECTION("overlapping ranges") {
        const auto result = kr::asset_import::parseProvenanceTable(tableWith(
            R"({"source": "a", "provenance": "remake", "ranges": [
                {"from": 1, "to": 10, "provenance": "ours"}, {"from": 10, "to": 12, "provenance": "ours"}]})"));
        CHECK_FALSE(result.ok());
    }
    SECTION("original without a basis") {
        CHECK_FALSE(
            kr::asset_import::parseProvenanceTable(tableWith(R"({"source": "a", "provenance": "original"})"))
                .ok());
    }
    SECTION("two rules for one source") {
        CHECK_FALSE(kr::asset_import::parseProvenanceTable(tableWith(kHousesRule + "," + kHousesRule)).ok());
    }
}

TEST_CASE("the manifest classifies items by their rules", "[asset_import][packs]") {
    const auto table = kr::asset_import::parseProvenanceTable(tableWith(kHousesRule));
    REQUIRE(table.ok());

    SECTION("a range override wins and an absent id splits a row") {
        const std::vector<EmittedItem> items{
            {"sprites/houses.krpk", "sprites", "Houses_a.rxx", {1, 2, 4, 5, 6, 7, 8}}};
        const auto manifest = kr::asset_import::classifyItems(table.rules, items);
        INFO(manifest.error);
        REQUIRE(manifest.ok());
        REQUIRE(manifest.rows.size() == 4);
        CHECK((manifest.rows[0].from == 1u && manifest.rows[0].to == 2u));
        CHECK(manifest.rows[0].provenance == Provenance::Original);
        CHECK((manifest.rows[1].from == 4u && manifest.rows[1].to == 4u));
        CHECK((manifest.rows[2].from == 5u && manifest.rows[2].to == 7u));
        CHECK(manifest.rows[2].provenance == Provenance::Remake);
        CHECK((manifest.rows[3].from == 8u && manifest.rows[3].to == 8u));
        CHECK(manifest.rows[3].provenance == Provenance::Original);
    }
    SECTION("a source without a rule") {
        const std::vector<EmittedItem> items{{"defines.krpk", "palette", "pal0.bbm", {}}};
        CHECK_FALSE(kr::asset_import::classifyItems(table.rules, items).ok());
    }
    SECTION("a range that matches no present id") {
        const std::vector<EmittedItem> items{{"sprites/houses.krpk", "sprites", "Houses_a.rxx", {1, 2, 8}}};
        CHECK_FALSE(kr::asset_import::classifyItems(table.rules, items).ok());
    }
}

TEST_CASE("two imports give byte-identical packs and manifest", "[asset_import][packs][kam][slow]") {
    if (kamDir() == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const FreshDir firstDir("kr_pack_import_a");
    const FreshDir secondDir("kr_pack_import_b");
    const fs::path& first = firstDir.path;
    const fs::path& second = secondDir.path;
    REQUIRE(kr::asset_import::importPacks(kamDir(), KR_ASSETS_DIR, first).empty());
    REQUIRE(kr::asset_import::importPacks(kamDir(), KR_ASSETS_DIR, second).empty());
    for (const char* name :
         {"defines.krpk", "fonts.krpk", "sounds.krpk", "texts/locales.json", "texts/game_texts.eng.json",
          "speech/eng/militia/attack0.wav", "speech/pol/militia/attack0.wav", "music/01 - Spirit.mp2",
          "sounds/Misc/Victory.wav", "sounds/Chat/ChatOpen.wav", "manifest.json"}) {
        INFO(name);
        const auto a = kr::data::readTextFile(first / name);
        const auto b = kr::data::readTextFile(second / name);
        REQUIRE(a.has_value());
        CHECK(a == b);
    }
}

TEST_CASE("the palette read from the pack equals the one read from the install",
          "[asset_import][packs][kam][slow]") {
    if (kamDir() == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const FreshDir freshPalette("kr_pack_import_palette");
    const fs::path& dir = freshPalette.path;
    REQUIRE(kr::asset_import::importPacks(kamDir(), KR_ASSETS_DIR, dir).empty());
    const auto pack = kr::data::readPack(dir / "defines.krpk");
    INFO(pack.message);
    REQUIRE(pack.ok());
    const auto fromPack = kr::data::readPackValue<kr::data::Palette>(pack.pack, "palette");
    REQUIRE(fromPack.ok());
    const auto fromInstall = kr::data::readPalette(fs::path(kamDir()) / "data" / "gfx" / "pal0.bbm");
    REQUIRE(fromInstall.ok());
    CHECK(fromPack.value == fromInstall.colors);
}

TEST_CASE("the define payloads read from the pack equal the ones read from the install",
          "[asset_import][packs][kam][slow]") {
    if (kamDir() == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const FreshDir freshDefines("kr_pack_import_defines");
    const fs::path& dir = freshDefines.path;
    REQUIRE(kr::asset_import::importPacks(kamDir(), KR_ASSETS_DIR, dir).empty());
    const auto pack = kr::data::readPack(dir / "defines.krpk");
    INFO(pack.message);
    REQUIRE(pack.ok());
    const fs::path defines = fs::path(kamDir()) / "data" / "defines";

    const auto mapElements = kr::data::readPackValue<kr::data::MapElements>(pack.pack, "mapelem");
    REQUIRE(mapElements.ok());
    const auto mapElementsInstall = kr::data::readMapElements(defines / "mapelem.dat");
    REQUIRE(mapElementsInstall.ok());
    CHECK(mapElements.value == mapElementsInstall.elements);

    const auto houses = kr::data::readPackValue<kr::data::HouseDatFile>(pack.pack, "houses");
    REQUIRE(houses.ok());
    const auto housesInstall = kr::data::readHouseDat(defines / "houses.dat");
    REQUIRE(housesInstall.ok());
    CHECK(houses.value == housesInstall.file);

    const auto units = kr::data::readPackValue<kr::data::UnitDatFile>(pack.pack, "units");
    REQUIRE(units.ok());
    const auto unitsInstall = kr::data::readUnitDat(defines / "unit.dat");
    REQUIRE(unitsInstall.ok());
    CHECK(units.value == unitsInstall.file);

    const auto kinds = kr::data::readTerrainKinds(fs::path(KR_ASSETS_DIR) / "terrain" / "terrain_kinds.json");
    REQUIRE(kinds.ok());
    const auto tiles = kr::data::readPackValue<std::vector<kr::data::TileDefinition>>(pack.pack, "tiles");
    REQUIRE(tiles.ok());
    const auto tilesInstall = kr::data::readKamTiles(defines / "tiles.json", kinds.table);
    REQUIRE(tilesInstall.ok());
    CHECK(tiles.value == tilesInstall.tiles);
}

TEST_CASE("the texts and fonts read from the packs equal the ones read from the install",
          "[asset_import][packs][kam][slow]") {
    if (kamDir() == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const FreshDir freshTexts("kr_pack_import_texts");
    const fs::path& dir = freshTexts.path;
    REQUIRE(kr::asset_import::importPacks(kamDir(), KR_ASSETS_DIR, dir).empty());
    const fs::path data = fs::path(kamDir()) / "data";

    const auto locales = kr::data::readLocales(data / "locales.txt");
    REQUIRE(locales.ok());
    const auto localesPack = kr::data::readLocalesJson(dir / "texts" / "locales.json");
    INFO(localesPack.error.toString());
    REQUIRE(localesPack.ok());
    REQUIRE(localesPack.list.locales.size() == locales.list.locales.size());
    for (std::size_t i = 0; i < locales.list.locales.size(); ++i) {
        const auto& a = localesPack.list.locales[i];
        const auto& b = locales.list.locales[i];
        CHECK(std::tie(a.code, a.title, a.codepage, a.needsFullFonts, a.flagSpriteId, a.fallbackCode,
                       a.translatorCredit) == std::tie(b.code, b.title, b.codepage, b.needsFullFonts,
                                                       b.flagSpriteId, b.fallbackCode, b.translatorCredit));
        const auto libx = kr::data::readLibx(data / "text" / ("text." + b.code + ".libx"));
        const auto texts =
            kr::data::readOwnTexts(dir / "texts" / ("game_texts." + b.code + ".json"), {b.code}, 0);
        INFO(b.code);
        if (!libx.ok()) {
            CHECK_FALSE(texts.ok());
            continue;
        }
        REQUIRE(texts.ok());
        for (std::uint32_t id = 0; id <= kr::data::TextLibrary::kMaxId; ++id) {
            const std::string* expected = libx.library.find(id);
            const std::string* actual = texts.libraries[0].find(id);
            REQUIRE((expected == nullptr) == (actual == nullptr));
            if (expected != nullptr) {
                REQUIRE(*expected == *actual);
            }
        }
    }

    const auto fonts = kr::data::readPack(dir / "fonts.krpk");
    REQUIRE(fonts.ok());
    for (const char* name : {"outline", "grey", "metal", "game", "mini", "antiqua", "arial"}) {
        for (const auto set : {kr::data::FntxAtlasSet::All, kr::data::FntxAtlasSet::FirstOnly}) {
            INFO(name);
            const auto fromPack = kr::data::readFontFromPack(fonts.pack, name, set);
            INFO(fromPack.message);
            REQUIRE(fromPack.ok());
            const auto fromInstall =
                kr::data::readFntx(data / "gfx" / "fonts" / (std::string(name) + ".fntx"), set);
            REQUIRE(fromInstall.ok());
            CHECK(fromPack.value == fromInstall.font);
        }
    }
}

TEST_CASE("the sprite packs read equal the archives read from the install",
          "[asset_import][packs][kam][slow]") {
    if (kamDir() == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const FreshDir freshSprites("kr_pack_import_sprites");
    const fs::path& dir = freshSprites.path;
    REQUIRE(kr::asset_import::importPacks(kamDir(), KR_ASSETS_DIR, dir).empty());
    struct Source {
        const char* pack;
        const char* rxx;
        kr::data::RxxLayout layout;
    };
    const Source sources[] = {{"tileset", "Tileset", kr::data::RxxLayout::Standard},
                              {"trees", "Trees_a", kr::data::RxxLayout::Standard},
                              {"units", "Units_a", kr::data::RxxLayout::WithBodyBounds},
                              {"houses", "Houses_a", kr::data::RxxLayout::Standard},
                              {"gui", "GUI_a", kr::data::RxxLayout::Standard},
                              {"guimain", "GUIMain", kr::data::RxxLayout::Standard}};
    for (const Source& source : sources) {
        INFO(source.pack);
        const auto fromPack =
            kr::data::readSpritePack(dir / "sprites" / (std::string(source.pack) + ".krpk"));
        INFO(fromPack.message);
        REQUIRE(fromPack.ok());
        const auto fromInstall = kr::data::readRxx(
            fs::path(kamDir()) / "data" / "Sprites" / (std::string(source.rxx) + ".rxx"), source.layout);
        REQUIRE(fromInstall.ok());
        CHECK(fromPack.value == fromInstall.file.sprites);
    }
}

TEST_CASE("the sound bank read from the pack equals the one read from the install, props rates included",
          "[asset_import][packs][kam][slow]") {
    if (kamDir() == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const FreshDir freshSounds("kr_pack_import_sounds");
    const fs::path& dir = freshSounds.path;
    REQUIRE(kr::asset_import::importPacks(kamDir(), KR_ASSETS_DIR, dir).empty());
    const auto fromPack = kr::data::readSoundPack(dir / "sounds.krpk");
    INFO(fromPack.message);
    REQUIRE(fromPack.ok());
    const auto fromInstall = kr::data::readSoundBank(fs::path(kamDir()) / "data" / "sfx" / "sounds.dat");
    REQUIRE(fromInstall.bank);
    CHECK(fromPack.value.clips == fromInstall.bank->clips);
}