#include "mapdoc_support.hpp"

#include <kr/mapdoc/display_world.hpp>
#include <kr/mapdoc/validate.hpp>

#include <functional>
#include <string_view>
#include <vector>

using namespace kr;
using namespace kr::mapdoc;

namespace {

    std::uint8_t houseId(std::string_view key) {
        const auto& types = testing::gameData().sim.houseTypes.types;
        return std::ranges::find(types, key, &data::HouseTypeDefinition::key)->id;
    }

    sim::UnitType unit(std::string_view key) {
        const auto& types = testing::gameData().sim.unitDefinitions.types.types;
        return static_cast<sim::UnitType>(std::ranges::find(types, key, &data::UnitTypeDefinition::key)->id);
    }

    std::uint8_t treeObject() {
        std::uint8_t object = 0;
        while (testing::gameData().sim.treeRules.startAge(object) == 0) {
            ++object;
        }
        return object;
    }

    void addPlayer(content::MapDocument& document, std::uint8_t player, std::int32_t x) {
        document.map.centerScreens[player] = sim::TilePos{x, 12};
        document.map.houses.push_back({.type = houseId("store"), .owner = player, .x = x, .y = 12});
    }

    content::MapDocument cleanMap() {
        content::MapDocument document = EditorDocument::flat(32, 32, testing::rules()).data();
        document.meta.locations = {{.human = true}};
        addPlayer(document, 0, 8);
        return document;
    }

    void flood(content::MapDocument& document, std::int32_t x, std::int32_t y) {
        for (const auto& [dx, dy] : {std::pair{0, 0}, {1, 0}, {0, 1}, {1, 1}}) {
            document.map.terrain.setVertexKind(x + dx, y + dy, sim::TerrainKind::Water);
        }
    }

    struct Case {
        std::string_view name;
        std::function<void(content::MapDocument&)> spoil;
        std::vector<ProblemKind> expected;
    };

}

TEST_CASE("Each fault of a map is reported as its problem, and a sound map has none", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    using Map = content::MapDocument;
    using Kind = ProblemKind;
    const std::vector<Case> cases{
        {"sound", [](Map&) {}, {}},
        {"no human", [](Map& d) { d.meta.locations[0] = {.classicAi = true}; }, {Kind::NoHumanPlayer}},
        {"no start", [](Map& d) { d.map.centerScreens[0].reset(); }, {Kind::NoStart}},
        {"nothing owned", [](Map& d) { d.map.houses.clear(); }, {Kind::NothingOwned}},
        {"cut off",
         [](Map& d) {
             d.meta.locations.push_back({.human = true});
             addPlayer(d, 1, 24);
             for (std::int32_t y = 0; y < 32; ++y) {
                 flood(d, 16, y);
             }
         },
         {Kind::CutOff, Kind::CutOff}},
        {"house", [](Map& d) { d.map.terrain.setVertexKind(8, 11, sim::TerrainKind::Water); }, {Kind::House}},
        // Hand-drawn tiles of imported maps: the picture, not the corners under it, is what stands there.
        {"house on a picture over water",
         [](Map& d) {
             d.map.terrain.setVertexKind(8, 11, sim::TerrainKind::Water);
             for (std::int32_t y = 10; y <= 11; ++y) {
                 for (std::int32_t x = 7; x <= 8; ++x) {
                     d.map.terrain.setTileBase(x, y, sim::encodeTileBase({false, sim::kKindWalkable}));
                 }
             }
         },
         {}},
        {"road",
         [](Map& d) {
             d.map.terrain.setTileOverlay(20, 20, sim::TileOverlay::Road);
             d.map.terrain.setTileOverlay(21, 21, sim::TileOverlay::Road);
             flood(d, 20, 20);
             flood(d, 21, 21);
         },
         {Kind::Road}},
        {"field",
         [](Map& d) {
             d.map.fields.push_back({.tile = {20, 20}});
             flood(d, 20, 20);
         },
         {Kind::Field}},
        {"computer without a start",
         [](Map& d) {
             d.meta.locations.push_back({.classicAi = true});
             addPlayer(d, 1, 24);
             d.map.centerScreens[1].reset();
         },
         {}},
        // Good maps have all of this: ground nothing can be built or planted on is no fault by itself.
        {"house, road and tree on ice",
         [](Map& d) {
             for (std::int32_t y = 8; y < 24; ++y) {
                 for (std::int32_t x = 4; x < 24; ++x) {
                     d.map.terrain.setVertexKind(x, y, sim::TerrainKind::Ice);
                 }
             }
             d.map.terrain.setTileOverlay(20, 20, sim::TileOverlay::Road);
             d.map.terrain.setTileObject(21, 21, treeObject());
         },
         {}},
        {"tree on the shore",
         [](Map& d) {
             d.map.terrain.setTileObject(20, 20, treeObject());
             d.map.terrain.setVertexKind(20, 20, sim::TerrainKind::Water);
         },
         {}},
        {"tree",
         [](Map& d) {
             d.map.terrain.setTileObject(20, 20, treeObject());
             flood(d, 20, 20);
         },
         {Kind::Tree}},
        {"crab on a road on the beach",
         [](Map& d) {
             for (std::int32_t y = 20; y <= 21; ++y) {
                 for (std::int32_t x = 20; x <= 21; ++x) {
                     d.map.terrain.setVertexKind(x, y, sim::TerrainKind::Sand);
                 }
             }
             d.map.terrain.setTileOverlay(20, 20, sim::TileOverlay::Road);
             d.map.units.push_back({.command = 1, .type = unit("crab"), .tile = {20, 20}});
         },
         {}},
        {"unit",
         [](Map& d) {
             d.map.units.push_back({.command = 1, .type = unit("serf"), .tile = {20, 20}});
             flood(d, 20, 20);
         },
         {Kind::Unit}},
    };
    for (const Case& test : cases) {
        INFO(test.name);
        content::MapDocument document = cleanMap();
        test.spoil(document);
        const DisplayWorld display(document, testing::gameData().sim, content::testing::testLogger());
        std::vector<ProblemKind> found;
        for (const Problem& problem : checkMap(document, display.world())) {
            found.push_back(problem.kind);
        }
        CHECK(found == test.expected);
    }
}
