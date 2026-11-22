#include <kr/content/map_catalog.hpp>

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <string>

namespace {

    namespace fs = std::filesystem;

    void touch(const fs::path& file) {
        fs::create_directories(file.parent_path());
        std::ofstream(file) << "x";
    }

    void addMap(const fs::path& root, const std::string& name, bool dat = true, bool map = true) {
        if (dat) {
            touch(root / name / (name + ".dat"));
        }
        if (map) {
            touch(root / name / (name + ".map"));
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

TEST_CASE("MapCatalog of a missing directory is empty", "[content][maps]") {
    const auto catalog = kr::content::MapCatalog::scan(fs::temp_directory_path() / "kr_map_catalog_missing");
    CHECK(catalog.maps().empty());
}
