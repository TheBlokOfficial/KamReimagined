#include <kr/data/house_types.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/map_object_rules.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/sim/build_query.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>

// The placement query (economy-g2-construction.md P6, P7, P9, P10, P13). Scenarios cannot express placement
// before G2-4 adds the plan command, so the world is built by hand.

using kr::sim::BuildQueryInputs;
using kr::sim::FieldKind;
using kr::sim::HeightScale;
using kr::sim::HousePlanCheck;
using kr::sim::MarkerKind;
using kr::sim::PlanKind;
using kr::sim::PlanOnTile;
using kr::sim::Terrain;
using kr::sim::TilePos;
using kr::sim::World;

namespace {

    constexpr std::uint64_t kSeed = 7; // a fixed match seed
    constexpr std::uint8_t kHouse = 0;
    constexpr std::uint8_t kMine = 1;
    constexpr std::uint8_t kRemovableBlocker = 10; // allBlocked and canBeRemoved, as a tree
    constexpr std::uint8_t kFixedObject = 11;      // neither

    // A 3x3 house, anchor (x, y) covering x-2..x, y-2..y, its entrance at (x-1, y); type 1 is a mine of it.
    kr::data::HouseTypeTable houseTypes() {
        kr::data::HousePlan plan{};
        for (std::size_t row = 1; row < 4; ++row) {
            for (std::size_t column = 0; column < 3; ++column) {
                plan[row][column] = kr::data::HousePlanTile::House;
            }
        }
        plan[3][1] = kr::data::HousePlanTile::Entrance;
        kr::data::HouseTypeTable table;
        table.types.push_back({.id = kHouse, .key = "sawmill", .scriptId = 0, .plan = plan});
        table.types.push_back(
            {.id = kMine, .key = "iron_mine", .scriptId = 1, .plan = plan, .mine = kr::data::MineKind::Iron});
        return table;
    }

    // Per-id object values are unverified (economy-g2-construction.md §11.2): set synthetically.
    kr::sim::PassabilityRules passabilityRules() {
        const auto kinds =
            kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
        REQUIRE(kinds.ok());
        std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        objects[kRemovableBlocker].allBlocked = true;
        objects[kRemovableBlocker].canBeRemoved = true;
        return {kinds.table, objects};
    }

    World makeWorld(Terrain terrain = Terrain(24, 24)) {
        kr::data::FieldStages stages;
        stages.corn.resize(1);
        return World(std::move(terrain), kSeed, houseTypes(), {}, passabilityRules(), {}, {}, stages);
    }

    // One plan on one tile, for the plan index G2-4 brings.
    class OnePlan final : public BuildQueryInputs {
    public:
        OnePlan(TilePos tile, PlanOnTile plan) : m_tile(tile), m_plan{plan} {}

        [[nodiscard]] std::span<const PlanOnTile> plansAt(TilePos tile) const noexcept override {
            return tile == m_tile ? std::span<const PlanOnTile>(m_plan) : std::span<const PlanOnTile>();
        }

    private:
        TilePos m_tile;
        std::array<PlanOnTile, 1> m_plan;
    };

    std::optional<MarkerKind> markAt(const HousePlanCheck& check, TilePos tile) {
        const auto marks = check.markers();
        const auto found = std::ranges::find(marks, tile, &kr::sim::PlacementMarker::tile);
        return found == marks.end() ? std::nullopt : std::optional<MarkerKind>(found->kind);
    }

}

TEST_CASE("slopes allow twice the limit on the right side and the anti-diagonal only", "[sim][build]") {
    // P6: corners NW, NE, SE, SW in Remake units; houses 18, walking 25.
    CHECK(kr::sim::slopeBelow({17, 0, 0, 0}, HeightScale::Remake, 18));
    CHECK_FALSE(kr::sim::slopeBelow({18, 0, 0, 0}, HeightScale::Remake, 18));
    CHECK(kr::sim::slopeBelow({18, 0, 0, 0}, HeightScale::Remake, 25));
    CHECK(kr::sim::slopeBelow({17, 34, 0, 0}, HeightScale::Remake, 18));        // NE-SE and NE-SW 34 < 36
    CHECK_FALSE(kr::sim::slopeBelow({34, 17, 0, 17}, HeightScale::Remake, 18)); // NW-SE 34, a narrow pair
    // Terrain heights 29 and 31 are Remake 17 and 18: one raised vertex decides a house on the tile below.
    Terrain terrain(24, 24);
    terrain.setVertexHeight(9, 9, 29);
    CHECK(kr::sim::checkHousePlan(makeWorld(terrain), {}, 0, kHouse, 10, 10).valid);
    terrain.setVertexHeight(9, 9, 31);
    CHECK_FALSE(kr::sim::checkHousePlan(makeWorld(terrain), {}, 0, kHouse, 10, 10).valid);
}

TEST_CASE("a house keeps one tile inside the map edge, a road none", "[sim][build]") {
    const World world = makeWorld();
    const HousePlanCheck atEdge = kr::sim::checkHousePlan(world, {}, 0, kHouse, 2, 10); // x = 0..2
    CHECK_FALSE(atEdge.valid);
    CHECK(markAt(atEdge, {0, 9}) == MarkerKind::Block);
    CHECK(markAt(atEdge, {1, 9}) == MarkerKind::Outline);
    const HousePlanCheck inside = kr::sim::checkHousePlan(world, {}, 0, kHouse, 3, 10); // x = 1..3
    CHECK(inside.valid);
    CHECK(inside.markers().size() == 9);
    CHECK(markAt(inside, {2, 10}) == MarkerKind::Entrance);
    CHECK(kr::sim::checkHousePlan(world, {}, 0, kHouse, 22, 22).valid); // up to x, y = 22 = width - 2
    CHECK_FALSE(kr::sim::checkHousePlan(world, {}, 0, kHouse, 23, 10).valid);
    CHECK(kr::sim::canPlanField(world, {}, 0, {0, 0}, PlanKind::Road));
    CHECK(kr::sim::canPlanField(world, {}, 0, {23, 23}, PlanKind::Road));
}

TEST_CASE("a failing tile blocks the house locks around it and the first block mark wins", "[sim][build]") {
    World world = makeWorld();
    REQUIRE_FALSE(world.insertBuiltHouse(kHouse, 0, 6, 6).empty());    // House lock on x, y = 4..6
    CHECK(kr::sim::checkHousePlan(world, {}, 0, kHouse, 10, 6).valid); // x = 8..10: 7 is free

    const HousePlanCheck next = kr::sim::checkHousePlan(world, {}, 0, kHouse, 9, 6); // x = 7..9
    CHECK_FALSE(next.valid);
    for (std::int32_t y = 4; y <= 6; ++y) {
        CHECK(markAt(next, {6, y}) == MarkerKind::Block);
        CHECK(markAt(next, {7, y}) == MarkerKind::Block);
    }
    CHECK_FALSE(markAt(next, {6, 3}).has_value());
    CHECK(markAt(next, {8, 6}) == MarkerKind::Entrance);

    // Over the house: (5, 5) fails before the entrance (6, 6) and marks it Block first.
    const HousePlanCheck over = kr::sim::checkHousePlan(world, {}, 0, kHouse, 7, 6);
    CHECK(markAt(over, {6, 6}) == MarkerKind::Block);
    // No ore: every tile fails as a mine tile.
    const HousePlanCheck mine = kr::sim::checkHousePlan(world, {}, 0, kMine, 16, 16);
    CHECK_FALSE(mine.valid);
    CHECK(markAt(mine, {14, 15}) == MarkerKind::BlockMine);
    CHECK(markAt(mine, {15, 16}) == MarkerKind::BlockEntrance);
}

TEST_CASE("an iron mine needs iron ore on every footprint tile, not house ground", "[sim][build]") {
    // P8: anchor (10, 10) covers x, y = 8..10, its entrance (9, 10).
    Terrain terrain(24, 24);
    for (std::int32_t y = 8; y <= 10; ++y) {
        for (std::int32_t x = 8; x <= 10; ++x) {
            terrain.setMineSite(x, y, kr::sim::kMineSiteIron);
        }
    }
    terrain.setVertexHeight(9, 9, 40); // Remake 23: too steep for a house, not for a mine
    CHECK(kr::sim::checkHousePlan(makeWorld(terrain), {}, 0, kMine, 10, 10).valid);
    CHECK_FALSE(kr::sim::checkHousePlan(makeWorld(terrain), {}, 0, kHouse, 10, 10).valid);

    terrain.setMineSite(8, 9, kr::sim::kMineSiteGold); // gold ore does not serve an iron mine
    const HousePlanCheck missing = kr::sim::checkHousePlan(makeWorld(terrain), {}, 0, kMine, 10, 10);
    CHECK_FALSE(missing.valid);
    CHECK(markAt(missing, {8, 9}) == MarkerKind::BlockMine);
    CHECK(markAt(missing, {8, 10}) == MarkerKind::Outline);
    CHECK(markAt(missing, {9, 10}) == MarkerKind::Entrance);
}

TEST_CASE("own and allied plans replace the terrain marks, a non-ally's do not", "[sim][build]") {
    World world = makeWorld();
    const OnePlan road({9, 10}, {.kind = PlanKind::Road, .hand = 1}); // on the entrance of anchor (10, 10)
    CHECK(kr::sim::checkHousePlan(world, road, 0, kHouse, 10, 10).valid);
    world.setAlliance(0, 1, kr::sim::Alliance::Ally);
    const HousePlanCheck allied = kr::sim::checkHousePlan(world, road, 0, kHouse, 10, 10);
    CHECK_FALSE(allied.valid);
    CHECK(markAt(allied, {9, 10}) == MarkerKind::BlockEntrance);
    CHECK_FALSE(kr::sim::canPlanField(world, road, 0, {9, 10}, PlanKind::Corn));

    const OnePlan house({11, 9}, {.kind = PlanKind::House, .hand = 0}); // right of the footprint
    const HousePlanCheck gap = kr::sim::checkHousePlan(world, house, 0, kHouse, 10, 10);
    CHECK_FALSE(gap.valid);
    CHECK(markAt(gap, {11, 9}) == MarkerKind::Block);
    CHECK(markAt(gap, {10, 9}) == MarkerKind::Block);
    CHECK(markAt(gap, {9, 9}) == MarkerKind::Outline);
}

TEST_CASE("field plans refuse fields, blocking objects and roads", "[sim][build]") {
    Terrain terrain(24, 24);
    terrain.setTileObject(12, 12, kRemovableBlocker);
    terrain.setTileObject(16, 12, kFixedObject);
    terrain.setTileOverlay(5, 8, kr::sim::TileOverlay::Road);
    World world = makeWorld(terrain);
    REQUIRE(world.insertMissionField({5, 5}, FieldKind::Corn, 0));

    CHECK_FALSE(kr::sim::canPlanField(world, {}, 0, {5, 5}, PlanKind::Corn));
    CHECK_FALSE(kr::sim::canPlanField(world, {}, 0, {5, 5}, PlanKind::Wine));
    CHECK(kr::sim::canPlanField(world, {}, 0, {5, 5}, PlanKind::Road)); // a road may replace a field (P15)
    CHECK(kr::sim::canPlanField(world, {}, 0, {6, 5}, PlanKind::Corn));
    CHECK_FALSE(kr::sim::canPlanField(world, {}, 0, {5, 8}, PlanKind::Road));
    CHECK_FALSE(kr::sim::canPlanField(world, {}, 0, {12, 12}, PlanKind::Road));
    CHECK_FALSE(kr::sim::canPlanField(world, {}, 0, {12, 12}, PlanKind::Corn));
    CHECK(kr::sim::checkHousePlan(world, {}, 0, kHouse, 13, 13).valid); // removable: a house may cover it
    CHECK(kr::sim::canPlanField(world, {}, 0, {16, 12}, PlanKind::Road));
    CHECK_FALSE(kr::sim::checkHousePlan(world, {}, 0, kHouse, 17, 13).valid);
    CHECK_FALSE(kr::sim::checkHousePlan(world, {}, 0, kHouse, 7, 6).valid); // over the corn field
}

// Hand house locks (K1-K3). Scenario files cannot express locks yet (no lock field, no unlocked
// expectation), so the world is built by hand.
TEST_CASE("a house unlocks the types it releases for its owner, and lock modes override", "[sim][build]") {
    constexpr std::uint8_t kSchool = 2;
    kr::data::HouseTypeTable types = houseTypes();
    types.types.push_back(types.types[kHouse]);
    types.types[kSchool].id = kSchool;
    types.types[kSchool].key = "school";
    types.types[kSchool].releasedBy = kHouse;
    World world(Terrain(24, 24), kSeed, std::move(types), {}, passabilityRules(), {}, {}, {});

    CHECK(world.houseUnlocked(1, kHouse));
    CHECK_FALSE(world.houseUnlocked(0, kSchool));
    CHECK_FALSE(kr::sim::checkHousePlan(world, {}, 0, kSchool, 10, 10).valid);
    REQUIRE_FALSE(world.insertBuiltHouse(kHouse, 0, 20, 20).empty());
    CHECK(kr::sim::checkHousePlan(world, {}, 0, kSchool, 10, 10).valid);
    CHECK_FALSE(world.houseUnlocked(1, kSchool)); // the owner only

    world.setHouseLock(0, kSchool, kr::sim::HouseLock::Blocked);
    world.setHouseLock(1, kSchool, kr::sim::HouseLock::Granted);
    CHECK_FALSE(world.houseUnlocked(0, kSchool));
    CHECK(world.houseUnlocked(1, kSchool));
    world.releaseAllHouses(0);
    CHECK(world.houseUnlocked(0, kSchool));
    CHECK_FALSE(world.houseUnlocked(kr::sim::kMaxPlayers, kHouse));
}

// ADR-0026 rules; scenario files cannot express them before H3.
TEST_CASE("an unlock rule sets the lock when its house is completed, for its hand only", "[sim][build]") {
    constexpr std::uint8_t kSchool = 2;
    kr::data::HouseTypeTable types = houseTypes();
    types.types.push_back(types.types[kHouse]);
    types.types[kSchool].id = kSchool;
    types.types[kSchool].key = "school";
    types.types[kSchool].releasedBy = kHouse;
    World world(Terrain(24, 24), kSeed, std::move(types), {}, passabilityRules(), {}, {}, {});
    world.setHouseLock(0, kMine, kr::sim::HouseLock::Blocked);
    world.setHouseLock(1, kMine, kr::sim::HouseLock::Blocked);
    world.setUnlockRule(0, kHouse, kMine, kr::sim::HouseLock::Granted);
    world.setUnlockRule(1, kHouse, kMine, kr::sim::HouseLock::Default);
    world.setUnlockRule(0, kHouse, kSchool, kr::sim::HouseLock::Default); // Default leaves a Default alone
    world.setUnlockRule(0, kHouse, kSchool, kr::sim::HouseLock::Blocked); // ignored: rules only open

    REQUIRE_FALSE(world.insertBuiltHouse(kHouse, 0, 20, 20).empty());
    CHECK(world.houseLock(0, kMine) == kr::sim::HouseLock::Granted);
    CHECK(world.houseUnlocked(0, kMine));
    CHECK(world.houseLock(0, kSchool) == kr::sim::HouseLock::Default);
    CHECK(world.houseUnlocked(0, kSchool)); // the releasedBy chain still applies
    CHECK(world.houseLock(1, kMine) == kr::sim::HouseLock::Blocked);

    REQUIRE_FALSE(world.insertBuiltHouse(kHouse, 1, 10, 10).empty());
    CHECK(world.houseLock(1, kMine) == kr::sim::HouseLock::Default);
    CHECK(world.houseUnlocked(1, kMine));
    CHECK(world.houseLock(kr::sim::kMaxPlayers, kMine) == kr::sim::HouseLock::Default);
}
