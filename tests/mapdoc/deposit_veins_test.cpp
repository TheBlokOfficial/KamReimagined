#include "mapdoc_support.hpp"

#include <kr/mapdoc/deposit_veins.hpp>

using namespace kr;
using namespace kr::mapdoc;

namespace {

    using Found = std::vector<std::pair<VeinResource, std::int32_t>>;

    Found found(const DisplayWorld& display) {
        Found veins;
        for (const DepositVein& vein : depositVeins(display.world())) {
            veins.emplace_back(vein.resource, vein.amount);
        }
        return veins;
    }

}

TEST_CASE("Deposit veins add up what can be dug, joined across corners", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    content::MapDocument map = testing::furnishedMap();
    const auto put = [&map](std::int32_t x, std::int32_t y, data::DepositResource resource,
                            std::uint8_t stage) {
        map.map.terrain.setDeposit(
            x, y, sim::encodeDeposit({.resource = resource, .stage = stage, .exhausted = stage == 0}));
    };
    // Stone beside iron, the iron going on diagonally, with a spent tile between it and a lone one.
    put(5, 20, data::DepositResource::Stone, 2);
    put(5, 21, data::DepositResource::Stone, 3);
    put(6, 20, data::DepositResource::Iron, 4);
    put(7, 21, data::DepositResource::Iron, 1);
    put(8, 21, data::DepositResource::Iron, 0);
    put(9, 21, data::DepositResource::Iron, 5);

    EditorDocument document(std::move(map), testing::rules());
    DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());

    // A quarry gets three stones from one stage.
    const Found before{{VeinResource::Stone, 15}, {VeinResource::Iron, 5}};
    CHECK(found(display) == before);

    Stroke& stroke = document.beginStroke();
    paint(stroke, display.world(), KindBrush{.kind = sim::TerrainKind::Gold},
          {.shape = Shape::Square, .size = 3}, {22, 25}, 0, false);
    display.mirror(document.data(), stroke.takeChange());
    document.endStroke();
    display.settle();
    CHECK(found(display) != before);

    const std::optional<Change> undone = document.undo();
    REQUIRE(undone);
    display.mirror(document.data(), *undone);
    display.settle();
    CHECK(found(display) == before);
}
