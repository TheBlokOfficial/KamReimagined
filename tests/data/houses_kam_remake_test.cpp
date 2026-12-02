#include <kr/data/house_dat.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/data/ware_types.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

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

// Opt-in like the test above. houses.json holds the ware slots and the worker by key; they must be the
// numbers houses.dat holds (the dat's ware slots are our ware ids, its workerType our unit id).
TEST_CASE("houses.json wares and workers agree with houses.dat", "[data][houses][kam-remake]") {
    const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
    if (dir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR not set");
    }
    const auto dat = kr::data::readHouseDat(fs::path(dir) / "data" / "defines" / "houses.dat");
    INFO(dat.message);
    REQUIRE(dat.ok());
    const auto types = kr::data::readHouseTypes(KR_HOUSES_ASSETS_DIR "/houses.json");
    INFO(types.error.toString());
    REQUIRE(types.ok());
    const auto wares = kr::data::readWares(KR_WARES_ASSETS_DIR "/wares.json");
    INFO(wares.error.toString());
    REQUIRE(wares.ok());
    const auto units = kr::data::readUnitTypes(KR_UNITS_ASSETS_DIR "/units.json");
    INFO(units.error.toString());
    REQUIRE(units.ok());

    const auto slotValue = [&](const std::vector<std::string>& keys, std::size_t slot) -> int {
        return slot < keys.size() ? static_cast<int>(*wares.table.idOfKey(keys[slot])) : -1;
    };
    std::string mismatches;
    std::size_t compared = 0;
    for (const auto& type : types.table.types) {
        if (type.scriptId >= kr::data::kHouseDatRecordCount) {
            continue; // the marketplace has no record
        }
        const auto& record = dat.file.records[type.scriptId];
        REQUIRE(record);
        ++compared;
        int worker = -1;
        if (!type.worker.empty()) {
            const auto unit =
                std::ranges::find(units.table.types, type.worker, &kr::data::UnitTypeDefinition::key);
            REQUIRE(unit != units.table.types.end());
            worker = unit->id;
        }
        if (record->workerType != worker) {
            mismatches += type.key + ": worker houses.dat " + std::to_string(record->workerType) + ", json " +
                          std::to_string(worker) + "\n";
        }
        // The store and the barracks have empty slots in the record and `accepts` in the json.
        for (std::size_t slot = 0; slot < kr::data::kHouseWareSlots; ++slot) {
            if (record->wareInput[slot] != slotValue(type.inputs, slot)) {
                mismatches += type.key + ": input " + std::to_string(slot) + " houses.dat " +
                              std::to_string(record->wareInput[slot]) + ", json " +
                              std::to_string(slotValue(type.inputs, slot)) + "\n";
            }
            if (record->wareOutput[slot] != slotValue(type.outputs, slot)) {
                mismatches += type.key + ": output " + std::to_string(slot) + " houses.dat " +
                              std::to_string(record->wareOutput[slot]) + ", json " +
                              std::to_string(slotValue(type.outputs, slot)) + "\n";
            }
        }
    }
    CHECK(compared == 28);
    INFO("mismatches:\n" << mismatches);
    CHECK(mismatches.empty());

    // The fisherman is the one record KaM Remake patches (resProduction 2 -> 1, workerRest 59 -> 5).
    const auto fisherman = types.table.typeOfScriptId(6);
    REQUIRE(fisherman);
    const auto& fish = types.table.types[*fisherman];
    CHECK(dat.file.records[6]->resProductionX == 2);
    CHECK(dat.file.records[6]->workerRest == 59);
    CHECK(fish.overrides.resProduction == std::int8_t{1});
    CHECK(fish.overrides.workerRest == std::int16_t{5});
}

// Sight radius per house type (ADR-0029): imported as is from houses.dat, one number per record; the
// marketplace has none (its sight is market.json's override).
TEST_CASE("houses.dat sight radius per house type", "[data][houses][kam-remake]") {
    const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
    if (dir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR not set");
    }
    const auto dat = kr::data::readHouseDat(fs::path(dir) / "data" / "defines" / "houses.dat");
    INFO(dat.message);
    REQUIRE(dat.ok());
    const auto types = kr::data::readHouseTypes(KR_HOUSES_ASSETS_DIR "/houses.json");
    INFO(types.error.toString());
    REQUIRE(types.ok());
    std::string sights;
    for (const auto& type : types.table.types) {
        if (type.scriptId >= kr::data::kHouseDatRecordCount) {
            continue; // the marketplace has no record
        }
        REQUIRE(dat.file.records[type.scriptId]);
        sights += type.key + "=" + std::to_string(dat.file.records[type.scriptId]->sight) + " ";
    }
    CHECK(
        sights ==
        "sawmill=10 iron_smithy=10 weapon_smithy=10 coal_mine=10 iron_mine=10 gold_mine=10 fisherman=10 baker"
        "y=10 farm=10 woodcutter=10 armor_smithy=10 store=13 stables=10 school=10 quarry=10 metallurgist=10 s"
        "wine_farm=10 watch_tower=18 town_hall=13 weapon_workshop=10 armor_workshop=10 barracks=13 mill=10 "
        "siege_workshop=13 butchers=10 tannery=10 inn=10 vineyard=10 ");
}
