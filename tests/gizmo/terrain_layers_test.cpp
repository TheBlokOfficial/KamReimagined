#include <kr/data/house_types.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/gizmo/registry.hpp>
#include <kr/sim/build_query.hpp>
#include <kr/sim/passability.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/walk_connect.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <string_view>

namespace {

    constexpr std::uint8_t kBlocker = 1;

    kr::render::MapDrawList composed(std::string_view id, const kr::sim::Terrain& terrain,
                                     const kr::sim::PassabilityCache* passability = nullptr,
                                     float pixelsPerTile = 32.0F) {
        kr::gizmo::Registry registry = kr::gizmo::makeStandardRegistry();
        REQUIRE(registry.setEnabled(id, true));
        kr::render::MapDrawList list;
        kr::gizmo::compose(registry, {&terrain, passability, nullptr},
                           {0, 0, terrain.width(), terrain.height()}, pixelsPerTile, list);
        return list;
    }

}

TEST_CASE("walk areas and blocked diagonals follow the passability cache", "[gizmo]") {
    const auto kinds = kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
    REQUIRE(kinds.ok());
    std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
    objects[kBlocker].diagonalBlocked = true;
    // A strip of water splits the map into two walk areas.
    kr::sim::Terrain terrain(8, 8);
    for (std::int32_t y = 0; y <= 8; ++y) {
        terrain.setVertexKind(4, y, kr::sim::TerrainKind::Water);
    }
    terrain.setTileObject(2, 3, kBlocker);
    kr::sim::PassabilityCache cache;
    cache.rebuild(terrain, {kinds.table, objects});

    const auto areas = composed("passability.walk_areas", terrain, &cache);
    CHECK(areas.field.colours[0].a != 0);
    CHECK(areas.field.colours[3].a == 0);
    CHECK_FALSE(areas.field.colours[0] == areas.field.colours[7]);

    const auto diagonals = composed("passability.diagonals", terrain, &cache);
    REQUIRE_FALSE(diagonals.marks.empty());
    CHECK(std::ranges::all_of(diagonals.marks, [](const kr::render::MapMark& mark) {
        return mark.at == kr::render::MapPoint{2 * 256, 3 * 256};
    }));
}

TEST_CASE("the steepness layer agrees with where the simulation lets units walk and houses stand",
          "[gizmo]") {
    const auto kinds = kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
    REQUIRE(kinds.ok());
    const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
    // A 3x3 house: anchored at (10, 10) it covers the tiles 8..10 on both axes.
    kr::data::HousePlan plan{};
    for (std::size_t row = 1; row < 4; ++row) {
        for (std::size_t column = 0; column < 3; ++column) {
            plan[row][column] = kr::data::HousePlanTile::House;
        }
    }
    plan[3][1] = kr::data::HousePlanTile::Entrance;
    kr::data::HouseTypeTable houses;
    houses.types.push_back({.id = 0, .key = "sawmill", .scriptId = 0, .plan = plan});
    kr::data::FieldStages stages;
    stages.corn.resize(1);
    kr::gizmo::Registry registry = kr::gizmo::makeStandardRegistry();
    REQUIRE(registry.setEnabled("terrain.steepness", true));
    const auto layer = std::ranges::find(registry.layers(), "terrain.steepness",
                                         [](const auto& entry) { return entry->info().id; });
    const kr::render::Rgba8 noWalk = (*layer)->info().legend[1].colour;

    // One raised vertex in the middle of flat grass, from level to a cliff: the asymmetric rule gives the
    // four tiles around it different limits.
    int houseRefused = 0;
    int walkRefused = 0;
    for (int height = 0; height <= kr::sim::Terrain::kMaxHeight; ++height) {
        kr::sim::Terrain terrain(24, 24);
        terrain.setVertexHeight(9, 9, static_cast<std::uint8_t>(height));
        const kr::sim::World world(terrain, 7, houses, {}, {kinds.table, objects}, {}, {}, stages);
        const kr::gizmo::Source source{&world.terrain()};

        bool anyTinted = false;
        for (std::int32_t y = 8; y <= 10; ++y) {
            for (std::int32_t x = 8; x <= 10; ++x) {
                const kr::render::Rgba8 tint = kr::gizmo::composeTile(registry, source, {x, y});
                anyTinted = anyTinted || tint.a != 0;
                const bool walk = world.passability().passable(x, y, kr::sim::Passability::Walk);
                CHECK((tint == noWalk) == !walk);
                walkRefused += walk ? 0 : 1;
            }
        }
        const bool houseFits = kr::sim::checkHousePlan(world, {}, 0, 0, 10, 10).valid;
        CHECK(houseFits == !anyTinted);
        houseRefused += houseFits ? 0 : 1;
    }
    // The sweep reached both limits.
    CHECK(houseRefused > 0);
    CHECK(walkRefused > 0);
}

TEST_CASE("a minimap tile takes only the layers that belong on a minimap", "[gizmo]") {
    class Solid final : public kr::gizmo::Layer {
    public:
        Solid(std::string_view id, bool minimap, kr::render::Rgba8 colour)
            : m_info{id, id, "test", kr::gizmo::kNeedsTerrain, minimap}, m_colour(colour) {}
        const kr::gizmo::LayerInfo& info() const noexcept override { return m_info; }
        kr::render::Rgba8 tileColour(const kr::gizmo::Source&, kr::sim::TilePos) const override {
            return m_colour;
        }

    private:
        kr::gizmo::LayerInfo m_info;
        kr::render::Rgba8 m_colour;
    };
    constexpr kr::render::Rgba8 kShown{200, 0, 0, 100};
    constexpr kr::render::Rgba8 kKeptOff{0, 200, 0, 255};
    kr::gizmo::Registry registry;
    registry.add(std::make_unique<Solid>("shown", true, kShown));
    registry.add(std::make_unique<Solid>("kept_off", false, kKeptOff));
    registry.setEnabled("shown", true);
    registry.setEnabled("kept_off", true);
    const kr::sim::Terrain terrain(4, 4);

    CHECK(kr::gizmo::composeMinimapTile(registry, {&terrain, nullptr, nullptr}, {0, 0}) == kShown);
}

TEST_CASE("the terrain layers read tiles and vertices", "[gizmo]") {
    kr::sim::Terrain terrain(4, 4);
    terrain.setTileLock(1, 2, kr::sim::TileLock::House);
    terrain.setVertexHeight(0, 0, 200);

    const auto locks = composed("tiles.locks", terrain);
    CHECK(locks.field.colours[2 * 4 + 1].a != 0);
    CHECK(locks.field.colours[0].a == 0);

    // Only the tile with the raised corner differs from flat ground.
    const auto height = composed("terrain.height", terrain);
    CHECK_FALSE(height.field.colours[0] == height.field.colours[1]);
    CHECK(height.field.colours[1] == height.field.colours[15]);

    // Every vertex, the map's far edge included.
    const auto kind = composed("terrain.kind", terrain);
    CHECK(std::ranges::any_of(kind.marks, [](const kr::render::MapMark& mark) {
        return mark.at == kr::render::MapPoint{4 * 256, 4 * 256};
    }));
    CHECK(composed("terrain.kind", terrain, nullptr, 4.0F).marks.empty());
    CHECK(composed("terrain.grid", terrain).lines.size() == 10);
}
