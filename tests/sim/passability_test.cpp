#include <kr/data/deposit_table.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/sim/passability.hpp>
#include <kr/sim/terrain.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdint>
#include <string>

using kr::sim::HeightScale;
using kr::sim::Passability;
using kr::sim::PassabilityMask;
using kr::sim::TerrainKind;
using kr::sim::TileSurroundings;

namespace {

    constexpr std::uint8_t kBlockingObject = 10;
    constexpr std::uint8_t kDiagonalObject = 20;

    // Real kind flags from terrain_kinds.json, synthetic objects.
    kr::sim::PassabilityRules testRules() {
        const auto kinds =
            kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
        REQUIRE(kinds.ok());
        std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        objects[kBlockingObject].allBlocked = true;
        objects[kDiagonalObject].diagonalBlocked = true;
        return {kinds.table, objects};
    }

    constexpr PassabilityMask bits(std::initializer_list<Passability> passabilities) {
        PassabilityMask mask = 0;
        for (const Passability passability : passabilities) {
            mask = static_cast<PassabilityMask>(mask | kr::sim::passabilityBit(passability));
        }
        return mask;
    }

    constexpr std::uint8_t k(TerrainKind kind) {
        return static_cast<std::uint8_t>(kind);
    }

    TileSurroundings tileOf(TerrainKind nw, TerrainKind ne, TerrainKind se, TerrainKind sw) {
        TileSurroundings tile;
        tile.cornerKinds = {k(nw), k(ne), k(se), k(sw)};
        return tile;
    }

    TileSurroundings uniform(TerrainKind kind) {
        return tileOf(kind, kind, kind, kind);
    }

    const PassabilityMask kWalkWolf = bits({Passability::Walk, Passability::Wolf});

}

TEST_CASE("computePassability takes each flag from the kind", "[sim][passability]") {
    const auto rules = testRules();
    CHECK(computePassability(uniform(TerrainKind::Grass), rules) == kWalkWolf);
    CHECK(computePassability(uniform(TerrainKind::Water), rules) == bits({Passability::Fish}));
    CHECK(computePassability(uniform(TerrainKind::CoastSand), rules) ==
          bits({Passability::Walk, Passability::Crab}));
    CHECK(computePassability(uniform(TerrainKind::Sand), rules) == bits({Passability::Walk}));
    CHECK(computePassability(uniform(TerrainKind::Stone), rules) == 0);
    CHECK(computePassability(uniform(TerrainKind::Lava), rules) == 0);
    CHECK(computePassability(TileSurroundings{}, kr::sim::PassabilityRules{}) == 0);
}

TEST_CASE("computePassability applies KaM Remake's corner rule", "[sim][passability]") {
    const auto rules = testRules();
    using enum TerrainKind;
    CHECK(computePassability(tileOf(Grass, Grass, Grass, Water), rules) == kWalkWolf);
    CHECK(computePassability(tileOf(Water, Water, Water, Grass), rules) == bits({Passability::Fish}));
    // Two corners: the derived base is water (laid lowest), so neither walk nor fish.
    CHECK(computePassability(tileOf(Grass, Grass, Water, Water), rules) == 0);
    // A walkable base tile lets two corners walk; the other flags still need three.
    auto twoCorners = tileOf(Grass, Grass, Water, Water);
    twoCorners.base = kr::sim::TileBase{true, kr::sim::kKindWalkable};
    CHECK(computePassability(twoCorners, rules) == bits({Passability::Walk}));
    // A tile without layers asks only its base tile, whatever the corners.
    auto plain = tileOf(Water, Water, Water, Water);
    plain.base = kr::sim::TileBase{false, kr::sim::kKindWalkable | kr::sim::kKindSoil};
    CHECK(computePassability(plain, rules) == kWalkWolf);
    // Lava or abyss on one corner takes everything from a layered tile.
    CHECK(computePassability(tileOf(Grass, Grass, Grass, Lava), rules) == 0);
    CHECK(computePassability(tileOf(Water, Water, Water, Abyss), rules) == 0);
}

TEST_CASE("tileRoadable applies KaM Remake's strict corner rule", "[sim][passability]") {
    const auto rules = testRules();
    using enum TerrainKind;
    // A plain tile asks its base tile: the kind's own, or the override the import sets from the tile id.
    CHECK(tileRoadable(uniform(Grass), rules));
    CHECK_FALSE(tileRoadable(uniform(Sand), rules));
    CHECK_FALSE(tileRoadable(uniform(Ice), rules));
    auto plain = uniform(Sand);
    plain.base = kr::sim::TileBase{false, kr::sim::kKindWalkable | kr::sim::kKindRoadable};
    CHECK(tileRoadable(plain, rules));
    auto plainGrass = uniform(Grass);
    plainGrass.base = kr::sim::TileBase{false, kr::sim::kKindWalkable};
    CHECK_FALSE(tileRoadable(plainGrass, rules));
    // A layered tile needs three roadable corners; two do not suffice even on a roadable base.
    CHECK(tileRoadable(tileOf(Grass, Grass, Grass, Sand), rules));
    CHECK(tileRoadable(tileOf(Grass, Dirt, Grass, Stone), rules));
    auto twoCorners = tileOf(Grass, Grass, Sand, Sand);
    CHECK_FALSE(tileRoadable(twoCorners, rules));
    twoCorners.base = kr::sim::TileBase{true, kr::sim::kKindWalkable | kr::sim::kKindRoadable};
    CHECK_FALSE(tileRoadable(twoCorners, rules));
    // One water, swamp, ice, lava or abyss corner vetoes the three others.
    for (const TerrainKind veto : {GrassyWater, Swamp, Ice, Water, FastWater, Lava, Abyss}) {
        INFO(static_cast<int>(veto));
        CHECK_FALSE(tileRoadable(tileOf(Grass, Grass, Grass, veto), rules));
    }
}

TEST_CASE("computePassability: blocking objects stop all but fish", "[sim][passability]") {
    const auto rules = testRules();
    auto grass = uniform(TerrainKind::Grass);
    grass.object = kBlockingObject;
    CHECK(computePassability(grass, rules) == 0);
    grass.object = kDiagonalObject;
    CHECK(computePassability(grass, rules) == kWalkWolf);
    auto water = uniform(TerrainKind::Water);
    water.object = kBlockingObject;
    CHECK(computePassability(water, rules) == bits({Passability::Fish}));
    auto sand = uniform(TerrainKind::CoastSand);
    sand.object = kBlockingObject;
    CHECK(computePassability(sand, rules) == 0);
}

TEST_CASE("computePassability: roads stop crabs, fields stop crabs and wolves", "[sim][passability]") {
    const auto rules = testRules();
    auto sand = uniform(TerrainKind::CoastSand);
    sand.overlay = kr::sim::TileOverlay::Road;
    CHECK(computePassability(sand, rules) == bits({Passability::Walk, Passability::WalkRoad}));
    sand.overlay = kr::sim::TileOverlay::Dig4;
    CHECK(computePassability(sand, rules) == bits({Passability::Walk}));
    sand.overlay = kr::sim::TileOverlay::Dig3;
    CHECK(computePassability(sand, rules) == bits({Passability::Walk, Passability::Crab}));
    auto grass = uniform(TerrainKind::Grass);
    grass.overlay = kr::sim::TileOverlay::Road;
    CHECK(computePassability(grass, rules) == (kWalkWolf | bits({Passability::WalkRoad})));
    grass.cropField = true;
    CHECK(computePassability(grass, rules) == bits({Passability::Walk, Passability::WalkRoad}));
}

TEST_CASE("computePassability: a house lock takes every flag", "[sim][passability]") {
    const auto rules = testRules();
    auto water = uniform(TerrainKind::Water);
    water.lock = kr::sim::TileLock::House;
    CHECK(computePassability(water, rules) == 0);
    auto grass = uniform(TerrainKind::Grass);
    grass.lock = kr::sim::TileLock::House;
    CHECK(computePassability(grass, rules) == 0);
}

TEST_CASE("computePassability: a dug tile blocks like a house, fences and road or field work do not",
          "[sim][passability]") {
    using kr::sim::TileLock;
    const auto rules = testRules();
    auto road = uniform(TerrainKind::Grass);
    road.overlay = kr::sim::TileOverlay::Road;
    auto water = uniform(TerrainKind::Water);
    for (const TileLock lock : {TileLock::Fenced, TileLock::RoadWork, TileLock::FieldWork}) {
        road.lock = lock;
        water.lock = lock;
        CHECK(computePassability(road, rules) == (kWalkWolf | bits({Passability::WalkRoad})));
        CHECK(computePassability(water, rules) == bits({Passability::Fish}));
    }
    road.lock = TileLock::Digged;
    water.lock = TileLock::Digged;
    CHECK(computePassability(road, rules) == 0);
    CHECK(computePassability(water, rules) == 0);
}

TEST_CASE("Height threshold 25 compares exactly in both scales", "[sim][passability]") {
    // NW, NE, SE, SW. Terrain heights 41 and 42 go back to Remake 24 and 25.
    CHECK(kr::sim::heightAllowsWalking({0, 24, 24, 0}, HeightScale::Remake));
    CHECK_FALSE(kr::sim::heightAllowsWalking({0, 25, 25, 0}, HeightScale::Remake));
    CHECK(kr::sim::heightAllowsWalking({0, 41, 41, 0}, HeightScale::Terrain));
    CHECK_FALSE(kr::sim::heightAllowsWalking({0, 42, 42, 0}, HeightScale::Terrain));
    // Remake 1 and 26 (step 25) become 2 and 44 (step 42): still refused, as in the Remake.
    CHECK_FALSE(kr::sim::heightAllowsWalking({2, 44, 44, 2}, HeightScale::Terrain));
    // The NW-SE diagonal has the narrow threshold as well.
    CHECK(kr::sim::heightAllowsWalking({24, 24, 0, 24}, HeightScale::Remake));
    CHECK_FALSE(kr::sim::heightAllowsWalking({25, 25, 0, 25}, HeightScale::Remake));
    // The same slope judged in Remake units and in Terrain units.
    CHECK(kr::sim::heightAllowsWalking({100, 124, 124, 100}, HeightScale::Remake));
    CHECK(kr::sim::heightAllowsWalking({170, 210, 210, 170}, HeightScale::Terrain));

    const auto rules = testRules();
    auto steep = uniform(TerrainKind::Grass);
    steep.cornerHeights = {0, 30, 30, 0};
    steep.heightScale = HeightScale::Remake;
    CHECK(computePassability(steep, rules) == 0);
    steep.heightScale = HeightScale::Terrain;
    CHECK(computePassability(steep, rules) == kWalkWolf);
    auto steepWater = uniform(TerrainKind::Water);
    steepWater.cornerHeights = {0, 100, 0, 100};
    CHECK(computePassability(steepWater, rules) == bits({Passability::Fish}));
}

TEST_CASE("tileSurroundings reads the tile and its corner vertices", "[sim][passability]") {
    kr::sim::Terrain terrain(3, 3);
    terrain.setVertexKind(2, 1, TerrainKind::Water);
    terrain.setVertexHeight(1, 2, 200);
    terrain.setTileObject(1, 1, kBlockingObject);
    terrain.setTileOverlay(1, 1, kr::sim::TileOverlay::Road);
    terrain.setTileLock(1, 1, kr::sim::TileLock::House);
    const auto tile = kr::sim::tileSurroundings(terrain, 1, 1, HeightScale::Remake);
    CHECK(tile.cornerKinds == std::array<std::uint8_t, 4>{k(TerrainKind::Grass), k(TerrainKind::Water),
                                                          k(TerrainKind::Grass), k(TerrainKind::Grass)});
    CHECK(tile.cornerHeights == std::array<std::int32_t, 4>{0, 0, 0, 200});
    CHECK(tile.heightScale == HeightScale::Remake);
    CHECK(tile.object == kBlockingObject);
    CHECK(tile.overlay == kr::sim::TileOverlay::Road);
    CHECK(tile.lock == kr::sim::TileLock::House);
    CHECK_FALSE(tile.base.has_value());
}

TEST_CASE("Terrain's base override wins over the corners", "[sim][passability]") {
    const auto rules = testRules();
    kr::sim::Terrain terrain(2, 1);
    for (std::int32_t x = 0; x <= 2; ++x) {
        terrain.setVertexKind(x, 0, TerrainKind::Water);
        terrain.setVertexKind(x, 1, TerrainKind::Water);
    }
    const kr::sim::TileBase walkable{false, kr::sim::kKindWalkable};
    terrain.setTileBase(1, 0, kr::sim::encodeTileBase(walkable));
    CHECK(kr::sim::decodeTileBase(terrain.tileBaseAt(1, 0)) == walkable);
    CHECK_FALSE(kr::sim::decodeTileBase(terrain.tileBaseAt(0, 0)).has_value());
    CHECK(computePassability(kr::sim::tileSurroundings(terrain, 0, 0, HeightScale::Terrain), rules) ==
          bits({Passability::Fish}));
    CHECK(computePassability(kr::sim::tileSurroundings(terrain, 1, 0, HeightScale::Terrain), rules) ==
          bits({Passability::Walk}));
    const kr::sim::TileBase layered{true, kr::sim::kKindSoil | kr::sim::kKindSand};
    CHECK(kr::sim::decodeTileBase(kr::sim::encodeTileBase(layered)) == layered);
}

// economy-g3-production.md D1: a deposit tile takes its flags from deposits.json, not from its corners.
TEST_CASE("A deposit known to the rules replaces the tile's base", "[sim][passability]") {
    const auto kinds = kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
    REQUIRE(kinds.ok());
    const auto deposits =
        kr::data::readDeposits(std::string(KR_TERRAIN_ASSETS_DIR) + "/deposits.json", kinds.table);
    REQUIRE(deposits.ok());
    const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
    const kr::sim::PassabilityRules rules(kinds.table, objects, deposits.table);
    using kr::data::DepositResource;

    kr::sim::Terrain terrain(3, 1); // grass corners
    terrain.setDeposit(0, 0, kr::sim::encodeDeposit({DepositResource::Stone, 3, false}));
    terrain.setDeposit(1, 0, kr::sim::encodeDeposit({DepositResource::Coal, 3, false}));
    const auto at = [&](std::int32_t x) {
        return kr::sim::tileSurroundings(terrain, x, 0, HeightScale::Terrain);
    };
    CHECK(computePassability(at(0), rules) == 0);
    CHECK_FALSE(tileRoadable(at(0), rules));
    CHECK(computePassability(at(1), rules) == bits({Passability::Walk}));
    CHECK(tileRoadable(at(1), rules));
    CHECK(computePassability(at(2), rules) == kWalkWolf);
    // Rules without the table fall back to the corners.
    CHECK(computePassability(at(0), testRules()) == kWalkWolf);
}
TEST_CASE("remakeHeightOf inverts round(h * 17 / 10) on the whole Remake range", "[sim][passability]") {
    for (std::int32_t remake = 0; remake <= 150; ++remake) {
        const std::int32_t terrain = (remake * 17 + 5) / 10; // game::scaleMapHeight, half up
        CHECK(kr::sim::remakeHeightOf(terrain) == remake);
    }
    CHECK(kr::sim::remakeHeightOf(255) == 150);
}