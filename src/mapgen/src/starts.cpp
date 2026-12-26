// All arithmetic is in integers, so that one seed is one map on every machine.

#include "starts.hpp"

#include <kr/core/isqrt.hpp>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <limits>

namespace kr::mapgen {

    namespace {

        // RngKey::salt of the starts' stream.
        enum class Salt : std::uint16_t { Turn = 1 };

        constexpr std::uint32_t kTurns = 16;
        constexpr std::int64_t kWideGap = 60; // tiles
        // How far a start is moved from the square, away from the centre, in percent of the map's edge.
        constexpr std::int32_t kPushLow = -3;
        constexpr std::int32_t kPushHigh = 5;

        std::int64_t squareDistance(sim::TilePos a, sim::TilePos b) {
            const std::int64_t dx = a.x - b.x;
            const std::int64_t dy = a.y - b.y;
            return dx * dx + dy * dy;
        }

        // Rounded to the nearest, halves away from zero; `divisor` is above 0.
        std::int64_t divideRounded(std::int64_t value, std::int64_t divisor) {
            return (value + (value < 0 ? -divisor : divisor) / 2) / divisor;
        }

        // The point `at` tiles clockwise along the square's perimeter from its top left corner.
        sim::TilePos onSquare(std::int32_t at, std::int32_t margin, std::int32_t side) {
            const std::int32_t along = at % side;
            switch (at / side) {
            case 0:
                return {margin + along, margin};
            case 1:
                return {margin + side, margin + along};
            case 2:
                return {margin + side - along, margin + side};
            default:
                return {margin, margin + side - along};
            }
        }

        // Moves `pos` straight away from the map's centre by `push` hundredths of a tile.
        sim::TilePos pushed(sim::TilePos pos, std::int32_t push, std::int32_t size) {
            const std::int64_t x = 2 * pos.x - size; // doubled, so that the centre of an odd edge is exact
            const std::int64_t y = 2 * pos.y - size;
            // 256 times the length of (x, y); the square it lies on keeps it away from 0.
            const auto length =
                static_cast<std::int64_t>(core::isqrt(static_cast<std::uint64_t>((x * x + y * y) * 65536)));
            const auto move = [&](std::int64_t part) {
                return static_cast<std::int32_t>(divideRounded(part * 256 * push, length * 100));
            };
            return {pos.x + move(x), pos.y + move(y)};
        }

        // How much of the square's perimeter each gap takes: gap i lies between player i and the next one
        // round.
        std::vector<std::int32_t> gapWeights(std::span<const std::uint8_t> teams,
                                             core::RandomStream& random) {
            const std::size_t players = teams.size();
            std::vector<std::int32_t> weights(players, 1);
            if (std::ranges::any_of(teams, [](std::uint8_t team) { return team != 0; })) {
                for (std::size_t i = 0; i < players; ++i) {
                    weights[i] = teams[i] == teams[(i + 1) % players] ? 1 : 2;
                }
            } else {
                // Two gaps opposite each other are wider than the rest, wherever the players are all alike.
                const std::size_t wide = random.below(static_cast<std::uint32_t>(players));
                weights[wide] = 2;
                weights[(wide + players / 2) % players] = 2;
            }
            return weights;
        }

        std::vector<sim::TilePos> drawTurn(const ElementInput& in, std::uint32_t turn) {
            Draws draws(in, Salt::Turn, turn);
            core::RandomStream& random = draws.stream();
            const std::int32_t margin = in.size / 6;
            const std::int32_t side = in.size - 2 * margin;
            const std::int32_t perimeter = 4 * side;
            const auto first = static_cast<std::int32_t>(random.below(static_cast<std::uint32_t>(perimeter)));
            const std::vector<std::int32_t> weights = gapWeights(in.teams, random);
            std::int32_t whole = 0;
            for (const std::int32_t weight : weights) {
                whole += weight;
            }
            std::vector<sim::TilePos> starts;
            std::int32_t before = 0; // the weight of the gaps passed
            for (const std::int32_t weight : weights) {
                const sim::TilePos on =
                    onSquare((first + perimeter * before / whole) % perimeter, margin, side);
                const auto range = static_cast<std::uint32_t>((kPushHigh - kPushLow) * in.size + 1);
                const std::int32_t push = kPushLow * in.size + static_cast<std::int32_t>(random.below(range));
                starts.push_back(pushed(on, push, in.size));
                before += weight;
            }
            return starts;
        }

        // Whether every player's nearest enemy is at least 1.2 times as far as their nearest ally. A player
        // without an ally or without an enemy meets it.
        bool alliesNearest(std::span<const sim::TilePos> starts, std::span<const std::uint8_t> teams) {
            constexpr std::int64_t kNone = std::numeric_limits<std::int64_t>::max();
            for (std::size_t p = 0; p < starts.size(); ++p) {
                std::int64_t ally = kNone;
                std::int64_t enemy = kNone;
                for (std::size_t other = 0; other < starts.size(); ++other) {
                    if (other == p) {
                        continue;
                    }
                    std::int64_t& nearest = teams[p] != 0 && teams[p] == teams[other] ? ally : enemy;
                    nearest = std::min(nearest, squareDistance(starts[p], starts[other]));
                }
                // 1.2 squared is 36/25.
                if (ally != kNone && enemy != kNone && 25 * enemy < 36 * ally) {
                    return false;
                }
            }
            return true;
        }

        // The square of the second widest gap between neighbours round the square.
        std::int64_t secondGap(std::span<const sim::TilePos> starts) {
            std::vector<std::int64_t> gaps;
            for (std::size_t i = 0; i < starts.size(); ++i) {
                gaps.push_back(squareDistance(starts[i], starts[(i + 1) % starts.size()]));
            }
            std::ranges::sort(gaps, std::greater{});
            return gaps[1];
        }

    }

    std::vector<sim::TilePos> placeStarts(const ElementInput& in) {
        std::vector<sim::TilePos> best;
        std::int64_t widest = -1;
        for (std::uint32_t turn = 0; turn < kTurns; ++turn) {
            std::vector<sim::TilePos> starts = drawTurn(in, turn);
            const std::int64_t gap = secondGap(starts);
            if (gap >= kWideGap * kWideGap && alliesNearest(starts, in.teams)) {
                return starts;
            }
            if (gap > widest) {
                widest = gap;
                best = std::move(starts);
            }
        }
        return best;
    }

}
