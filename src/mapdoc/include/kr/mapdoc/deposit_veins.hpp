#pragma once

#include <cstdint>
#include <vector>

namespace kr::sim {
    class World;
}

namespace kr::mapdoc {

    enum class VeinResource : std::uint8_t { Stone, Coal, Iron, Gold, Fish };

    // A connected deposit: tiles of one resource touching by an edge or a corner, or a connected water body
    // for fish.
    struct DepositVein {
        VeinResource resource = VeinResource::Stone;
        std::int32_t amount = 0;               // wares it yields; above 0
        std::int32_t centreX = 0, centreY = 0; // mean of its tiles' centres, in 1/256 tile
    };

    // The veins of `world`'s map, by resource and then by their first tile in row-major order. A tile of
    // stone or ore yields its stage times the wares one dig gives its mine or quarry; an exhausted tile
    // belongs to no vein. A water body yields the fish of its shoals. A vein or water body of a single tile
    // is left out, as is one that yields nothing. The world's passability must be up to date.
    [[nodiscard]] std::vector<DepositVein> depositVeins(const sim::World& world);

}
