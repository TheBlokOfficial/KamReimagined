#pragma once

#include <kr/sim/passability.hpp>

#include <cstdint>
#include <span>
#include <vector>

namespace kr::mapgen {

    // Tiles along every edge of the map that calm ground never takes.
    inline constexpr std::int32_t kCalmRim = 4;

    // Shares calm ground out among the players: the same number of tiles for each, spreading from their
    // start over the cheapest way. Every share is connected over tile edges, holds its start and overlaps
    // no other. `price` is the cost of entering each tile (row-major, size * size, above 0); `blocked`,
    // of the same layout or empty, marks tiles that no share may enter. A share reaches `tiles` tiles
    // unless a player is walled in earlier, and then every share is as large as that player's. The result
    // holds, row-major, the player's number + 1 on their tiles and 0 elsewhere.
    [[nodiscard]] std::vector<std::uint8_t> spreadCalm(std::int32_t size,
                                                       std::span<const sim::TilePos> starts,
                                                       std::int32_t tiles, std::span<const double> price,
                                                       std::span<const std::uint8_t> blocked = {});

}
