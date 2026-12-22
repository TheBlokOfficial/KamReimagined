#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/sim/ground_derive.hpp>
#include <kr/sim/terrain_state.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <string>
#include <vector>

using kr::data::DepositResource;
using kr::sim::Terrain;
using kr::sim::TerrainKind;
using kr::sim::TilePos;

namespace {

    kr::sim::PassabilityRules rules() {
        const auto kinds =
            kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
        REQUIRE(kinds.ok());
        const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        return {kinds.table, objects};
    }

    void setDeposit(Terrain& terrain, TilePos tile, DepositResource resource, std::uint8_t stage) {
        terrain.setDeposit(tile.x, tile.y, kr::sim::encodeDeposit({resource, stage, false}));
    }

}

TEST_CASE("The ground under stone is derived from the stone mined south to north and west to east",
          "[sim][stone]") {
    Terrain terrain(8, 8);
    // Two stone tiles side by side with different ground south of them, raised above it.
    for (std::int32_t y = 3; y <= 4; ++y) {
        for (std::int32_t x = 2; x <= 4; ++x) {
            terrain.setVertexKind(x, y, TerrainKind::Stone);
            terrain.setVertexHeight(x, y, static_cast<std::uint8_t>(60 + x * 7 + y));
        }
    }
    terrain.setVertexKind(2, 5, TerrainKind::Dirt);
    terrain.setVertexKind(3, 5, TerrainKind::Stone);
    terrain.setVertexKind(4, 5, TerrainKind::Snow);
    setDeposit(terrain, {2, 3}, DepositResource::Stone, 2);
    setDeposit(terrain, {3, 3}, DepositResource::Stone, 1);
    // Shares two vertices with the eastern stone tile.
    setDeposit(terrain, {4, 3}, DepositResource::Coal, 3);
    // In the bottom row, with no tile south of it to read the ground from.
    setDeposit(terrain, {0, 7}, DepositResource::Stone, 1);
    for (const auto [x, y] : std::array<std::array<std::int32_t, 2>, 4>{{{0, 7}, {1, 7}, {0, 8}, {1, 8}}}) {
        terrain.setVertexKind(x, y, TerrainKind::Stone);
    }

    const Terrain before = terrain;
    kr::sim::deriveGround(terrain, rules());

    CHECK(terrain.groundAt(2, 3) == TerrainKind::Dirt);
    CHECK(terrain.groundAt(3, 3) == TerrainKind::Snow); // shared: the tile mined last decides
    CHECK(terrain.groundAt(4, 3) == TerrainKind::Snow);
    CHECK(terrain.groundAt(2, 4) == TerrainKind::Dirt);
    CHECK(terrain.groundAt(3, 4) == TerrainKind::Snow);
    CHECK(terrain.groundAt(4, 4) == TerrainKind::Snow);
    CHECK(terrain.targetAt(2, 3) == 48);
    CHECK(terrain.targetAt(3, 3) == 41);
    CHECK(terrain.targetAt(4, 3) == 61);
    CHECK(terrain.targetAt(2, 4) == 48);
    CHECK(terrain.targetAt(3, 4) == 41);
    CHECK(terrain.targetAt(4, 4) == 61);
    CHECK(terrain.targetAt(3, 3) != terrain.heightAt(3, 3));
    CHECK(terrain.groundAt(5, 3) == TerrainKind::Dirt); // coal only
    CHECK(terrain.targetAt(5, 3) == terrain.heightAt(5, 3));
    CHECK(terrain.groundAt(0, 8) == TerrainKind::Grass);
    CHECK(terrain.groundAt(6, 6) == terrain.kindAt(6, 6));
    CHECK(std::ranges::equal(terrain.heights(), before.heights()));
    CHECK(std::ranges::equal(terrain.kinds(), before.kinds()));
    CHECK(std::ranges::equal(terrain.deposits(), before.deposits()));
}
