#include <kr/data/house_footprint.hpp>

#include <catch2/catch_test_macros.hpp>

#include <vector>

using namespace kr::data;

namespace {

    // The store (house-placement.md §2): plan rows 1..3 cover columns 0..2, entrance at column 1.
    HouseTypeDefinition storeType() {
        const auto read = parseHouseTypes(
            R"({"houses": [{"id": 0, "key": "store", "scriptId": 11, "maxBuilders": 10,
                "plan": ["0000", "1110", "1110", "1210"]}]})");
        REQUIRE(read.ok());
        return read.table.types[0];
    }

}

TEST_CASE("house footprint places plan tiles, entrance and bounds", "[data][houses]") {
    const HouseTypeDefinition store = storeType();
    std::vector<FootprintTile> tiles;
    forEachFootprintTile(store, 10, 20, [&](FootprintTile tile, HousePlanTile kind) {
        tiles.push_back(tile);
        CHECK((kind == HousePlanTile::Entrance) == (tile == FootprintTile{9, 20}));
    });
    REQUIRE(tiles.size() == 9);
    CHECK(tiles.front() == FootprintTile{8, 18}); // plan [1][0] at (x + 0 - 2, y + 1 - 3)
    CHECK(tiles.back() == FootprintTile{10, 20}); // plan [3][2]

    CHECK(entranceTile(store, 10, 20) == FootprintTile{9, 20});
    CHECK(tileBelowEntrance(store, 10, 20) == FootprintTile{9, 21});
    const FootprintRect bounds = footprintBounds(store, 10, 20);
    CHECK(bounds.left == 8);
    CHECK(bounds.top == 18);
    CHECK(bounds.right == 10);
    CHECK(bounds.bottom == 20);
}

TEST_CASE("house footprint converts entrance and anchor both ways", "[data][houses]") {
    const HouseTypeDefinition store = storeType();
    for (int x = -2; x < 3; ++x) {
        const FootprintTile entrance = entranceTile(store, x, 7);
        CHECK(anchorOfEntrance(store, entrance.x, entrance.y) == FootprintTile{x, 7});
    }
}
