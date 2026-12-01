#include <kr/menu/save_catalog.hpp>

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using kr::content::SaveFile;
using kr::content::SaveStatus;
using kr::menu::SaveCatalog;

namespace {

    fs::path freshDir() {
        const fs::path dir = fs::temp_directory_path() / "kr_save_catalog_test";
        fs::remove_all(dir);
        fs::create_directories(dir);
        return dir;
    }

    void writeNamed(const fs::path& dir, const char* name, std::uint64_t fingerprint) {
        SaveFile save;
        save.header.rulesFingerprint = fingerprint;
        save.header.mapName = name;
        REQUIRE(kr::content::writeSave(dir / (std::string(name) + ".krsave"), save));
    }

}

TEST_CASE("The catalogue lists saves by name with their status", "[menu][save]") {
    const fs::path dir = freshDir();
    writeNamed(dir, "beta", 7);
    writeNamed(dir, "alpha", 7);
    writeNamed(dir, "gamma", 8); // another rules fingerprint
    {
        std::ofstream(dir / "notes.txt") << "x";
        std::ofstream(dir / "broken.krsave") << "not a save";
    }

    const auto entries = SaveCatalog::scan(dir, 7);
    REQUIRE(entries.size() == 4);
    CHECK(entries[0].name == "alpha");
    CHECK(entries[0].status == SaveStatus::Ok);
    CHECK(entries[1].name == "beta");
    CHECK(entries[2].name == "broken");
    CHECK(entries[2].status != SaveStatus::Ok);
    CHECK(entries[3].name == "gamma");
    CHECK(entries[3].status == SaveStatus::Incompatible);

    for (const auto& entry : SaveCatalog::scan(dir, std::nullopt)) {
        CHECK(entry.status == SaveStatus::Incompatible); // a silent run loads nothing
    }
    fs::remove_all(dir);
}
