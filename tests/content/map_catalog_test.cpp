#include <kr/content/map_catalog.hpp>
#include <kr/data/map_file.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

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

    const auto catalog = kr::content::MapCatalog::scan(root);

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

    const auto catalog = kr::content::MapCatalog::scan(root);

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

TEST_CASE("mapSizeText follows Remake's size classes", "[content][maps]") {
    CHECK(kr::content::mapSizeText(48, 48) == "XS");
    CHECK(kr::content::mapSizeText(49, 48) == "S");
    CHECK(kr::content::mapSizeText(320, 320) == "XXL");
    CHECK(kr::content::mapSizeText(321, 320) == "???");
    CHECK(kr::content::mapSizeText(0, 0) == "???");
}

TEST_CASE("MapCatalog of a missing directory is empty", "[content][maps]") {
    const auto catalog = kr::content::MapCatalog::scan(fs::temp_directory_path() / "kr_map_catalog_missing");
    CHECK(catalog.maps().empty());
}
