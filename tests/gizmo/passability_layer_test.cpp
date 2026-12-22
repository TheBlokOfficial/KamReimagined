#include <kr/core/state_hasher.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/gizmo/registry.hpp>
#include <kr/sim/passability.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/walk_connect.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <string>
#include <utility>

namespace {

    kr::sim::PassabilityRules testRules() {
        const auto kinds =
            kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
        REQUIRE(kinds.ok());
        const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        return {kinds.table, objects};
    }

    // Grass with water on the tiles around vertex (4, 4).
    kr::sim::Terrain pondTerrain() {
        kr::sim::Terrain terrain(8, 8);
        for (std::int32_t y = 3; y <= 5; ++y) {
            for (std::int32_t x = 3; x <= 5; ++x) {
                terrain.setVertexKind(x, y, kr::sim::TerrainKind::Water);
            }
        }
        return terrain;
    }

}

TEST_CASE("the walk layer tints passable and impassable tiles differently", "[gizmo]") {
    const kr::sim::Terrain terrain = pondTerrain();
    kr::sim::PassabilityCache cache;
    cache.rebuild(terrain, testRules());
    REQUIRE(cache.passable(0, 0, kr::sim::Passability::Walk));
    REQUIRE_FALSE(cache.passable(3, 3, kr::sim::Passability::Walk));
    kr::gizmo::Registry registry = kr::gizmo::makeStandardRegistry();
    REQUIRE(registry.setEnabled("passability.walk", true));

    kr::render::MapDrawList list;
    kr::gizmo::compose(registry, {&terrain, &cache, nullptr}, {-2, -2, 20, 20}, 32.0F, list);

    REQUIRE(list.field.rect == kr::render::TileRect{0, 0, 8, 8});
    REQUIRE(list.field.colours.size() == 64);
    const kr::render::Rgba8 grass = list.field.colours[0];
    const kr::render::Rgba8 water = list.field.colours[3 * 8 + 3];
    CHECK(grass.a != 0);
    CHECK(water.a != 0);
    CHECK_FALSE(grass == water);

    // A source that lacks what the layer needs composes nothing, also over an earlier result.
    kr::gizmo::compose(registry, {&terrain, nullptr, nullptr}, {0, 0, 8, 8}, 32.0F, list);
    CHECK(list.field.rect.empty());
    CHECK(list.field.colours.empty());
}

TEST_CASE("composing every layer leaves the world's state unchanged", "[gizmo]") {
    const kr::sim::World world(pondTerrain(), 1, {}, {}, testRules());
    kr::gizmo::Registry registry = kr::gizmo::makeStandardRegistry();
    for (const auto& layer : registry.layers()) {
        REQUIRE(registry.setEnabled(layer->info().id, true));
    }
    const auto hash = [&world] {
        kr::core::StateHasher hasher;
        world.hashState(hasher);
        return hasher.value();
    };
    const std::uint64_t before = hash();

    kr::render::MapDrawList list;
    kr::gizmo::compose(registry, {&world.terrain(), &world.passability(), &world}, {0, 0, 8, 8}, 32.0F, list);

    CHECK(list.field.colours.size() == 64);
    CHECK(hash() == before);
}
