#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/game/fog_texture.hpp>
#include <kr/render/terrain_renderer.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using kr::game::buildFogVertices;
using kr::game::FogBuffers;
using kr::sim::Direction;
using kr::sim::FogMode;
using kr::sim::Terrain;
using kr::sim::World;

namespace {

    constexpr std::int32_t kWidth = 20;
    constexpr std::int32_t kHeight = 6;

    kr::sim::UnitDefinitions unitDefinitions() {
        kr::sim::UnitDefinitions definitions;
        kr::data::UnitTypeDefinition type;
        type.id = 0;
        type.key = "serf";
        definitions.types.types.push_back(type);
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.stats.resize(1);
        definitions.stats[0].sight = 2;
        definitions.stepTicks = {{10, 14, 7, 9}};
        definitions.interaction.push = 1000;
        return definitions;
    }

    const kr::sim::PassabilityRules& passabilityRules() {
        static const kr::sim::PassabilityRules rules = [] {
            const auto kinds = kr::data::readTerrainKinds(KR_TERRAIN_KINDS_PATH);
            REQUIRE(kinds.ok());
            const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
            return kr::sim::PassabilityRules(kinds.table, objects);
        }();
        return rules;
    }

    std::uint8_t levelAt(const FogBuffers& fog, std::int32_t vx, std::int32_t vy) {
        return fog.vertices[(static_cast<std::size_t>(vy) * (kWidth + 1) + static_cast<std::size_t>(vx)) * 2];
    }

}

// ADR-0029 S2: a serf of hand 0 walks 10 tiles east under dynamic fog, so its start is explored but out of
// sight, its surroundings visible and the far east unexplored.
TEST_CASE("Fog vertices take the lowest level of the on-map tiles that touch them", "[game][fog]") {
    World world(Terrain(kWidth, kHeight), 1, {}, unitDefinitions(), passabilityRules());
    const auto serf = world.insertUnit(kr::sim::UnitType{0}, 0, {2, 2}, Direction::E, 1000);
    REQUIRE_FALSE(serf.empty());
    world.startFog(FogMode::Dynamic);
    REQUIRE(world.walkUnit(serf, std::vector<Direction>(10, Direction::E)));
    for (int i = 0; i < 300; ++i) {
        world.tick();
    }
    const kr::sim::FogState& fog = world.fog();
    REQUIRE(fog.isVisible(0, {12, 2}));
    REQUIRE(fog.isExplored(0, {3, 2}));
    REQUIRE_FALSE(fog.isVisible(0, {3, 2}));
    REQUIRE_FALSE(fog.isExplored(0, {19, 5}));

    FogBuffers out;
    buildFogVertices(fog, 0, kWidth, kHeight, out);
    REQUIRE(out.vertices.size() == (kWidth + 1) * (kHeight + 1) * 2);
    REQUIRE(out.visibleTiles.size() == static_cast<std::size_t>(kWidth * kHeight));

    constexpr std::uint8_t kGrey = kr::render::kFogGreyLevel;
    CHECK(levelAt(out, 3, 2) == kGrey); // between explored tiles only: (2..3, 1..2)
    CHECK(levelAt(out, 12, 2) == 255);  // inside the sight
    CHECK(levelAt(out, 20, 6) == 0);    // the far corner: one unexplored tile
    CHECK(out.visibleTiles[2 * kWidth + 12] == 1);
    CHECK(out.visibleTiles[2 * kWidth + 3] == 0);
    CHECK(out.visibleTiles[5 * kWidth + 19] == 0);

    // A vertex is at a level only when every on-map tile around it is: 255 if all visible, grey if all
    // explored, else 0.
    for (std::int32_t vy = 0; vy <= kHeight; ++vy) {
        for (std::int32_t vx = 0; vx <= kWidth; ++vx) {
            std::uint8_t expected = 255;
            for (std::int32_t ty = vy - 1; ty <= vy; ++ty) {
                for (std::int32_t tx = vx - 1; tx <= vx; ++tx) {
                    if (tx < 0 || ty < 0 || tx >= kWidth || ty >= kHeight) {
                        continue;
                    }
                    if (fog.isVisible(0, {tx, ty})) {
                        continue;
                    }
                    expected = fog.isExplored(0, {tx, ty}) ? std::min(expected, kGrey) : std::uint8_t{0};
                }
            }
            REQUIRE(levelAt(out, vx, vy) == expected);
        }
    }
}
