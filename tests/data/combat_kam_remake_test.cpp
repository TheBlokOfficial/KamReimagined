#include <kr/data/combat_rules.hpp>
#include <kr/data/house_dat.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/data/unit_types.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>

namespace fs = std::filesystem;

// Opt-in: runs only when KR_KAM_REMAKE_DIR points at a KaM Remake installation.
TEST_CASE("Warrior animation counts and house health follow the real unit.dat and houses.dat",
          "[data][combat][kam-remake]") {
    const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
    if (dir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR not set");
    }
    auto units = kr::data::readUnitTypes(KR_UNITS_ASSETS_DIR "/units.json");
    INFO(units.error.toString());
    REQUIRE(units.ok());
    auto dat = kr::data::readUnitDat(fs::path(dir) / "data" / "defines" / "unit.dat");
    REQUIRE(dat.ok());
    REQUIRE(kr::data::applyStatPatches(units.table, dat.file).empty());
    const auto combat = kr::data::readCombatRules(KR_UNITS_ASSETS_DIR "/combat.json", units.table);
    INFO(combat.error.toString());
    REQUIRE(combat.ok());

    // Count(Work, dir) / Count(Die, dir) for N NE E SE S SW W NW; the table goes to the combat C0a report.
    const auto traits = kr::data::unitCombatTraitsTable(units.table, dat.file);
    REQUIRE(traits.size() == units.table.types.size());
    std::cout << "\nunit  group  Count(Work) N..NW  Count(Die) N..NW\n";
    for (const auto& type : units.table.types) {
        if (type.kind != kr::data::UnitKind::Warrior) {
            continue;
        }
        const auto& t = traits[type.id];
        std::cout << type.key << (t.ranged ? " ranged" : t.mounted ? " mounted" : " foot") << "  work";
        for (const auto count : t.workCount) {
            std::cout << ' ' << static_cast<int>(count);
        }
        std::cout << "  die";
        for (const auto count : t.dieCount) {
            std::cout << ' ' << static_cast<int>(count);
        }
        std::cout << '\n';
    }

    // combat.json lists as ranged only the types units.json files under the ranged group.
    for (const auto& ranged : combat.rules.ranged.types) {
        const auto& t = traits[ranged.unitType];
        INFO(units.table.types[ranged.unitType].key);
        CHECK(t.ranged);
    }

    const auto houses = kr::data::readHouseDat(fs::path(dir) / "data" / "defines" / "houses.dat");
    REQUIRE(houses.ok());
    const auto types = kr::data::readHouseTypes(KR_HOUSES_ASSETS_DIR "/houses.json");
    REQUIRE(types.ok());
    const auto health =
        kr::data::houseMaxHealthTable(types.table, houses.file, combat.rules.houseAttack.healthPerResource);
    INFO(health.error);
    REQUIRE(health.ok());
    for (const auto& type : types.table.types) {
        if (type.cost) {
            continue; // the marketplace has no record to compare with
        }
        INFO(type.key);
        CHECK(health.maxHealth[type.id] == houses.file.records[type.scriptId]->maxHealth);
    }
}
