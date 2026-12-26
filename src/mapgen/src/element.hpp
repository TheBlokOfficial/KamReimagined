#pragma once

#include <kr/core/random.hpp>
#include <kr/mapgen/numbers.hpp>
#include <kr/sim/passability.hpp>

#include <cstdint>
#include <span>

namespace kr::mapgen {

    // What an element of the generator reads besides the map itself.
    struct ElementInput {
        std::int32_t size = 0;                // map edge in tiles
        std::span<const sim::TilePos> starts; // one per player, in player order
        const GeneratorNumbers& numbers;      // each element reads its own members
        core::RngKey random;                  // the element's own stream; salt is free for its parts
    };

}
