#include <kr/data/house_dat.hpp>
#include <kr/data/house_types.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <string>

namespace fs = std::filesystem;

// Opt-in: runs only when KR_KAM_REMAKE_DIR points at a KaM Remake installation.
TEST_CASE("KaM Remake houses.dat parses and agrees with houses.json", "[data][houses][kam-remake]") {
    const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
    if (dir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR not set");
    }
    const fs::path path = fs::path(dir) / "data" / "defines" / "houses.dat";
    CHECK(fs::file_size(path) == kr::data::kHouseDatFileBytes);
    const auto dat = kr::data::readHouseDat(path);
    INFO(dat.message);
    REQUIRE(dat.ok());
    const auto types = kr::data::readHouseTypes(KR_HOUSES_ASSETS_DIR "/houses.json");
    INFO(types.error.toString());
    REQUIRE(types.ok());

    for (std::size_t id = 0; id < kr::data::kHouseDatRecordCount; ++id) {
        INFO("record " << id);
        CHECK(dat.file.records[id].has_value() == (id != kr::data::kHouseDatUnusedRecord));
    }

    // The plan's entrance column (our data) and EntranceOffsetX (houses.dat) describe the same entrance.
    std::string mismatches;
    std::size_t compared = 0;
    for (const auto& type : types.table.types) {
        if (type.scriptId >= kr::data::kHouseDatRecordCount) {
            continue; // the marketplace has no record
        }
        const auto& record = dat.file.records[type.scriptId];
        REQUIRE(record);
        ++compared;
        if (record->entranceOffsetX != type.entranceOffsetX()) {
            mismatches += type.key + ": houses.dat " + std::to_string(record->entranceOffsetX) + ", plan " +
                          std::to_string(type.entranceOffsetX()) + "\n";
        }
    }
    CHECK(compared == 28);
    INFO("entrance mismatches:\n" << mismatches);
    CHECK(mismatches.empty());

    // Sawmill's body is sprite 1 (sprites-houses.md §1.3: body ids 1, 2, build-order ids 3, 4). The file
    // stores the build-order sprites as 3, 2, so field 3 (woodPal) holds the higher id.
    const auto& sawmill = *dat.file.records[0];
    CHECK(sawmill.stonePic == 0);
    CHECK(sawmill.woodPic == 1);
    CHECK(sawmill.woodPal == 3);
    CHECK(sawmill.stonePal == 2);
}
