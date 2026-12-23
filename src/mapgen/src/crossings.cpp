#include "work.hpp"

#include <algorithm>
#include <cstdlib>

// Where a river is crossed, and which way it flows. A crossing keeps the river one river: its course is
// straightened along an axis or a diagonal of the grid, the water keeps one width right up to both sides,
// and what crosses it is a strip square to the course.
namespace kr::mapgen::detail {

    namespace {

        constexpr std::int32_t kZone = 3;   // tiles of even river beyond the gap the plan leaves
        constexpr std::int32_t kBlend = 9;  // tiles over which a straightened course returns to its own
        constexpr std::int32_t kTrack = 8;  // tiles a worn track runs on from a causeway
        constexpr std::int32_t kChord = 8;  // tiles to either side that give the course its direction
        constexpr std::int32_t kHold = 707; // per mille of a step a flow turn is kept for

        std::uint8_t kindByte(sim::TerrainKind kind) {
            return static_cast<std::uint8_t>(kind);
        }

        // The crossing laid on the vertex grid. u counts downstream from the centre and v across; on a
        // diagonal course both count along the grid's axes, so a tile's length is about 1.4 of them.
        struct Frame {
            std::int32_t x = 0; // centre vertex
            std::int32_t y = 0;
            Point flow;
            bool diagonal = false;
            std::int32_t low = 0;  // the strip that is walked, in u
            std::int32_t high = 0; //
            std::int32_t half = 0; // of the water, in v
            std::int32_t zone = 0; // of the even river, in u

            [[nodiscard]] std::int32_t u(std::int32_t vx, std::int32_t vy) const {
                return (vx - x) * flow.x + (vy - y) * flow.y;
            }
            [[nodiscard]] std::int32_t v(std::int32_t vx, std::int32_t vy) const {
                return (vy - y) * flow.x - (vx - x) * flow.y;
            }
            [[nodiscard]] bool strip(std::int32_t along) const { return along >= low && along <= high; }
        };

        Frame frameOf(const Opening& opening) {
            Frame frame;
            frame.x = opening.centre.x / kSub;
            frame.y = opening.centre.y / kSub;
            frame.flow = opening.flow;
            frame.diagonal = opening.flow.x != 0 && opening.flow.y != 0;
            const auto units = [&](std::int32_t tiles) {
                return frame.diagonal ? (tiles * 1414 + 500) / 1000 : tiles;
            };
            if (frame.diagonal) {
                // The walkable tiles of a diagonal strip are about 1.4 times its half width.
                frame.high = std::max((opening.width * 707 + 500) / 1000, 3);
                frame.low = -frame.high;
            } else {
                frame.low = -(opening.width / 2);
                frame.high = opening.width + frame.low;
            }
            frame.half = units(opening.water / kSub);
            frame.zone = units(opening.gap / kSub + kZone);
            return frame;
        }

        // Calls `visit(vertex x, vertex y, u, v)` for the vertices within `along` of the centre in u and
        // `across` in v.
        template <typename Visit>
        void forFrame(const Frame& frame, std::int32_t side, std::int32_t along, std::int32_t across,
                      const Visit& visit) {
            const std::int32_t reach = along + across;
            for (std::int32_t y = std::max(frame.y - reach, 0); y <= std::min(frame.y + reach, side - 1);
                 ++y) {
                for (std::int32_t x = std::max(frame.x - reach, 0); x <= std::min(frame.x + reach, side - 1);
                     ++x) {
                    const std::int32_t u = frame.u(x, y);
                    const std::int32_t v = frame.v(x, y);
                    if (std::abs(u) <= along && std::abs(v) <= across) {
                        visit(x, y, u, v);
                    }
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

    Point straighten(const Context& context, std::vector<Point>& path, std::size_t k, std::int32_t reach) {
        const std::vector<std::int32_t> arc = arcs(path);
        const std::int32_t total = arc.back();
        const std::size_t last = path.size() - 1;
        std::size_t from = k;
        std::size_t to = k;
        while (from > 0 && arc[k] - arc[from] < kChord * kSub) {
            --from;
        }
        while (to < last && arc[to] - arc[k] < kChord * kSub) {
            ++to;
        }
        const std::int32_t dx = path[to].x - path[from].x;
        const std::int32_t dy = path[to].y - path[from].y;
        // Within 22.5 degrees of an axis the axis, else the diagonal.
        const std::int64_t longer = std::max(std::abs(dx), std::abs(dy));
        const std::int64_t shorter = std::min(std::abs(dx), std::abs(dy));
        const bool diagonal = shorter * 1000 > longer * 414;
        const auto sign = [](std::int32_t value) { return value < 0 ? -1 : 1; };
        Point flow;
        flow.x = diagonal || std::abs(dx) >= std::abs(dy) ? sign(dx) : 0;
        flow.y = diagonal || std::abs(dx) < std::abs(dy) ? sign(dy) : 0;

        const std::int32_t high = context.size * kSub;
        const Point centre{std::clamp((path[k].x + kSub / 2) / kSub * kSub, 0, high),
                           std::clamp((path[k].y + kSub / 2) / kSub * kSub, 0, high)};
        for (std::size_t i = 1; i < last; ++i) {
            const std::int32_t along = arc[i] - arc[k];
            std::int32_t weight =
                std::clamp((reach + kBlend * kSub - std::abs(along)) * 1000 / (kBlend * kSub), 0, 1000);
            // The course still has to arrive at the junctions its ends share with other borders.
            const std::int32_t toEnd = std::min(arc[i], total - arc[i]);
            weight = std::min(weight, std::clamp((toEnd - 2 * kSub) * 1000 / (5 * kSub), 0, 1000));
            const std::int32_t step = along * (diagonal ? 707 : 1000) / 1000;
            const Point straight{centre.x + flow.x * step, centre.y + flow.y * step};
            path[i] = {std::clamp(path[i].x + (straight.x - path[i].x) * weight / 1000, 0, high),
                       std::clamp(path[i].y + (straight.y - path[i].y) * weight / 1000, 0, high)};
        }
        path[k] = centre;
        return flow;
    }

    void layCrossings(const Plan& plan, Masks& masks) {
        const std::int32_t side = masks.barrier.side;
        for (const Border& border : plan.borders) {
            for (const Opening& opening : border.openings) {
                if (opening.water == 0) {
                    continue;
                }
                const Frame frame = frameOf(opening);
                const std::int32_t margin = frame.diagonal ? 3 : 2;
                forFrame(frame, side, frame.zone, frame.half + margin,
                         [&](std::int32_t x, std::int32_t y, std::int32_t u, std::int32_t v) {
                             std::uint8_t& barrier = masks.barrier.at(x, y);
                             if (frame.strip(u)) {
                                 barrier = kNoBarrier;
                                 masks.keepOpen.at(x, y) = 1;
                             } else if (std::abs(v) <= frame.half) {
                                 barrier = kWater;
                             } else if (barrier == kWater) {
                                 barrier = kNoBarrier;
                             }
                         });
            }
        }
    }

    void paveCrossings(const Context& context, const Plan& plan, Content& content) {
        const std::int32_t side = context.side();
        const core::ValueNoise rough = context.noise(Pass::Ground, 3, 3);
        const std::uint8_t grass = kindByte(sim::TerrainKind::Grass);
        const std::uint8_t worn = kindByte(sim::TerrainKind::GrassDirt);
        const std::uint8_t dirt = kindByte(sim::TerrainKind::Dirt);
        for (const Border& border : plan.borders) {
            for (const Opening& opening : border.openings) {
                if (opening.water == 0) {
                    continue;
                }
                const Frame frame = frameOf(opening);
                const std::int32_t unit = frame.diagonal ? 2 : 1;
                const auto set = [&](std::size_t i, std::uint8_t kind) {
                    content.kind[i] = content.ground[i] = kind;
                };
                const auto lift = [&](std::size_t i, std::int32_t height) {
                    content.height[i] = content.under[i] =
                        static_cast<std::uint8_t>(std::clamp(height, 0, 100));
                };

                // The crossing lies level, between the heights of its two banks.
                const std::int32_t bank = (frame.half + unit + 1) / (frame.diagonal ? 2 : 1);
                std::int32_t level = 0;
                for (const std::int32_t to : {-bank, bank}) {
                    const std::int32_t x = std::clamp(frame.x - to * frame.flow.y, 0, side - 1);
                    const std::int32_t y = std::clamp(frame.y + to * frame.flow.x, 0, side - 1);
                    level += content.under[cell(side, x, y)];
                }
                level /= 2;

                const std::int32_t fade = 6 * unit; // past the zone the water returns to its own height
                forFrame(frame, side, frame.zone + fade, frame.half + unit,
                         [&](std::int32_t x, std::int32_t y, std::int32_t u, std::int32_t v) {
                             const std::size_t i = cell(side, x, y);
                             // One kind along the banks, so that no shore tile holds three.
                             if (isDry(content.kind[i])) {
                                 if (std::abs(u) <= frame.zone) {
                                     set(i, grass);
                                 }
                                 if (frame.strip(u)) {
                                     lift(i, level);
                                 }
                             } else if (content.kind[i] == kindByte(sim::TerrainKind::Water) &&
                                        std::abs(v) <= frame.half) {
                                 // A step in the water's surface shows as a dark or a bright line.
                                 const std::int32_t weight = std::min(frame.zone + fade - std::abs(u), fade);
                                 const std::int32_t own = content.height[i];
                                 lift(i, own + (level - kShoreStep - own) * weight / fade);
                             }
                         });

                // A worn track straight over the strip and on into the country. Its edges stay a vertex
                // clear of the water.
                const std::int32_t inner = frame.diagonal ? 2 : 1;
                const std::int32_t end = frame.half + kTrack * unit;
                forFrame(frame, side, std::max(-frame.low, frame.high), end,
                         [&](std::int32_t x, std::int32_t y, std::int32_t u, std::int32_t v) {
                             const std::size_t i = cell(side, x, y);
                             if (!isDry(content.kind[i])) {
                                 return;
                             }
                             const bool fading = std::abs(v) > end - 3 * unit;
                             const std::int32_t speck = rough.sample(x, y).toInt();
                             if (u >= frame.low + inner && u <= frame.high - inner) {
                                 set(i, fading || speck > 190 ? worn : dirt);
                             } else if (std::abs(v) > frame.half + unit && speck > 140 &&
                                        u >= frame.low + inner - 1 && u <= frame.high - inner + 1) {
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
