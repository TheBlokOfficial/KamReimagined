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
#include <utility>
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

    // Ticks from the input taken (phase 9) to the output, by economy-g3-production.md C2: the waits
    // max(T0-1, 1), max(Tk-1, 1) for k <= N-10 and max(Tk-2, 1) after, plus 1 tick to the output.
    const auto cycleTicks = [](const HouseEconomy& house) {
        const std::size_t count = house.houseSteps.size();
        int total = 1;
        for (std::size_t k = 0; k < count; ++k) {
            const WorkHouseStep& step = house.houseSteps[k];
            const std::uint32_t scaled =
                house.workFrames[static_cast<std::size_t>(step.action)] * step.repeat.numerator;
            const std::uint32_t whole = scaled / step.repeat.denominator;
            const std::uint32_t twiceRest = 2 * (scaled % step.repeat.denominator);
            const auto ticks =
                static_cast<int>(whole + (twiceRest > step.repeat.denominator ||
                                                  (twiceRest == step.repeat.denominator && whole % 2 == 1)
                                              ? 1
                                              : 0));
            total += std::max(ticks - (k == 0 || k + 10 <= count ? 1 : 2), 1);
        }
        return total;
    };

    // economy-g1-production.md section 10: Work1/Work2/Work5 of 30/10/30 frames make the cycle
    // T0+T1+T2-4 = 30 + 25*10 + 30 - 4 = 306 ticks, 2 timber per trunk and a rest of WorkerRest*10-1 = 49.
    const HouseEconomy& sawmill = of("sawmill");
    CHECK(sawmill.workFrames[0] == 30);
    CHECK(sawmill.workFrames[1] == 10);
    CHECK(sawmill.workFrames[4] == 30);
    REQUIRE(sawmill.houseSteps.size() == 3);
    CHECK(cycleTicks(sawmill) == 306);
    CHECK(sawmill.resProduction == 2);
    CHECK(sawmill.workerRest * 10 - 1 == 49);
    REQUIRE(sawmill.consumes.size() == 1);
    CHECK(sawmill.consumes[0].ware == wares.table.idOfKey("trunk"));
    CHECK(sawmill.produces ==
          std::vector<std::uint8_t>{static_cast<std::uint8_t>(*wares.table.idOfKey("timber"))});
    CHECK(sawmill.worker.has_value());

    // economy-g3-food-houses.md section 1 ("cycle phase 9 to output") and economy-g3-war-houses.md section 1
    // (action counts, gold x2; it gives no tick totals, so those two are printed).
    struct Expected {
        const char* key;
        std::size_t actions;
        int ticks; // 0: no research total
        int products;
    };
    for (const Expected& expected :
         {Expected{"mill", 1, 376, 1}, Expected{"bakery", 14, 356, 2}, Expected{"butchers", 19, 348, 3},
          Expected{"tannery", 2, 375, 2}, Expected{"swine_farm", 9, 254, 1}, Expected{"stables", 5, 142, 1},
          Expected{"iron_smithy", 10, 0, 1}, Expected{"metallurgist", 14, 0, 2}}) {
        INFO(expected.key);
        const HouseEconomy& house = of(expected.key);
        std::cout << expected.key << " cycle: " << cycleTicks(house) << " ticks\n";
        CHECK(house.houseSteps.size() == expected.actions);
        if (expected.ticks != 0) {
            CHECK(cycleTicks(house) == expected.ticks);
        }
        CHECK(house.resProduction == expected.products);
        CHECK(house.worker.has_value());
        CHECK_FALSE(house.consumes.empty());
    }

    // economy-g3-production.md section 2 (indoor cycles): the order houses' action counts, one recipe per
    // output; no research totals, so the totals are printed.
    for (const auto& [key, actions] : {std::pair{"weapon_workshop", 11}, std::pair{"weapon_smithy", 11},
                                       std::pair{"armor_workshop", 13}, std::pair{"armor_smithy", 14}}) {
        INFO(key);
        const HouseEconomy& house = of(key);
        std::cout << key << " cycle: " << cycleTicks(house) << " ticks\n";
        CHECK(house.houseSteps.size() == static_cast<std::size_t>(actions));
        CHECK(house.recipes.size() == house.outputs.size());
        CHECK(house.consumes.empty());
    }

    // The fisherman's overrides replace the houses.dat record's values (houses.json).
    CHECK(of("fisherman").resProduction == 1);
    CHECK(of("fisherman").workerRest == 5);

    const HouseEconomy& woodcutter = of("woodcutter");
    REQUIRE(woodcutter.fieldWork.size() == 2);
    CHECK(woodcutter.fieldWork[0].phases.at(0).cycles == 15);
    CHECK(woodcutter.fieldWork[1].phases.at(0).cycles == 12);
    CHECK(woodcutter.worker == units.table.types[1].id); // units.json id 1

    // The woodcutter's Work animation lasts workCycle * frames ticks, per direction.
    const UnitCombatTraits traits = unitCombatTraits(units.table.types[1], unitDat.file);
    for (std::size_t d = 0; d < kUnitDirectionCount; ++d) {
        std::cout << "woodcutter Work frames, direction " << d << ": " << int{traits.workCount[d]} << '\n';
    }
    CHECK(*std::ranges::max_element(traits.workCount) > 0);
    CHECK(traits.workCount[static_cast<std::size_t>(UnitDirection::N)] > 0); // planting faces north

    // economy-g3-production.md W4: the stonemason digs facing N for workCycle * frames ticks, so a missing
    // Work loop there would silently shorten the dig to 1 tick.
    const HouseEconomy& quarry = of("quarry");
    REQUIRE(quarry.fieldWork.size() == 1);
    CHECK(quarry.fieldWork[0].kind == FieldWorkKind::Stone);
    CHECK(quarry.houseSteps.size() == 3);
    const auto stonemason = std::ranges::find(units.table.types, "stonemason", &UnitTypeDefinition::key);
    REQUIRE(stonemason != units.table.types.end());
    CHECK(stonemason->datRecord == 10);
    CHECK(quarry.worker == stonemason->id);
    const UnitCombatTraits masonTraits = unitCombatTraits(*stonemason, unitDat.file);
    const std::uint8_t masonNorth = masonTraits.workCount[static_cast<std::size_t>(UnitDirection::N)];
    std::cout << "stonemason Work frames, direction N: " << int{masonNorth} << '\n';
    CHECK(masonNorth > 0);
}
