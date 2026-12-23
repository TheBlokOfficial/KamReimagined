#include "work.hpp"

#include <algorithm>
#include <cstdlib>
#include <optional>

// Where a river is crossed, and which way it flows. The river keeps its own course and width; only what
// crosses it is regular, a strip of land along a row or a column, put where the water is narrow and runs
// about square to it.
namespace kr::mapgen::detail {

    namespace {

        constexpr std::int32_t kSearch = 32;   // tiles along the river a crossing may move to a better place
        constexpr std::int32_t kEndRoom = 4;   // tiles it keeps off the ends of its border
        constexpr std::int32_t kSeek = 6;      // vertices a line's water may lie off the line beside it
        constexpr std::int32_t kWidest = 30;   // water vertices past which a line runs along the river
        constexpr std::int32_t kSpan = 11;     // the longest water run a short straight deck can take
        constexpr std::int32_t kSquare = 3;    // the most its banks may be skewed
        constexpr std::int32_t kDryEnd = 4;    // vertices beyond each end that should hold no water
        constexpr std::int32_t kApproach = 6;  // tiles beyond each end kept free of rock and growth
        constexpr std::int32_t kTrack = 8;     // tiles a worn track runs on from a causeway
        constexpr std::int32_t kEaseBank = 4;  // vertices over which the ground meets a causeway's level
        constexpr std::int32_t kEaseWater = 6; // the same for the water's surface
        constexpr std::int32_t kChord = 8;     // tiles to either side that give the course its direction
        constexpr std::int32_t kHold = 707;    // per mille of a step a flow turn is kept for

        std::uint8_t kindByte(sim::TerrainKind kind) {
            return static_cast<std::uint8_t>(kind);
        }

        // The vertex at `along` of a strip on `line`.
        std::pair<std::int32_t, std::int32_t> vertexOf(bool northSouth, std::int32_t line,
                                                       std::int32_t along) {
            return northSouth ? std::pair{line, along} : std::pair{along, line};
        }

        struct Candidate {
            Crossing crossing;
            std::int32_t middle = 0; // of the water on the centre line, along the strip
            bool wet = false;        // water again close beyond an end
        };

        // The strip `width` tiles wide crossing the water at vertex (x, y) along the given axis, or nothing
        // where a line of it misses the water, follows it or runs off the map.
        std::optional<Candidate> measure(const VertexMask& barrier, std::int32_t x, std::int32_t y,
                                         std::int32_t width, bool northSouth) {
            const std::int32_t side = barrier.side;
            const std::int32_t centre = northSouth ? x : y;
            const std::int32_t first = centre - width / 2;
            if (first < 0 || first + width >= side) {
                return std::nullopt;
            }
            const auto water = [&](std::int32_t line, std::int32_t along) {
                const auto [vx, vy] = vertexOf(northSouth, line, along);
                return barrier.contains(vx, vy) && barrier.at(vx, vy) == kWater;
            };
            Candidate result;
            Crossing& crossing = result.crossing;
            crossing = {.northSouth = northSouth,
                        .firstLine = first,
                        .lastLine = first + width,
                        .from = side,
                        .to = -1};
            std::int32_t maxLow = 0;     // of the lines' first water vertices
            std::int32_t minHigh = side; // of their last ones
            // From the centre line outwards, each line looking for its water where the one before had it.
            for (const std::int32_t way : {1, -1}) {
                std::int32_t seed = northSouth ? y : x;
                for (std::int32_t line = way > 0 ? centre : centre - 1;
                     line >= first && line <= first + width; line += way) {
                    std::int32_t found = -1;
                    for (std::int32_t off = 0; off <= kSeek && found < 0; ++off) {
                        found = water(line, seed - off)   ? seed - off
                                : water(line, seed + off) ? seed + off
                                                          : -1;
                    }
                    if (found < 0) {
                        return std::nullopt;
                    }
                    std::int32_t low = found;
                    std::int32_t high = found;
                    while (water(line, low - 1)) {
                        --low;
                    }
                    while (water(line, high + 1)) {
                        ++high;
                    }
                    if (low < 1 || high > side - 2 || high - low >= kWidest) {
                        return std::nullopt;
                    }
                    seed = (low + high) / 2;
                    if (line == centre) {
                        result.middle = seed;
                    }
                    crossing.water = std::max(crossing.water, high - low + 1);
                    crossing.from = std::min(crossing.from, low - 1);
                    crossing.to = std::max(crossing.to, high + 1);
                    maxLow = std::max(maxLow, low);
                    minHigh = std::min(minHigh, high);
                    for (std::int32_t d = 2; d <= kDryEnd; ++d) {
                        result.wet = result.wet || water(line, low - d) || water(line, high + d);
                    }
                }
            }
            crossing.skew = std::max(maxLow - crossing.from - 1, crossing.to - 1 - minHigh);
            return result;
        }

        void layStrip(const Crossing& crossing, const core::ValueNoise& ragged, Masks& masks) {
            for (std::int32_t line = crossing.firstLine - 1; line <= crossing.lastLine + 1; ++line) {
                for (std::int32_t along = crossing.from - kApproach; along <= crossing.to + kApproach;
                     ++along) {
                    const auto [x, y] = vertexOf(crossing.northSouth, line, along);
                    if (!masks.barrier.contains(x, y)) {
                        continue;
                    }
                    std::uint8_t& barrier = masks.barrier.at(x, y);
                    const bool strip = line >= crossing.firstLine && line <= crossing.lastLine &&
                                       along >= crossing.from && along <= crossing.to;
                    // A vertex of land here and there, so that the sides of the strip are not ruled.
                    const bool spit = (line == crossing.firstLine - 1 || line == crossing.lastLine + 1) &&
                                      along >= crossing.from && along <= crossing.to &&
                                      ragged.sample(x, y).toInt() > 140;
                    // Other water outside the strip stays, so that no other river is cut open.
                    if (strip || spit || barrier == kRock) {
                        barrier = kNoBarrier;
                    }
                    masks.keepOpen.at(x, y) = 1;
                }
            }
        }

        bool isDry(std::uint8_t kind) {
            return kind == kindByte(sim::TerrainKind::Grass) ||
                   kind == kindByte(sim::TerrainKind::GrassDirt) ||
                   kind == kindByte(sim::TerrainKind::Dirt) || kind == kindByte(sim::TerrainKind::CoastSand);
        }

        // Quarter turns at which open water drifts along (dx, dy): up and right, then clockwise.
        std::uint8_t turnOf(std::int32_t dx, std::int32_t dy) {
            if (dx >= 0) {
                return dy <= 0 ? 0 : 1;
            }
            return dy > 0 ? 2 : 3;
        }

    }

    void layCrossings(const Context& context, Plan& plan, Masks& masks) {
        std::vector<Opening*> crossed;
        for (Border& border : plan.borders) {
            for (Opening& opening : border.openings) {
                if (opening.river) {
                    crossed.push_back(&opening);
                }
            }
        }
        const std::int32_t spacing = context.numbers.openingSpacing * kSub;
        const core::ValueNoise ragged = context.noise(Pass::Barriers, 3, 2);
        for (Border& border : plan.borders) {
            const std::vector<std::int32_t> arc = arcs(border.path);
            const std::int32_t total = arc.back();
            for (Opening& opening : border.openings) {
                if (!opening.river) {
                    continue;
                }
                const std::int32_t planned = arc[opening.index];
                std::optional<Candidate> best;
                std::size_t bestIndex = opening.index;
                std::int32_t bestCost = 0;
                for (std::size_t k = 1; k + 1 < border.path.size(); ++k) {
                    const std::int32_t moved = std::abs(arc[k] - planned);
                    if (k != opening.index &&
                        (moved > kSearch * kSub || std::min(arc[k], total - arc[k]) < kEndRoom * kSub)) {
                        continue;
                    }
                    const Point p = border.path[k];
                    for (const bool northSouth : {false, true}) {
                        const std::optional<Candidate> candidate =
                            measure(masks.barrier, (p.x + kSub / 2) / kSub, (p.y + kSub / 2) / kSub,
                                    opening.width, northSouth);
                        if (!candidate) {
                            continue;
                        }
                        const Crossing& crossing = candidate->crossing;
                        std::int32_t cost = crossing.water * 10 + crossing.skew * 8 + moved * 2 / kSub;
                        // A long causeway is a ruled line across the land.
                        cost += crossing.water > kSpan ? 200 + (crossing.water - kSpan) * 30 : 0;
                        cost += crossing.skew > kSquare ? 100 : 0;
                        cost += candidate->wet ? 400 : 0;
                        // Two crossings close together leave a pond between them.
                        const bool crowded = std::ranges::any_of(crossed, [&](const Opening* other) {
                            return other != &opening &&
                                   length(other->centre.x - p.x, other->centre.y - p.y) < spacing;
                        });
                        cost += crowded ? 300 : 0;
                        if (!best || cost < bestCost) {
                            best = candidate;
                            bestIndex = k;
                            bestCost = cost;
                        }
                    }
                }
                if (!best) {
                    continue;
                }
                opening.crossing = best->crossing;
                opening.index = bestIndex;
                const Point p = border.path[bestIndex];
                const auto [x, y] = vertexOf(
                    best->crossing.northSouth,
                    (best->crossing.northSouth ? p.x + kSub / 2 : p.y + kSub / 2) / kSub, best->middle);
                opening.centre = {x * kSub, y * kSub};
                opening.gap = (std::min(best->crossing.water, kSpan) + opening.width + 2) * kSub / 2;
                layStrip(best->crossing, ragged, masks);
            }
        }
    }

    void paveCrossings(const Context& context, const Plan& plan, Content& content) {
        const std::int32_t side = context.side();
        const core::ValueNoise rough = context.noise(Pass::Ground, 3, 3);
        const std::uint8_t worn = kindByte(sim::TerrainKind::GrassDirt);
        const std::uint8_t dirt = kindByte(sim::TerrainKind::Dirt);
        for (const Border& border : plan.borders) {
            for (const Opening& opening : border.openings) {
                const Crossing& crossing = opening.crossing;
                if (crossing.water == 0) {
                    continue;
                }
                const auto set = [&](std::size_t i, std::uint8_t kind) {
                    content.kind[i] = content.ground[i] = kind;
                };
                const auto lift = [&](std::size_t i, std::int32_t height) {
                    content.height[i] = content.under[i] =
                        static_cast<std::uint8_t>(std::clamp(height, 0, 100));
                };
                // Calls `visit(x, y, line, along)` for the vertices up to `aside` lines beside the strip
                // and `beyond` vertices past its ends.
                const auto around = [&](std::int32_t aside, std::int32_t beyond, const auto& visit) {
                    for (std::int32_t line = crossing.firstLine - aside; line <= crossing.lastLine + aside;
                         ++line) {
                        for (std::int32_t along = crossing.from - beyond; along <= crossing.to + beyond;
                             ++along) {
                            const auto [x, y] = vertexOf(crossing.northSouth, line, along);
                            if (x >= 0 && y >= 0 && x < side && y < side) {
                                visit(x, y, line, along);
                            }
                        }
                    }
                };
                const auto pastEnd = [&](std::int32_t along) {
                    return std::max({crossing.from - along, along - crossing.to, 0});
                };

                // The crossing lies level, between the heights of its two banks.
                const std::int32_t middle = (crossing.firstLine + crossing.lastLine) / 2;
                std::int32_t level = 0;
                for (const std::int32_t end : {crossing.from, crossing.to}) {
                    const auto [x, y] = vertexOf(crossing.northSouth, middle, end);
                    level += content.under[cell(side, x, y)];
                }
                level /= 2;

                around(kEaseWater, kEaseWater,
                       [&](std::int32_t x, std::int32_t y, std::int32_t line, std::int32_t along) {
                           const std::size_t i = cell(side, x, y);
                           const std::int32_t aside =
                               std::max({crossing.firstLine - line, line - crossing.lastLine, 0});
                           const std::int32_t own = content.height[i];
                           if (isDry(content.kind[i])) {
                               if (aside == 0 && pastEnd(along) < kEaseBank) {
                                   lift(i, own + (level - own) * (kEaseBank - pastEnd(along)) / kEaseBank);
                               }
                           } else if (content.kind[i] == kindByte(sim::TerrainKind::Water)) {
                               // A step in the water's surface shows as a dark or a bright line.
                               const std::int32_t weight =
                                   std::max(kEaseWater - std::max(aside, pastEnd(along)), 0);
                               lift(i, own + (level - kShoreStep - own) * weight / kEaseWater);
                           }
                       });

                // A worn track straight over the strip and on into the country. Its edges stay a vertex
                // clear of the water.
                around(0, kTrack, [&](std::int32_t x, std::int32_t y, std::int32_t line, std::int32_t along) {
                    const std::size_t i = cell(side, x, y);
                    if (!isDry(content.kind[i])) {
                        return;
                    }
                    const bool fading = pastEnd(along) > kTrack - 3;
                    const std::int32_t speck = rough.sample(x, y).toInt();
                    if (line > crossing.firstLine && line < crossing.lastLine) {
                        set(i, fading || speck > 190 ? worn : dirt);
                    } else if (pastEnd(along) > 1 && speck > 140) {
                        set(i, worn);
                    }
                });
            }
        }
    }

    VertexMask flowTurns(const Context& context, const Plan& plan) {
        VertexMask turns(context.side());
        // Backwards, so that where two rivers meet the one chosen first, the main one, is written last.
        for (auto chain = plan.chains.rbegin(); chain != plan.chains.rend(); ++chain) {
            if (chain->material != Material::Water) {
                continue;
            }
            const std::vector<Point> points = course(plan, *chain);
            const std::int32_t reach = chain->radius * 3 / 2 + 4 * kSub;
            std::int32_t turn = -1;
            for (std::size_t i = 0; i + 1 < points.size(); ++i) {
                const Point a = points[i >= kChord ? i - kChord : 0];
                const Point b = points[std::min(i + kChord, points.size() - 1)];
                const std::int32_t dx = b.x - a.x;
                const std::int32_t dy = b.y - a.y;
                // A turn is held until the course points well away from it, so that a reach near the line
                // between two does not flicker.
                const std::int64_t along = std::int64_t{turn == 0 || turn == 1 ? dx : -dx} +
                                           std::int64_t{turn == 1 || turn == 2 ? dy : -dy};
                if (turn < 0 || along * 1000 < std::int64_t{length(dx, dy)} * kHold) {
                    turn = turnOf(dx, dy);
                }
                stampSegment(turns, points[i], points[i + 1], reach, static_cast<std::uint8_t>(turn + 1));
            }
        }
        return turns;
    }

}
