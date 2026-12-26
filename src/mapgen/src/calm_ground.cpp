#include "calm_ground.hpp"

#include <algorithm>
#include <array>
#include <functional>
#include <queue>
#include <utility>

namespace kr::mapgen {

    namespace {

        // The cost of the way to a tile and the tile's index, which also settles equal costs.
        using Reach = std::pair<double, std::int32_t>;

        struct Share {
            std::priority_queue<Reach, std::vector<Reach>, std::greater<>> frontier;
            std::vector<std::int32_t> taken; // in the order they were taken
        };

    }

    std::vector<std::uint8_t> spreadCalm(std::int32_t size, std::span<const sim::TilePos> starts,
                                         std::int32_t tiles, std::span<const double> price,
                                         std::span<const std::uint8_t> blocked) {
        std::vector<std::uint8_t> owner(static_cast<std::size_t>(size) * static_cast<std::size_t>(size), 0);
        std::vector<Share> shares(starts.size());
        const auto offer = [&](Share& share, std::int32_t from, double cost) {
            constexpr std::array<std::pair<int, int>, 4> kSides{{{1, 0}, {0, 1}, {-1, 0}, {0, -1}}};
            for (const auto& [dx, dy] : kSides) {
                const std::int32_t x = from % size + dx;
                const std::int32_t y = from / size + dy;
                if (x < kCalmRim || y < kCalmRim || x >= size - kCalmRim || y >= size - kCalmRim) {
                    continue;
                }
                const std::int32_t tile = y * size + x;
                const auto at = static_cast<std::size_t>(tile);
                if (owner[at] == 0 && (blocked.empty() || blocked[at] == 0)) {
                    share.frontier.emplace(cost + price[at], tile);
                }
            }
        };
        const auto take = [&](std::size_t player, std::int32_t tile, double cost) {
            owner[static_cast<std::size_t>(tile)] = static_cast<std::uint8_t>(player + 1);
            shares[player].taken.push_back(tile);
            offer(shares[player], tile, cost);
        };
        // Every start is taken before any share grows, so that none spreads over another's start.
        for (std::size_t p = 0; p < starts.size(); ++p) {
            owner[static_cast<std::size_t>(starts[p].y * size + starts[p].x)] =
                static_cast<std::uint8_t>(p + 1);
        }
        for (std::size_t p = 0; p < starts.size(); ++p) {
            take(p, starts[p].y * size + starts[p].x, 0.0);
        }
        while (!shares.empty()) {
            // Always the smallest share next, so that shares never differ by more than one tile.
            const auto smallest =
                std::ranges::min_element(shares, {}, [](const Share& share) { return share.taken.size(); });
            const std::size_t reached = smallest->taken.size();
            if (reached >= static_cast<std::size_t>(tiles)) {
                break;
            }
            auto& frontier = smallest->frontier;
            while (!frontier.empty() && owner[static_cast<std::size_t>(frontier.top().second)] != 0) {
                frontier.pop();
            }
            if (frontier.empty()) {
                // Walled in: the others give back what they have beyond it. A share's last tile has no
                // tile that was reached through it, so the share stays in one piece.
                for (Share& share : shares) {
                    while (share.taken.size() > reached) {
                        owner[static_cast<std::size_t>(share.taken.back())] = 0;
                        share.taken.pop_back();
                    }
                }
                break;
            }
            const auto [cost, tile] = frontier.top();
            frontier.pop();
            take(static_cast<std::size_t>(smallest - shares.begin()), tile, cost);
        }
        return owner;
    }

}
