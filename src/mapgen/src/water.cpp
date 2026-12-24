#include "work.hpp"

#include <algorithm>

namespace kr::mapgen::detail {

    namespace {

        constexpr std::uint8_t kSurface = static_cast<std::uint8_t>(sim::TerrainKind::Water);
        constexpr std::int32_t kCalmPasses = 16;
        // Water rests at least this high, so that the troughs of the swell have room below it and the
        // bank of a great water is not a deep wall.
        constexpr std::int32_t kLeastLevel = 16;
        constexpr std::int32_t kTop = 150; // the highest a map vertex goes, in map units
        // Breadth in vertices of the two octaves of the swell, and how far each rises and falls. The broad
        // one carries the more, or the water reads as mottle rather than as waves.
        constexpr std::int32_t kRipple = 2;
        constexpr std::int32_t kSwell = 5;
        constexpr std::int32_t kRippleRise = 13;
        constexpr std::int32_t kSwellRise = 21;
        constexpr std::int32_t kGrain = 1;
        // A streaked water has a further octave drawn out this many times its breadth.
        constexpr std::int32_t kStreakWidth = 3;
        constexpr std::int32_t kStreakStretch = 3;
        constexpr std::int32_t kStreakRise = 12;
        constexpr std::int32_t kFine = 8; // noise points per vertex, so that turned coordinates stay smooth
        // The swell keeps its full strength up to this many tenths of a vertex from dry ground and eases
        // to the strength of open water at the farther distance.
        constexpr std::int32_t kNearShore = 40;
        constexpr std::int32_t kOpenWater = 100;
        constexpr std::int32_t kOpenPercent = 75;
        // Map units the ground beside water may climb, and drop, from one vertex to the next.
        constexpr std::int32_t kBankRise = 6;
        constexpr std::int32_t kBankFall = 6;

        // The direction the streaks of a map's water run.
        enum class Streak { None, WestEast, NorthSouth, Falling };

        std::int32_t signedSample(const core::ValueNoise& noise, std::int32_t x, std::int32_t y) {
            return noise.sample(x, y).toInt() - 128;
        }

        // The mean of each water vertex and its water neighbours, repeated: the bumps of the land under
        // the water go, its gentle slope stays. Dry vertices take no part, or the shore would be drawn
        // into the water.
        std::vector<std::int32_t> calmed(std::int32_t side, const Content& content) {
            std::vector<std::int32_t> height(content.height.begin(), content.height.end());
            std::vector<std::int32_t> next = height;
            for (std::int32_t pass = 0; pass < kCalmPasses; ++pass) {
                for (std::int32_t y = 0; y < side; ++y) {
                    for (std::int32_t x = 0; x < side; ++x) {
                        const std::size_t i = cell(side, x, y);
                        if (content.kind[i] != kSurface) {
                            continue;
                        }
                        std::int32_t sum = 0;
                        std::int32_t count = 0;
                        for (std::int32_t ny = std::max(y - 1, 0); ny <= std::min(y + 1, side - 1); ++ny) {
                            for (std::int32_t nx = std::max(x - 1, 0); nx <= std::min(x + 1, side - 1);
                                 ++nx) {
                                const std::size_t j = cell(side, nx, ny);
                                if (content.kind[j] == kSurface) {
                                    sum += height[j];
                                    ++count;
                                }
                            }
                        }
                        next[i] = (sum + count / 2) / count;
                    }
                }
                height = next;
            }
            return height;
        }

        // Holds the ground beside water near its level. Raised to its least level over a deep valley, water
        // stands over its bank like a dike, and a tall bank drops into it as a wall; both are lit as a hard
        // dark line.
        void easeBanks(std::int32_t side, Content& content) {
            std::vector<std::int32_t> away(content.kind.size(), kUnreached);
            std::vector<std::int32_t> level(content.height.begin(), content.height.end());
            for (std::size_t i = 0; i < away.size(); ++i) {
                if (content.kind[i] == kSurface) {
                    away[i] = 0;
                }
            }
            flood(
                side, away,
                [](std::int32_t, std::int32_t, std::int32_t dx, std::int32_t dy) {
                    return dx == 0 || dy == 0 ? 10 : 14;
                },
                [&](std::int32_t from, std::int32_t to) { level[at(to)] = level[at(from)]; });
            for (std::size_t i = 0; i < away.size(); ++i) {
                // Mountains keep their shape, and level mine fronts their level.
                if (away[i] == 0 || away[i] == kUnreached || isMount(content.kind[i]) ||
                    content.pinned[i] != 0) {
                    continue;
                }
                const std::int32_t out = std::max(away[i] - 10, 0);
                const std::int32_t low = level[i] - 1 - out * kBankFall / 10;
                const std::int32_t high = level[i] + kBankRise + out * kBankRise / 10;
                const std::int32_t height = std::clamp(std::int32_t{content.under[i]}, low, high);
                const std::int32_t change = height - content.under[i];
                content.under[i] = static_cast<std::uint8_t>(std::clamp(height, 0, kTop));
                content.height[i] =
                    static_cast<std::uint8_t>(std::clamp(content.height[i] + change, 0, kTop));
            }
        }

    }

    void shapeWater(const Context& context, Content& content) {
        const std::int32_t side = context.side();
        const std::vector<std::int32_t> base = calmed(side, content);
        std::vector<std::int32_t> offshore(content.kind.size(), kUnreached);
        for (std::size_t i = 0; i < offshore.size(); ++i) {
            if (content.kind[i] != kSurface) {
                offshore[i] = 0;
            }
        }
        flood(
            side, offshore,
            [](std::int32_t, std::int32_t, std::int32_t dx, std::int32_t dy) {
                return dx == 0 || dy == 0 ? 10 : 14;
            },
            [](std::int32_t, std::int32_t) {});

        const core::ValueNoise ripples = context.noise(Pass::Relief, 16, kRipple);
        const core::ValueNoise swells = context.noise(Pass::Relief, 17, kSwell);
        core::RandomStream character = context.random(Pass::Relief, 3);
        const std::int32_t strength = character.between(55, 135);
        const auto streak = static_cast<Streak>(character.below(4));
        const std::int32_t offset = 2 * side * kFine;
        const core::ValueNoise streaks(
            {.seed = context.seed,
             .domain = static_cast<std::uint16_t>(sim::RngDomain::MapGen),
             .salt = static_cast<std::uint16_t>((static_cast<std::int32_t>(Pass::Relief) << 8) | 18),
             .nonce = context.nonce()},
            kStreakWidth * kFine, 2 * offset, 2 * offset);

        core::RandomStream grain = context.random(Pass::Relief, 4);
        for (std::int32_t y = 0; y < side; ++y) {
            for (std::int32_t x = 0; x < side; ++x) {
                const std::size_t i = cell(side, x, y);
                if (content.kind[i] != kSurface) {
                    continue;
                }
                std::int32_t swell =
                    (signedSample(ripples, x, y) * kRippleRise + signedSample(swells, x, y) * kSwellRise) /
                    128;
                if (streak != Streak::None) {
                    std::int32_t along = x * kFine;
                    std::int32_t across = y * kFine;
                    if (streak == Streak::NorthSouth) {
                        std::swap(along, across);
                    } else if (streak == Streak::Falling) {
                        along = (x + y) * kFine * 181 / 256;
                        across = (y - x) * kFine * 181 / 256;
                    }
                    swell += signedSample(streaks, offset + along / kStreakStretch, offset + across) *
                             kStreakRise / 128;
                    // The third octave must not make streaked water the rougher.
                    swell = swell * 5 / 6;
                }
                swell += grain.between(-kGrain, kGrain);
                // Water far from any shore lies a little quieter; water with no dry vertex at all counts
                // as far.
                const std::int32_t away = offshore[i] == kUnreached ? kOpenWater : offshore[i];
                const std::int32_t open = std::clamp(away - kNearShore, 0, kOpenWater - kNearShore);
                const std::int32_t reach = 100 - (100 - kOpenPercent) * open / (kOpenWater - kNearShore);
                const std::int32_t level = std::max(base[i], kLeastLevel) + swell * strength * reach / 10000;
                content.height[i] = content.under[i] = static_cast<std::uint8_t>(std::clamp(level, 0, kTop));
            }
        }
        easeBanks(side, content);
    }

}
