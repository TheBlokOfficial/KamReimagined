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

TEST_CASE("MapCatalog of a missing directory is empty", "[content][maps]") {
    const auto catalog =
        kr::content::MapCatalog::scan(fs::temp_directory_path() / "kr_map_catalog_missing", {});
    CHECK(catalog.maps().empty());
}
