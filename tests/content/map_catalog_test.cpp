#include <kr/content/map_catalog.hpp>
#include <kr/data/map_file.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

    namespace fs = std::filesystem;

    void touch(const fs::path& file) {
        fs::create_directories(file.parent_path());
        std::ofstream(file) << "x";
    }

    // A KaM-format .map is two i32 sizes then the tiles; the header is all the catalogue reads.
    void writeMapHeader(const fs::path& file, std::int32_t sizeX, std::int32_t sizeY) {
        fs::create_directories(file.parent_path());
        std::ofstream out(file, std::ios::binary);
        out.write(reinterpret_cast<const char*>(&sizeX), sizeof sizeX);
        out.write(reinterpret_cast<const char*>(&sizeY), sizeof sizeY);
    }

    void addMap(const fs::path& root, const std::string& name, bool dat = true, bool map = true,
                const std::string& script = "!SET_MAX_PLAYER 4\n") {
        if (dat) {
            fs::create_directories(root / name);
            std::ofstream(root / name / (name + ".dat")) << script;
        }
        if (map) {
            writeMapHeader(root / name / (name + ".map"), 64, 96);
        }
        fs::create_directories(root / name);
    }

}

TEST_CASE("MapCatalog lists complete map folders sorted by name, skipping the rest", "[content][maps]") {
    const fs::path root = fs::temp_directory_path() / "kr_map_catalog_test";
    fs::remove_all(root);
    addMap(root, "beta");
    addMap(root, "Zeta");
    addMap(root, "Alpha");
    addMap(root, "no dat", false, true);
    addMap(root, "no map", true, false);
    touch(root / "stray.txt");

    const auto catalog = kr::content::MapCatalog::scan(root, {});

    REQUIRE(catalog.maps().size() == 3);
    CHECK(catalog.maps()[0].name == "Alpha");
    CHECK(catalog.maps()[1].name == "beta");
    CHECK(catalog.maps()[2].name == "Zeta");
    CHECK(catalog.maps()[0].mapPath == root / "Alpha" / "Alpha.map");
    fs::remove_all(root);
}

TEST_CASE("MapCatalog fills location count, fight mode and size, and skips unreadable folders",
          "[content][maps]") {
    const fs::path root = fs::temp_directory_path() / "kr_map_catalog_info_test";
    fs::remove_all(root);
    addMap(root, "build", true, true, "!SET_MAX_PLAYER 6\n!SET_MAX_PLAYER 2\n");
    addMap(root, "fight", true, true, "!SET_MAX_PLAYER 3\n!SET_TACTIC\n");
    addMap(root, "bad dat", true, true, "");
    fs::create_directories(root / "bad map");
    touch(root / "bad map" / "bad map.dat");
    touch(root / "bad map" / "bad map.map"); // 1 byte: the header is truncated

    const auto catalog = kr::content::MapCatalog::scan(root, {});

    REQUIRE(catalog.maps().size() == 2);
    CHECK(catalog.maps()[0].name == "build");
    CHECK(catalog.maps()[0].locCount == 6);
    CHECK_FALSE(catalog.maps()[0].fightMode);
    CHECK(catalog.maps()[0].sizeX == 64);
    CHECK(catalog.maps()[0].sizeY == 96);
    CHECK(catalog.maps()[1].locCount == 3);
    CHECK(catalog.maps()[1].fightMode);
    fs::remove_all(root);
}

TEST_CASE("MapCatalog bounds a location count no map can have", "[content][maps]") {
    const fs::path root = fs::temp_directory_path() / "kr_map_catalog_players_test";
    fs::remove_all(root);
    addMap(root, "huge", true, true, "!SET_MAX_PLAYER 2000000000\n");
    addMap(root, "negative", true, true, "!SET_MAX_PLAYER -5\n");

    const auto catalog = kr::content::MapCatalog::scan(root, {});

    REQUIRE(catalog.maps().size() == 2);
    CHECK(catalog.maps()[0].locCount == 27);
    CHECK(catalog.maps()[0].locations.locations.size() == 27);
    CHECK(catalog.maps()[1].locCount == 0);
    fs::remove_all(root);
}

TEST_CASE("readMapSize matches the full readMap dimensions on a real map", "[content][maps]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const fs::path path = fs::path(kamDir) / "Maps" / "A Farmers Wish" / "A Farmers Wish.map";
    const auto full = kr::data::readMap(path);
    const auto header = kr::data::readMapSize(path);
    REQUIRE(full.ok());
    REQUIRE(header.ok());
    CHECK(header.file.verticesX == full.file.verticesX);
    CHECK(header.file.verticesY == full.file.verticesY);
    CHECK(header.file.tiles.empty());
}

TEST_CASE("MapCatalog resolves LIBX descriptions along the language chain", "[content][maps]") {
    const fs::path root = fs::temp_directory_path() / "kr_map_catalog_texts_test";
    fs::remove_all(root);
    addMap(root, "m");
    addMap(root, "literal");
    addMap(root, "bare");
    std::ofstream(root / "m" / "m.txt") << "SmallDescLIBX\n10\n\nBigDescLIBX\n11\n\nAuthor\nMe\n";
    // pol has id 10 only, so id 11 falls to eng; the first language wins where it has the id.
    std::ofstream(root / "m" / "m.pol.libx") << "10:Krotki|opis\n";
    std::ofstream(root / "m" / "m.eng.libx") << "10:Short|desc\n11:Long text\n";
    std::ofstream(root / "literal" / "literal.txt") << "SmallDesc\nPlain\n";
    const std::vector<std::string> chain{"pol", "eng"};

    const auto catalog = kr::content::MapCatalog::scan(root, chain);

    REQUIRE(catalog.maps().size() == 3);
    const auto& bare = catalog.maps()[0];
    CHECK(bare.name == "bare");
    CHECK(bare.texts.smallDesc.empty()); // no .txt: still listed
    const auto& literal = catalog.maps()[1];
    CHECK(literal.texts.smallDesc == "Plain");
    const auto& m = catalog.maps()[2];
    CHECK(m.texts.smallDesc == "Krotki|opis");
    CHECK(m.texts.bigDesc == "Long text");
    CHECK(m.texts.author == "Me");
    CHECK(kr::content::mapSubText(m.texts.smallDesc) == "Krotki");
    CHECK(kr::content::mapSubText("no break") == "no break");
    fs::remove_all(root);
}

TEST_CASE("MapCatalog reads the texts of A new Beginning from the install", "[content][maps]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const std::vector<std::string> chain{"pol", "eng"};
    const auto catalog = kr::content::MapCatalog::scan(fs::path(kamDir) / "Maps", chain);
    const auto it = std::ranges::find(catalog.maps(), "A new Beginning", &kr::content::MapEntry::name);
    REQUIRE(it != catalog.maps().end());
    CHECK_FALSE(it->texts.smallDesc.empty());
    CHECK_FALSE(it->texts.bigDesc.empty());
    CHECK(it->texts.author == "Strangelove");
    CHECK(it->texts.playableAsSp);
}

TEST_CASE("mapSizeText follows Remake's size classes", "[content][maps]") {
    CHECK(kr::content::mapSizeText(48, 48) == "XS");
    CHECK(kr::content::mapSizeText(49, 48) == "S");
    CHECK(kr::content::mapSizeText(320, 320) == "XXL");
    CHECK(kr::content::mapSizeText(321, 320) == "???");
    CHECK(kr::content::mapSizeText(0, 0) == "???");
}

TEST_CASE("MapCatalog lists a map of the own format from its .krmap, only when asked",
          "[content][maps][kr_map]") {
    const fs::path root = fs::temp_directory_path() / "kr_map_catalog_own_test";
    fs::remove_all(root);
    // Both formats in one folder; only the keys a list reads, and layers it must not open.
    addMap(root, "both");
    std::ofstream(root / "both" / "both.krlayers") << "not layers";
    std::ofstream(root / "both" / "both.krmap", std::ios::binary) << R"({
        "formatVersion": 1, "size": [40, 30], "layersHash": "0",
        "texts": {"title": "T", "description": "One ford.\nTwo sides.", "author": "us"},
        "flags": {"playableAsSp": true, "special": false, "coop": false, "blockTeams": true,
                  "blockColors": true, "blockFullMapPreview": false, "fight": true},
        "locations": [{"human": true, "classicAi": false, "advancedAi": false},
                      {"human": false, "classicAi": true, "advancedAi": false, "color": "#010203"}],
        "defaultHuman": 0,
        "alliances": [{"player": 0, "other": 1, "relation": "ally"}]
    })";
    addMap(root, "broken", false, false);
    std::ofstream(root / "broken" / "broken.krlayers") << "x";
    std::ofstream(root / "broken" / "broken.krmap") << "{";

    const auto remakeOnly = kr::content::MapCatalog::scan(root, {});
    REQUIRE(remakeOnly.maps().size() == 1);
    CHECK(remakeOnly.maps()[0].mapPath == root / "both" / "both.map");

    const std::vector<kr::data::Rgb8> colors{{200, 0, 0}};
    const auto catalog = kr::content::MapCatalog::scan(root, {}, std::span{colors});
    REQUIRE(catalog.maps().size() == 1);
    const kr::content::MapEntry& entry = catalog.maps()[0];
    CHECK(entry.name == "both");
    CHECK(entry.mapPath == root / "both" / "both.krmap");
    CHECK(entry.sizeX == 41);
    CHECK(entry.sizeY == 31);
    CHECK(entry.locCount == 2);
    CHECK(entry.fightMode);
    CHECK(entry.texts.smallDesc == "One ford.");
    CHECK(entry.texts.bigDesc == "One ford.\nTwo sides.");
    CHECK(entry.texts.author == "us");
    CHECK(entry.texts.playableAsSp);
    CHECK(entry.texts.blockColorSelection);
    CHECK(entry.texts.blockTeamSelection);
    REQUIRE(entry.locations.locations.size() == 2);
    CHECK(entry.locations.locations[0].canBeHuman);
    CHECK(entry.locations.locations[1].canBeClassicAI);
    CHECK(entry.locations.locations[0].color.rgb == colors[0]);
    CHECK(entry.locations.locations[1].color.rgb == kr::data::Rgb8{1, 2, 3});
    CHECK(entry.locations.allied[0][1]);
    CHECK_FALSE(entry.locations.allied[1][0]);
    fs::remove_all(root);
}

TEST_CASE("MapCatalog of a missing directory is empty", "[content][maps]") {
    const auto catalog =
        kr::content::MapCatalog::scan(fs::temp_directory_path() / "kr_map_catalog_missing", {});
    CHECK(catalog.maps().empty());
}

namespace {

    namespace fs = std::filesystem;

    // A map folder with the given file contents; an empty `txt` writes no .txt.
    kr::content::MapEntry hashMap(const fs::path& root, const std::string& name, const std::string& map,
                                  const std::string& dat, const std::string& txt) {
        fs::create_directories(root / name);
        std::ofstream(root / name / (name + ".map"), std::ios::binary) << map;
        std::ofstream(root / name / (name + ".dat"), std::ios::binary) << dat;
        if (!txt.empty()) {
            std::ofstream(root / name / (name + ".txt"), std::ios::binary) << txt;
        }
        kr::content::MapEntry entry;
        entry.name = name;
        entry.mapPath = root / name / (name + ".map");
        return entry;
    }

}

TEST_CASE("mapContentHash follows the bytes of the .map, .dat and .txt, not the name", "[content][maps]") {
    const fs::path root = fs::temp_directory_path() / "kr_map_hash_test";
    fs::remove_all(root);
    const auto base = kr::content::mapContentHash(hashMap(root, "one", "mapbytes", "datbytes", "txtbytes"));
    REQUIRE(base);

    CHECK(kr::content::mapContentHash(hashMap(root, "two", "mapbytes", "datbytes", "txtbytes")) == base);
    CHECK(kr::content::mapContentHash(hashMap(root, "three", "mapbytez", "datbytes", "txtbytes")) != base);
    CHECK(kr::content::mapContentHash(hashMap(root, "four", "mapbytes", "datbytez", "txtbytes")) != base);
    CHECK(kr::content::mapContentHash(hashMap(root, "five", "mapbytes", "datbytes", "txtbytez")) != base);
    // A byte moved from one file to the next is a different map.
    CHECK(kr::content::mapContentHash(hashMap(root, "six", "mapbyte", "sdatbytes", "txtbytes")) != base);

    // No .txt hashes as an empty one and differs from a present one; no .map or .dat gives no hash.
    const auto noTxt = kr::content::mapContentHash(hashMap(root, "seven", "mapbytes", "datbytes", ""));
    CHECK(noTxt);
    CHECK(noTxt != base);
    auto noDat = hashMap(root, "seven", "m", "d", "t");
    fs::remove(root / "seven" / "seven.dat");
    CHECK_FALSE(kr::content::mapContentHash(noDat));
    auto noMap = hashMap(root, "eight", "m", "d", "t");
    fs::remove(root / "eight" / "eight.map");
    CHECK_FALSE(kr::content::mapContentHash(noMap));
    fs::remove_all(root);
}

TEST_CASE("mapContentHash of fixed files is a fixed number", "[content][maps]") {
    const fs::path root = fs::temp_directory_path() / "kr_map_hash_pin_test";
    fs::remove_all(root);
    const auto hash = kr::content::mapContentHash(hashMap(root, "pin", "map", "dat", "txt"));
    REQUIRE(hash);
    CHECK(*hash == 0xCD6E1BD3U);
    fs::remove_all(root);
}

TEST_CASE("mapContentHash of a map of the own format follows both of its files", "[content][maps][kr_map]") {
    const fs::path root = fs::temp_directory_path() / "kr_map_hash_own_test";
    fs::remove_all(root);
    const auto own = [&root](const std::string& name, const std::string& json, const std::string& layers) {
        fs::create_directories(root / name);
        std::ofstream(root / name / (name + ".krmap"), std::ios::binary) << json;
        std::ofstream(root / name / (name + ".krlayers"), std::ios::binary) << layers;
        kr::content::MapEntry entry;
        entry.name = name;
        entry.mapPath = root / name / (name + ".krmap");
        return entry;
    };
    const auto base = kr::content::mapContentHash(own("one", "jsonbytes", "layerbytes"));
    REQUIRE(base);
    CHECK(kr::content::mapContentHash(own("two", "jsonbytes", "layerbytes")) == base);
    CHECK(kr::content::mapContentHash(own("three", "jsonbytez", "layerbytes")) != base);
    CHECK(kr::content::mapContentHash(own("four", "jsonbytes", "layerbytez")) != base);
    CHECK(kr::content::mapContentHash(own("five", "jsonbyte", "slayerbytes")) != base);

    for (const char* missing : {".krmap", ".krlayers"}) {
        const auto entry = own("six", "j", "l");
        fs::remove(root / "six" / (std::string("six") + missing));
        CHECK_FALSE(kr::content::mapContentHash(entry));
    }
    fs::remove_all(root);
}
