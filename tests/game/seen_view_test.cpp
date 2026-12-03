#include "seen_view.hpp"

#include <catch2/catch_test_macros.hpp>

using kr::game::changedSeenTiles;
using kr::sim::SeenTile;

namespace {
    SeenTile entry(std::uint32_t tile, std::uint8_t object) {
        SeenTile result;
        result.tile = tile;
        result.object = object;
        return result;
    }
}

TEST_CASE("changedSeenTiles lists appeared, gone and altered entries once, ascending", "[game][fog]") {
    const std::vector<SeenTile> before{entry(2, 1), entry(5, 1), entry(9, 1)};
    const std::vector<SeenTile> after{entry(2, 1), entry(5, 7), entry(11, 3)};
    std::vector<std::uint32_t> changed;
    changedSeenTiles(before, after, changed);
    CHECK(changed == std::vector<std::uint32_t>{5, 9, 11});

    changed.clear();
    changedSeenTiles(after, after, changed);
    CHECK(changed.empty());
}
