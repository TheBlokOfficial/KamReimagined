#include "mapdoc_support.hpp"

#include <kr/core/state_hasher.hpp>

using namespace kr;
using namespace kr::mapdoc;

namespace {

    std::uint64_t stateHash(const sim::World& world) {
        core::StateHasher hasher;
        world.hashState(hasher);
        return hasher.value();
    }

}

TEST_CASE("A display world equals the world built from its document", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const content::MapDocument document = testing::furnishedMap();
    const DisplayWorld first(document, testing::gameData().sim, content::testing::testLogger());
    const DisplayWorld second(document, testing::gameData().sim, content::testing::testLogger());

    content::OriginalMap map = document.map;
    sim::World reference = content::buildWorld(map, testing::gameData().sim, content::kDefaultGeneratedSeed,
                                               content::testing::testLogger());
    for (std::size_t hand = 0; hand < content::kMaxPlayers; ++hand) {
        reference.releaseAllHouses(static_cast<std::uint8_t>(hand));
    }
    reference.commitTerrainEdits();

    CHECK(stateHash(first.world()) == stateHash(second.world()));
    CHECK(stateHash(first.world()) == stateHash(reference));
}

TEST_CASE("A blocking object painted through a stroke closes and reopens the tile", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document = EditorDocument::flat(16, 16, testing::rules());
    DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    int blocking = 0;
    while (blocking < sim::Terrain::kNoObject &&
           !display.world().passabilityRules().allBlocked(static_cast<std::uint8_t>(blocking))) {
        ++blocking;
    }
    REQUIRE(blocking < sim::Terrain::kNoObject);
    const auto walkable = [&] {
        return display.world().passability().passable(8, 8, sim::Passability::Walk);
    };
    REQUIRE(walkable());

    Stroke& stroke = document.beginStroke();
    paint(stroke, display.world(), ObjectBrush{.object = static_cast<std::uint8_t>(blocking)},
          {.shape = Shape::Circle, .radius = 0}, {8, 8}, 16, false);
    display.mirror(document.data(), stroke.takeChange());
    display.settle();
    CHECK_FALSE(walkable());

    display.mirror(document.data(), document.cancelStroke());
    display.settle();
    CHECK(walkable());
}
