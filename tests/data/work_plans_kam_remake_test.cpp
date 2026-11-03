#include <kr/data/house_dat.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/data/ware_types.hpp>
#include <kr/data/work_plans.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <vector>

namespace fs = std::filesystem;
using namespace kr::data;

// Opt-in: runs only when KR_KAM_REMAKE_DIR points at a KaM Remake installation.
TEST_CASE("KaM Remake data gives the sawmill and the woodcutter their cycle numbers",
          "[data][houses][kam-remake]") {
    const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
    if (dir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR not set");
    }
    const fs::path defines = fs::path(dir) / "data" / "defines";
    const auto houseDat = readHouseDat(defines / "houses.dat");
    INFO(houseDat.message);
    REQUIRE(houseDat.ok());
    auto unitDat = readUnitDat(defines / "unit.dat");
    INFO(unitDat.message);
    REQUIRE(unitDat.ok());
    const auto houses = readHouseTypes(KR_HOUSES_ASSETS_DIR "/houses.json");
    const auto wares = readWares(KR_WARES_ASSETS_DIR "/wares.json");
    const auto units = readUnitTypes(KR_UNITS_ASSETS_DIR "/units.json");
    const auto plans = readWorkPlans(KR_HOUSES_ASSETS_DIR "/work_plans.json");
    REQUIRE(houses.ok());
    REQUIRE(wares.ok());
    REQUIRE(units.ok());
    REQUIRE(plans.ok());
    CHECK(checkHouseReferences(houses.table, wares.table, units.table).empty());

    const auto economy =
        houseEconomyTable(houses.table, houseDat.file, wares.table, units.table, plans.table);
    INFO(economy.error);
    REQUIRE(economy.ok());
    REQUIRE(economy.houses.size() == houses.table.types.size());
    const auto of = [&](const char* key) -> const HouseEconomy& {
        const auto found = std::ranges::find(houses.table.types, key, &HouseTypeDefinition::key);
        REQUIRE(found != houses.table.types.end());
        return economy.houses[found->id];
    };

    // economy-g1-production.md section 10: Work1/Work2/Work5 of 30/10/30 frames make the cycle
    // T0+T1+T2-4 = 30 + 25*10 + 30 - 4 = 306 ticks, 2 timber per trunk and a rest of WorkerRest*10-1 = 49.
    const HouseEconomy& sawmill = of("sawmill");
    CHECK(sawmill.workFrames[0] == 30);
    CHECK(sawmill.workFrames[1] == 10);
    CHECK(sawmill.workFrames[4] == 30);
    REQUIRE(sawmill.houseSteps.size() == 3);
    int cycle = -4;
    for (const WorkHouseStep& step : sawmill.houseSteps) {
        cycle += sawmill.workFrames[static_cast<std::size_t>(step.action)] * step.repeat;
    }
    CHECK(cycle == 306);
    CHECK(sawmill.resProduction == 2);
    CHECK(sawmill.workerRest * 10 - 1 == 49);
    REQUIRE(sawmill.consumes.size() == 1);
    CHECK(sawmill.consumes[0].ware == wares.table.idOfKey("trunk"));
    CHECK(sawmill.produces ==
          std::vector<std::uint8_t>{static_cast<std::uint8_t>(*wares.table.idOfKey("timber"))});
    CHECK(sawmill.worker.has_value());

    // The fisherman's overrides replace the houses.dat record's values (houses.json).
    CHECK(of("fisherman").resProduction == 1);
    CHECK(of("fisherman").workerRest == 5);

    const HouseEconomy& woodcutter = of("woodcutter");
    REQUIRE(woodcutter.fieldWork.size() == 2);
    CHECK(woodcutter.fieldWork[0].workCycle == 15);
    CHECK(woodcutter.fieldWork[1].workCycle == 12);
    CHECK(woodcutter.worker == units.table.types[1].id); // units.json id 1

    // The woodcutter's Work animation lasts workCycle * frames ticks, per direction.
    const UnitCombatTraits traits = unitCombatTraits(units.table.types[1], unitDat.file);
    for (std::size_t d = 0; d < kUnitDirectionCount; ++d) {
        std::cout << "woodcutter Work frames, direction " << d << ": " << int{traits.workCount[d]} << '\n';
    }
    CHECK(*std::ranges::max_element(traits.workCount) > 0);
    CHECK(traits.workCount[static_cast<std::size_t>(UnitDirection::N)] > 0); // planting faces north
}
