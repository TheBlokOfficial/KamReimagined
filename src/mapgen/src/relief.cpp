#include "work.hpp"

#include <kr/core/isqrt.hpp>

#include <algorithm>

namespace kr::mapgen::detail {

    namespace {

        constexpr std::int32_t kBaseHeight = 38;
        constexpr std::int32_t kTop = 150; // the highest a map vertex goes, in map units
        // Tenths of a vertex from water over which the ground gains the least strength of its unevenness.
        constexpr std::int32_t kShoreCalm = 50;
        // The ground stays in this range: water can still step down below it and a mountain rise above.
        constexpr std::int32_t kLowest = 8;
        constexpr std::int32_t kHighest = 74;
        constexpr std::int32_t kEasing = 10; // how far inside the range a height starts to be held back
        // Over this many tenths of a vertex the ground passes from a level mine front or mountain base back
        // into its own shape.
        constexpr std::int32_t kPadBlend = 80;
        // A town stands neither at the bottom of a hollow nor on a summit.
        constexpr std::int32_t kLowestHome = 26;
        constexpr std::int32_t kHighestHome = 50;
        // Tenths of a vertex past a start core over which the calm of a town passes into the country.
        constexpr std::int32_t kTownCalm = 300;

        // Breadth in vertices of a fold of the ground and of a swell under the folds.
        constexpr std::int32_t kFoldWidth = 3;
        constexpr std::int32_t kSwellWidth = 11;
        constexpr std::int32_t kFine = 8; // noise points per vertex, so that turned coordinates stay smooth
        constexpr std::int32_t kBend = 7; // how far, in vertices, a fold strays from a straight line
        // Cosine and sine, times 256, every 11.25 degrees over half a turn, as a fold has no sense of
        // direction.
        constexpr std::array<std::array<std::int32_t, 2>, 16> kAngles{{{256, 0},
                                                                       {251, 50},
                                                                       {237, 98},
                                                                       {213, 142},
                                                                       {181, 181},
                                                                       {142, 213},
                                                                       {98, 237},
                                                                       {50, 251},
                                                                       {0, 256},
                                                                       {-50, 251},
                                                                       {-98, 237},
                                                                       {-142, 213},
                                                                       {-181, 181},
                                                                       {-213, 142},
                                                                       {-237, 98},
                                                                       {-251, 50}}};

        // A noise sample as -128..127.
        std::int32_t signedSample(const core::ValueNoise& noise, std::int32_t x, std::int32_t y) {
            return noise.sample(x, y).toInt() - 128;
        }

        // The direction a map's folds run, as an index of kAngles, and their length against their breadth.
        struct Folds {
            std::int32_t angle = 0;
            std::int32_t stretch = 100;  // percent
            std::int32_t clarity = 0;    // the map's share of folds in the small unevenness, per mille
            std::int32_t strength = 100; // of swells and folds outside towns, percent
        };

        Folds drawFolds(const Context& context) {
            const ReliefNumbers& numbers = context.numbers.relief;
            core::RandomStream random = context.random(Pass::Relief, 1);
            std::int32_t total = 0;
            for (const std::int32_t weight : numbers.foldDirections) {
                total += weight;
            }
            std::int32_t drawn = random.below(total);
            std::int32_t direction = 0;
            while (drawn >= numbers.foldDirections[at(direction)]) {
                drawn -= numbers.foldDirections[at(direction)];
                ++direction;
            }
            return {(direction * 2 + random.between(-1, 1) + 16) % 16,
                    random.between(numbers.foldStretch.low, numbers.foldStretch.high),
                    random.between(450, 850),
                    random.between(numbers.foldStrength.low, numbers.foldStrength.high)};
        }

        // Noise drawn out along the folds' direction, over the vertex grid.
        class FoldNoise {
        public:
            FoldNoise(const Context& context, std::int32_t channel, std::int32_t breadth, const Folds& folds)
                : m_folds(folds), m_offset(2 * context.side() * kFine),
                  m_noise({.seed = context.seed,
                           .domain = static_cast<std::uint16_t>(sim::RngDomain::MapGen),
                           .salt = static_cast<std::uint16_t>((static_cast<std::int32_t>(Pass::Relief) << 8) |
                                                              channel),
                           .nonce = context.nonce()},
                          breadth * kFine, 2 * m_offset, 2 * m_offset) {}

            // -128..127 at the vertex, with the line of the folds pushed `bend` noise points aside.
            [[nodiscard]] std::int32_t sample(std::int32_t x, std::int32_t y, std::int32_t bend) const {
                const auto [cosine, sine] = kAngles[at(m_folds.angle)];
                const std::int32_t along = (x * cosine + y * sine) * kFine / 256;
                const std::int32_t across = (y * cosine - x * sine) * kFine / 256;
                return signedSample(m_noise, m_offset + along * 100 / m_folds.stretch,
                                    m_offset + across + bend);
            }

        private:
            Folds m_folds;
            std::int32_t m_offset;
            core::ValueNoise m_noise;
        };

        // Distance in tenths of a vertex from the nearest vertex of the barrier `material`, kUnreached
        // everywhere when the map has none.
        std::vector<std::int32_t> distancesTo(std::int32_t side, const VertexMask& barrier,
                                              std::uint8_t material) {
            std::vector<std::int32_t> cost(barrier.values.size(), kUnreached);
            for (std::size_t i = 0; i < cost.size(); ++i) {
                if (barrier.values[i] == material) {
                    cost[i] = 0;
                }
            }
            flood(
                side, cost,
                [](std::int32_t, std::int32_t, std::int32_t dx, std::int32_t dy) {
                    return dx == 0 || dy == 0 ? 10 : 14;
                },
                [](std::int32_t, std::int32_t) {});
            return cost;
        }

        // Smoothstep of part/whole in per mille, 0 below 0 and 1000 above `whole`.
        std::int32_t ease(std::int32_t part, std::int32_t whole) {
            const std::int32_t t = std::clamp(part * 1000 / std::max(whole, 1), 0, 1000);
            return static_cast<std::int32_t>(std::int64_t{t} * t * (3000 - 2 * t) / 1'000'000);
        }

        // Draws a height into the range, the harder the farther it is past the easing line. A plain cut
        // would leave a table wherever the landforms overshoot.
        std::int32_t held(std::int32_t height) {
            const auto ease = [](std::int32_t past) { return past * kEasing / (past + kEasing); };
            if (height < kLowest + kEasing) {
                return kLowest + kEasing - ease(kLowest + kEasing - height);
            }
            if (height > kHighest - kEasing) {
                return kHighest - kEasing + ease(height - kHighest + kEasing);
            }
            return height;
        }

        // How strongly a barrier shapes the ground at (x, y), per mille of its full depth or rise. Both the
        // reach and the strength change along the barrier, so that the slope does not read as a uniform band.
        std::int32_t slopeAt(std::int32_t distance, std::int32_t reach, const core::ValueNoise& reaches,
                             const core::ValueNoise& strengths, std::int32_t x, std::int32_t y) {
            if (distance == kUnreached) {
                return 0;
            }
            const std::int32_t there = reach * 10 * (100 + signedSample(reaches, x, y) * 70 / 128) / 100;
            const std::int32_t strength =
                std::clamp(100 + signedSample(strengths, x, y) * 100 / 128, 30, 160);
            return ease(there - distance, there) * strength / 100;
        }

        // Draws the ground near the pinned vertices towards the level of the nearest of them.
        void blendIntoPads(std::int32_t side, const Content& content, std::vector<std::int32_t>& height) {
            std::vector<std::int32_t> away(height.size(), kUnreached);
            std::vector<std::int32_t> level(height.begin(), height.end());
            for (std::size_t i = 0; i < away.size(); ++i) {
                if (content.pinned[i] != 0) {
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
                if (away[i] != kUnreached) {
                    height[i] = level[i] + (height[i] - level[i]) * ease(away[i], kPadBlend) / 1000;
                }
            }
        }

        // The lowest (or with `highest`, the highest) values that differ by at most `step` between
        // neighbours and reach no further than the ones seeded in `values`.
        void envelope(std::int32_t side, std::vector<std::int32_t>& values, std::int32_t step, bool highest) {
            const auto mirror = [&] {
                for (std::int32_t& value : values) {
                    if (value != kUnreached) {
                        value = 255 - value;
                    }
                }
            };
            if (highest) {
                mirror();
            }
            flood(
                side, values, [step](std::int32_t, std::int32_t, std::int32_t, std::int32_t) { return step; },
                [](std::int32_t, std::int32_t) {});
            if (highest) {
                mirror();
            }
        }

    }

    void buildRelief(const Context& context, const Plan& plan, const Masks& masks, Content& content) {
        const std::int32_t side = context.side();
        const ReliefNumbers& numbers = context.numbers.relief;
        const core::ValueNoise broad = context.noise(Pass::Relief, 0, 40);
        const core::ValueNoise hills = context.noise(Pass::Relief, 1, 13);
        const core::ValueNoise bumps = context.noise(Pass::Relief, 2, 4);
        const core::ValueNoise reaches = context.noise(Pass::Relief, 4, 15);
        const core::ValueNoise strengths = context.noise(Pass::Relief, 5, 23);
        const core::ValueNoise rim = context.noise(Pass::Relief, 6, 9);
        const Folds folds = drawFolds(context);
        const FoldNoise furrows(context, 7, kFoldWidth, folds);
        const FoldNoise swells(context, 8, kSwellWidth, folds);
        const core::ValueNoise bends = context.noise(Pass::Relief, 9, 24);
        // Where the folds show clearly or give way to round bumps, and where the ground lies calmer.
        const core::ValueNoise clarity = context.noise(Pass::Relief, 10, 30);
        const core::ValueNoise calms = context.noise(Pass::Relief, 11, 26);
        core::RandomStream grain = context.random(Pass::Relief, 0);
        const std::size_t vertices = at(side) * at(side);
        content.kind.assign(vertices, static_cast<std::uint8_t>(sim::TerrainKind::Grass));
        content.ground = content.kind;
        content.pinned.assign(vertices, 0);

        const std::vector<std::int32_t> water = distancesTo(side, masks.barrier, kWater);
        const std::vector<std::int32_t> rock = distancesTo(side, masks.barrier, kRock);
        const std::int32_t core = context.numbers.coreRadius + 2;
        // Per mille of a town's calm at (x, y).
        const auto townCalm = [&](std::int32_t x, std::int32_t y) {
            std::int32_t nearest = core * 10 + 2 * kTownCalm;
            for (const Point& home : plan.homes) {
                const std::int32_t dx = x - home.x / kSub;
                const std::int32_t dy = y - home.y / kSub;
                nearest = std::min(nearest, static_cast<std::int32_t>(core::isqrt(
                                                static_cast<std::uint64_t>(100 * (dx * dx + dy * dy)))));
            }
            const std::int32_t outline = nearest + signedSample(rim, x, y) * 90 / 128;
            return ease(core * 10 + kTownCalm - outline, kTownCalm);
        };
        // Tenths of a vertex from the rim of the main feature, inwards.
        const mapgen::Element& element = plan.sketch.element;
        std::vector<std::int32_t> depth(element.area.size(), kUnreached);
        for (std::size_t i = 0; i < depth.size(); ++i) {
            if (element.area[i] == 0) {
                depth[i] = 0;
            }
        }
        flood(
            side, depth,
            [](std::int32_t, std::int32_t, std::int32_t dx, std::int32_t dy) {
                return dx == 0 || dy == 0 ? 10 : 14;
            },
            [](std::int32_t, std::int32_t) {});

        std::vector<std::int32_t> level(vertices, 0);
        for (std::int32_t y = 0; y < side; ++y) {
            for (std::int32_t x = 0; x < side; ++x) {
                const std::size_t i = cell(side, x, y);
                const std::int32_t valley = slopeAt(water[i], numbers.valleyReach, reaches, strengths, x, y);
                const std::int32_t foot = slopeAt(rock[i], numbers.footReach, strengths, reaches, x, y);
                // Wide calm meadows, rolling country where the sketch wants it, the roughest ground on the
                // slopes beside water and rock, and a calm valley floor. Calm is never flat: dry ground
                // keeps a least strength, so that meadows and towns still swell softly, while water lies
                // still.
                const std::int32_t wild = reliefScale(plan.sketch, i);
                const std::int32_t beside = std::min(std::max(valley, foot), 1000);
                const std::int32_t shoulder = beside * (1000 - beside) / 250;
                const std::int32_t rolling = (wild + shoulder * 90 / 1000) *
                                             (1000 - std::min(valley, 1000) / 2) / 1000 *
                                             (1000 - townCalm(x, y) * 7 / 10) / 1000;
                const std::int32_t calm =
                    numbers.calm * ease(std::min(water[i], kShoreCalm), kShoreCalm) / 1000;
                const std::int32_t strength = std::max(rolling, calm);
                const std::int32_t bend = signedSample(bends, x, y) * kBend * kFine / 128;
                const std::int32_t clear =
                    std::clamp(folds.clarity + signedSample(clarity, x, y) * 450 / 128, 0, 1000);
                const std::int32_t small =
                    (furrows.sample(x, y, bend) * clear + signedSample(bumps, x, y) * (1000 - clear)) / 1000;
                const std::int32_t force = 100 + signedSample(calms, x, y) * 55 / 128;
                // Towns keep their own measure, or a map of high folds would leave them little to build on.
                const std::int32_t height = 100 + (folds.strength - 100) * (1000 - townCalm(x, y)) / 1000;
                const std::int32_t local =
                    (swells.sample(x, y, bend) * numbers.hills / 128 + small * numbers.bumps / 128) * force /
                    100 * height / 100;
                // The roughness of single vertices, weaker on calm ground: spread evenly and as strong as
                // in rolling country it reads as noise.
                const std::int32_t rough = (grain.below(2 * numbers.grain + 1) - numbers.grain) *
                                           (20 + std::max(rolling, calm * 3 / 2)) / 200;
                level[i] = held(kBaseHeight + signedSample(broad, x, y) * numbers.broad / 128 +
                                local * strength / 100 + rough - valley * numbers.valleyDepth / 1000 +
                                foot * numbers.footRise / 1000);
                if (!element.area.empty() && element.area[i] != 0) {
                    // A great water lies level, and a great mountain climbs from its rim towards its heart.
                    // Peaks and saddles grow with the depth too: on an even dome the broken surface of
                    // the rock reads as one repeated pattern.
                    const std::int32_t inward = std::min(depth[i], 120);
                    level[i] = element.material == Material::Water
                                   ? held(kBaseHeight - numbers.valleyDepth)
                                   : held(level[i] + inward / 8 +
                                          signedSample(hills, x, y) * inward * 24 / (120 * 128));
                }
            }
        }

        const std::int32_t farthest = core + numbers.homeBlend * 3 / 2 + 4;
        for (const Point& home : plan.homes) {
            const std::int32_t hx = home.x / kSub;
            const std::int32_t hy = home.y / kSub;
            const std::int32_t x0 = std::max(hx - farthest, 0);
            const std::int32_t x1 = std::min(hx + farthest, side - 1);
            const std::int32_t y0 = std::max(hy - farthest, 0);
            const std::int32_t y1 = std::min(hy + farthest, side - 1);
            const auto away = [&](std::int32_t x, std::int32_t y) {
                return static_cast<std::int32_t>(core::isqrt(
                    static_cast<std::uint64_t>(100 * ((x - hx) * (x - hx) + (y - hy) * (y - hy)))));
            };
            std::int64_t sum = 0;
            std::int32_t count = 0;
            for (std::int32_t y = y0; y <= y1; ++y) {
                for (std::int32_t x = x0; x <= x1; ++x) {
                    if (away(x, y) <= core * 10) {
                        sum += level[cell(side, x, y)];
                        ++count;
                    }
                }
            }
            const std::int32_t town =
                std::clamp(static_cast<std::int32_t>(sum / count), kLowestHome, kHighestHome);
            for (std::int32_t y = y0; y <= y1; ++y) {
                for (std::int32_t x = x0; x <= x1; ++x) {
                    // Past the core the outline and the width of the blend wander, so that the town does
                    // not sit in a stamped disc.
                    const std::int32_t width =
                        numbers.homeBlend * 10 * (100 + signedSample(reaches, x, y) * 50 / 128) / 100;
                    const std::int32_t out = away(x, y) - core * 10;
                    const std::int32_t outline = out > 0 ? out + signedSample(rim, x, y) * 40 / 128 : 0;
                    const std::int32_t weight = ease(width - std::max(outline, 0), width);
                    // Half of the unevenness stays in the town, which is level enough to build on but
                    // not a table.
                    std::int32_t& height = level[cell(side, x, y)];
                    height = town + (height - town) * (1000 - weight / 2) / 1000;
                }
            }
        }

        content.under.assign(vertices, 0);
        for (std::size_t i = 0; i < vertices; ++i) {
            content.under[i] = static_cast<std::uint8_t>(level[i]);
        }
        content.height = content.under;
        content.object.assign(at(context.size) * at(context.size), sim::Terrain::kNoObject);
        content.deposit.assign(content.object.size(), sim::kDepositNone);
    }

    void raiseStone(const Context& context, const Masks& masks, Content& content) {
        const std::int32_t side = context.side();
        const ReliefNumbers& numbers = context.numbers.relief;
        std::vector<std::int32_t> depth(content.kind.size(), kUnreached);
        for (std::size_t i = 0; i < depth.size(); ++i) {
            if (!isMount(content.kind[i])) {
                depth[i] = 0;
            }
        }
        flood(
            side, depth, [](std::int32_t, std::int32_t, std::int32_t, std::int32_t) { return 1; },
            [](std::int32_t, std::int32_t) {});
        const core::ValueNoise strengths = context.noise(Pass::Relief, 12, 4);
        core::RandomStream jitter = context.random(Pass::Relief, 2);
        std::vector<std::int32_t> lift(content.kind.size(), 0);
        std::vector<std::uint8_t> raised(content.kind.size(), 0);
        for (std::int32_t y = 0; y < side; ++y) {
            for (std::int32_t x = 0; x < side; ++x) {
                const std::size_t i = cell(side, x, y);
                const std::int32_t stray = jitter.signedRange(numbers.stoneNoise);
                // Ridges and mine massifs have their own shape. The outermost ring stays on the ground,
                // so that the tiles a stonemason works from stay walkable.
                if (content.kind[i] != static_cast<std::uint8_t>(sim::TerrainKind::Stone) ||
                    masks.barrier.values[i] == kRock || content.pinned[i] != 0 || depth[i] < 2) {
                    continue;
                }
                const std::int32_t strength = 100 + signedSample(strengths, x, y) * 110 / 128;
                raised[i] = 1;
                lift[i] =
                    std::max(numbers.stoneLift[at(std::min(depth[i], 4) - 2)] * strength / 100 + stray, 0);
            }
        }
        // A tile dug out becomes the stand for the stone north of it while the corners it shares with
        // that stone are still partly raised. The hill therefore climbs gently from the south and from
        // its flanks, where a steeper face would be too steep to stand under; it may drop sharply north.
        // The ground may climb the same way, so the two together are held to less than a step that stops
        // walking.
        constexpr std::int32_t kStep = 16;       // map height units from one vertex to the next
        constexpr std::int32_t kWithGround = 18; // the same, the climb of the ground included
        for (std::int32_t y = side - 2; y >= 0; --y) {
            const auto limit = [&](std::int32_t x, std::int32_t from, std::int32_t row) {
                if (from >= 0 && from < side) {
                    const std::size_t here = cell(side, x, y);
                    const std::size_t there = cell(side, from, row);
                    const std::int32_t climb = content.under[here] - content.under[there];
                    lift[here] =
                        std::min(lift[here], std::max(lift[there] + std::min(kStep, kWithGround - climb), 0));
                }
            };
            for (std::int32_t x = 0; x < side; ++x) {
                for (std::int32_t dx = -1; dx <= 1; ++dx) {
                    limit(x, x + dx, y + 1);
                }
                limit(x, x - 1, y);
            }
            for (std::int32_t x = side - 1; x >= 0; --x) {
                limit(x, x + 1, y);
            }
        }
        for (std::size_t i = 0; i < lift.size(); ++i) {
            if (raised[i] != 0) {
                content.height[i] =
                    static_cast<std::uint8_t>(std::clamp(content.under[i] + lift[i], 0, kTop));
            }
        }
    }

    void limitSlopes(const Context& context, Content& content) {
        const std::int32_t side = context.side();
        const std::int32_t step = context.numbers.relief.maxStep;
        std::vector<std::int32_t> low(content.under.begin(), content.under.end());
        blendIntoPads(side, content, low);
        std::vector<std::int32_t> high = low;
        std::vector<std::int32_t> floor(low.size(), kUnreached);
        for (std::size_t i = 0; i < low.size(); ++i) {
            if (content.pinned[i] != 0) {
                floor[i] = content.under[i];
            }
        }
        std::vector<std::int32_t> ceiling = floor;
        envelope(side, low, step, false);
        envelope(side, high, step, true);
        envelope(side, floor, step, true);
        envelope(side, ceiling, step, false);
        for (std::size_t i = 0; i < low.size(); ++i) {
            if (content.pinned[i] != 0) {
                continue;
            }
            // The mean of both envelopes keeps the step limit and, unlike either alone, the overall level.
            std::int32_t height = (low[i] + high[i]) / 2;
            if (floor[i] != kUnreached) {
                height = std::min(std::max(height, floor[i]), ceiling[i]);
            }
            // What a mountain or an outcrop adds on top of the ground moves with it.
            content.height[i] =
                static_cast<std::uint8_t>(std::clamp(content.height[i] + height - content.under[i], 0, kTop));
            content.under[i] = static_cast<std::uint8_t>(height);
        }
    }

}
