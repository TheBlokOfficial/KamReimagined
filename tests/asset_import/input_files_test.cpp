#include <kr/asset_import/input_files.hpp>
#include <kr/data/json.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;

namespace {

    void writeFile(const fs::path& path, const std::string& content) {
        fs::create_directories(path.parent_path());
        std::ofstream(path, std::ios::binary) << content;
    }

    std::string recordOf(std::string_view path, std::string_view size, std::string_view hash) {
        return R"({"format": 1, "files": [{"path": ")" + std::string(path) + R"(", "size": )" +
               std::string(size) + R"(, "hash": ")" + std::string(hash) + R"("}]})";
    }

}

TEST_CASE("the input check rejects a changed file and names it", "[asset_import][packs]") {
    const fs::path dir = fs::temp_directory_path() / "kr_input_files_test";
    std::error_code ignored;
    fs::remove_all(dir, ignored);
    writeFile(dir / "data/locales.txt", "abc");
    // FNV-1a 64 of "abc".
    const std::string hash = "e71fa2190541574b";
    const std::string size = "3";

    CHECK(kr::asset_import::checkInputFiles(dir, recordOf("data/locales.txt", size, hash)).empty());

    SECTION("another size") {
        const std::string error =
            kr::asset_import::checkInputFiles(dir, recordOf("data/locales.txt", "4", hash));
        CHECK(error.find("data/locales.txt") != std::string::npos);
    }
    SECTION("the same size, other content") {
        writeFile(dir / "data/locales.txt", "abd");
        const std::string error =
            kr::asset_import::checkInputFiles(dir, recordOf("data/locales.txt", size, hash));
        CHECK(error.find("data/locales.txt") != std::string::npos);
    }
    SECTION("a missing file") {
        const std::string error =
            kr::asset_import::checkInputFiles(dir, recordOf("data/other.txt", size, hash));
        CHECK(error.find("data/other.txt") != std::string::npos);
    }
    SECTION("a malformed record") {
        CHECK_FALSE(
            kr::asset_import::checkInputFiles(dir, recordOf("data/locales.txt", size, "xyz")).empty());
        CHECK_FALSE(kr::asset_import::checkInputFiles(dir, "{}").empty());
    }
    fs::remove_all(dir, ignored);
}

TEST_CASE("the recorded input files match the install", "[asset_import][packs][kam]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const auto record = kr::data::readTextFile(fs::path(KR_ASSETS_DIR) / "import" / "input_files.json");
    REQUIRE(record.has_value());
    CHECK(kr::asset_import::checkInputFiles(kamDir, *record).empty());

    // The record is what the recorder writes now, so a new file the importer reads cannot go unrecorded.
    std::string current;
    REQUIRE(kr::asset_import::recordInputFiles(kamDir, current).empty());
    CHECK(current == *record);
}
