#include "archive_helpers.hpp"

#include <kr/data/house_types.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>

using kr::core::ReadError;
using kr::sim::EntityId;
using kr::sim::House;
using kr::sim::Terrain;
using kr::sim::TileLock;
using kr::sim::World;
using kr::sim::test::hashOfState;
using kr::sim::test::loadState;
using kr::sim::test::saveState;

namespace {

    constexpr std::uint64_t kSeed = 1; // a fixed match seed

    kr::data::HousePlan plan(const std::array<std::string_view, 4>& rows) {
        kr::data::HousePlan result{};
        for (std::size_t row = 0; row < 4; ++row) {
            for (std::size_t column = 0; column < 4; ++column) {
                result[row][column] = static_cast<kr::data::HousePlanTile>(rows[row][column] - '0');
            }
        }
        return result;
    }

    // Type 0: the storehouse plan, type 1: the iron mine plan.
    kr::data::HouseTypeTable houseTypes() {
        kr::data::HouseTypeTable table;
        table.types.push_back({.id = 0,
                               .key = "store",
                               .scriptId = 11,
                               .plan = plan({"0000", "1110", "1110", "1210"}),
                               .mine = kr::data::MineKind::None});
        table.types.push_back({.id = 1,
                               .key = "iron_mine",
                               .scriptId = 4,
                               .plan = plan({"0000", "0000", "0000", "0121"}),
                               .mine = kr::data::MineKind::Iron});
        return table;
    }

    std::size_t houseTiles(const World& world) {
        return static_cast<std::size_t>(
            std::ranges::count(world.terrain().locks(), static_cast<std::uint8_t>(TileLock::House)));
    }

}

TEST_CASE("insertBuiltHouse locks the plan tiles and adds the house", "[sim][world][house]") {
    World world(Terrain(8, 8), kSeed, houseTypes());
    const EntityId<House> id = world.insertBuiltHouse(0, 3, 4, 5);
    REQUIRE_FALSE(id.empty());
    REQUIRE(world.houses().get(id) != nullptr);
    CHECK(*world.houses().get(id) == House{.type = 0, .owner = 3, .x = 4, .y = 5});
    CHECK(world.houses().size() == 1);
    // Position (4, 5) is plan row 3, column 2: the plan covers x 2..4, y 3..5 (row 0 is empty).
    for (std::int32_t y = 0; y < 8; ++y) {
        for (std::int32_t x = 0; x < 8; ++x) {
            const bool inPlan = x >= 2 && x <= 4 && y >= 3 && y <= 5;
            CHECK(world.terrain().lockAt(x, y) == (inPlan ? TileLock::House : TileLock::None));
        }
    }
    CHECK(world.terrainView().locks[world.terrainView().tileIndex(3, 4)] ==
          static_cast<std::uint8_t>(TileLock::House));
}

TEST_CASE("insertBuiltHouse skips plan tiles outside the map", "[sim][world][house]") {
    World world(Terrain(8, 8), kSeed, houseTypes());
    REQUIRE_FALSE(world.insertBuiltHouse(0, 0, 1, 1).empty()); // plan x -1..1, y -1..1
    CHECK(houseTiles(world) == 4);
    CHECK(world.terrain().lockAt(0, 0) == TileLock::House);
    CHECK(world.terrain().lockAt(1, 1) == TileLock::House);

    REQUIRE_FALSE(world.insertBuiltHouse(1, 0, 7, 7).empty()); // iron mine: x 6..8, y 7
    CHECK(houseTiles(world) == 6);
    CHECK(world.terrain().lockAt(6, 7) == TileLock::House);
    CHECK(world.terrain().lockAt(7, 7) == TileLock::House);
    CHECK(world.houses().size() == 2);
}

TEST_CASE("insertBuiltHouse with an unknown type changes nothing", "[sim][world][house]") {
    World world(Terrain(8, 8), kSeed, houseTypes());
    const auto before = hashOfState(world);
    CHECK(world.insertBuiltHouse(2, 0, 4, 4).empty());
    CHECK(World(Terrain(8, 8), kSeed).insertBuiltHouse(0, 0, 4, 4).empty()); // a world without house types
    CHECK(world.houses().size() == 0);
    CHECK(houseTiles(world) == 0);
    CHECK(hashOfState(world) == before);
}

TEST_CASE("World save and load keep houses and locks; the hash covers them", "[sim][world][house][archive]") {
    World original(Terrain(10, 10), kSeed, houseTypes());
    const auto empty = hashOfState(original);
    original.insertBuiltHouse(0, 1, 4, 4);
    original.insertBuiltHouse(1, 2, 8, 8);
    CHECK(hashOfState(original) != empty);
    const auto bytes = saveState(original);

    World loaded(Terrain(1, 1), kSeed, houseTypes());
    REQUIRE(loadState(bytes, loaded) == ReadError::None);
    CHECK(saveState(loaded) == bytes);
    CHECK(hashOfState(loaded) == hashOfState(original));
    CHECK(loaded.houses().size() == 2);
    CHECK(houseTiles(loaded) == houseTiles(original));
    CHECK(loaded.terrain().lockAt(3, 3) == TileLock::House);
    std::vector<House> houses;
    loaded.houses().forEach([&houses](EntityId<House>, const House& house) { houses.push_back(house); });
    CHECK(houses == std::vector<House>{{.type = 0, .owner = 1, .x = 4, .y = 4},
                                       {.type = 1, .owner = 2, .x = 8, .y = 8}});

    // A house of a type the loading world does not define is rejected, and the world stays as it was.
    kr::data::HouseTypeTable storeOnly = houseTypes();
    storeOnly.types.pop_back();
    World narrow(Terrain(2, 2), kSeed, std::move(storeOnly));
    const auto narrowBefore = saveState(narrow);
    CHECK(loadState(bytes, narrow) == ReadError::InvalidValue);
    CHECK(saveState(narrow) == narrowBefore);
}

TEST_CASE("insertBuiltHouse refuses an owner past the last player", "[sim][world][house]") {
    World world(Terrain(8, 8), kSeed, houseTypes());
    CHECK_FALSE(world.insertBuiltHouse(0, kr::sim::kMaxPlayers - 1, 4, 5).empty());
    CHECK(world.insertBuiltHouse(0, kr::sim::kMaxPlayers, 4, 5).empty());
    CHECK(world.houses().size() == 1);
}

TEST_CASE("World load rejects House locks that do not match the houses' plans",
          "[sim][world][house][archive]") {
    // Locks without a house.
    Terrain locked(10, 10);
    locked.setTileLock(2, 2, TileLock::House);
    const auto stray = saveState(World(locked, kSeed, houseTypes()));
    World target(Terrain(2, 2), kSeed, houseTypes());
    const auto before = saveState(target);
    CHECK(loadState(stray, target) == ReadError::InvalidValue);
    CHECK(saveState(target) == before);

    // A store saved under one plan, loaded with a type 0 of another plan: locks both missing and extra.
    World store(Terrain(10, 10), kSeed, houseTypes());
    REQUIRE_FALSE(store.insertBuiltHouse(0, 0, 4, 4).empty());
    const auto bytes = saveState(store);
    kr::data::HouseTypeTable otherPlan = houseTypes();
    otherPlan.types[0].plan = otherPlan.types[1].plan;
    World other(Terrain(2, 2), kSeed, std::move(otherPlan));
    CHECK(loadState(bytes, other) == ReadError::InvalidValue);
    World same(Terrain(2, 2), kSeed, houseTypes());
    CHECK(loadState(bytes, same) == ReadError::None);
}

TEST_CASE("World load rejects a house owner past the last player", "[sim][world][house][archive]") {
    World world(Terrain(10, 10), kSeed, houseTypes());
    REQUIRE_FALSE(world.insertBuiltHouse(0, kr::sim::kMaxPlayers - 1, 4, 4).empty());
    auto bytes = saveState(world);
    // The house record: type, owner, x and y (int32 little endian).
    const std::array<std::byte, 10> record{std::byte{0}, std::byte{kr::sim::kMaxPlayers - 1},
                                           std::byte{4}, std::byte{0},
                                           std::byte{0}, std::byte{0},
                                           std::byte{4}, std::byte{0},
                                           std::byte{0}, std::byte{0}};
    const auto found = std::ranges::search(bytes, record);
    REQUIRE(found.begin() != bytes.end());
    REQUIRE(std::ranges::search(found.end(), bytes.end(), record.begin(), record.end()).empty());
    found.begin()[1] = std::byte{kr::sim::kMaxPlayers};
    World target(Terrain(2, 2), kSeed, houseTypes());
    CHECK(loadState(bytes, target) == ReadError::InvalidValue);
}

TEST_CASE("SetWareOrder clamps an order house's output slot and load keeps orders there (economy-g3 O2, O7)",
          "[sim][world][house][archive]") {
    kr::data::HouseTypeTable types = houseTypes();
    types.types[0].outputs = {"sword", "pike"};
    types.types[0].orders = true;
    World world(Terrain(10, 10), kSeed, types);
    const EntityId<House> smithy = world.insertBuiltHouse(0, 1, 4, 4);
    const EntityId<House> mine = world.insertBuiltHouse(1, 1, 8, 8);
    // O6: an order change clears orderCompletedShown; set it through a save.
    House shown = *world.houses().get(smithy);
    const std::vector<std::byte> record = saveState(shown);
    shown.orderCompletedShown = true;
    std::vector<std::byte> bytes = saveState(world);
    const auto found = std::ranges::search(bytes, record);
    REQUIRE(found.begin() != bytes.end());
    std::ranges::copy(saveState(shown), found.begin());
    REQUIRE(loadState(bytes, world) == ReadError::None);

    const House& house = *world.houses().get(smithy);
    CHECK(world.setWareOrder(1, smithy, 1, 990));
    CHECK_FALSE(house.orderCompletedShown);
    CHECK(world.setWareOrder(1, smithy, 1, 20));
    CHECK(world.setWareOrder(1, smithy, 0, -3));
    CHECK(house.order == std::array<std::uint16_t, 4>{0, 999, 0, 0});
    CHECK_FALSE(world.setWareOrder(0, smithy, 0, 1)); // another hand's house
    CHECK_FALSE(world.setWareOrder(1, smithy, 2, 1)); // a slot past the outputs
    CHECK_FALSE(world.setWareOrder(1, mine, 0, 1));   // a type without orders
    CHECK_FALSE(world.setWareOrder(1, EntityId<House>{}, 0, 1));
    CHECK(house.order == std::array<std::uint16_t, 4>{0, 999, 0, 0});
    CHECK(world.setWareOrder(1, smithy, 1, -1000));
    CHECK(house.order[1] == 0);

    // A nonzero order loads only on a type with orders and in one of its output slots.
    REQUIRE(world.setWareOrder(1, smithy, 1, 2));
    bytes = saveState(world);
    kr::data::HouseTypeTable noOrders = types;
    noOrders.types[0].orders = false;
    World plain(Terrain(2, 2), kSeed, std::move(noOrders));
    CHECK(loadState(bytes, plain) == ReadError::InvalidValue);
    kr::data::HouseTypeTable oneOutput = types;
    oneOutput.types[0].outputs.pop_back();
    World narrow(Terrain(2, 2), kSeed, std::move(oneOutput));
    CHECK(loadState(bytes, narrow) == ReadError::InvalidValue);
}
