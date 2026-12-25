#include "town_layout.hpp"

#include <kr/core/isqrt.hpp>

#include <algorithm>
#include <cstdlib>

namespace kr::mapgen::detail {

    namespace {

        constexpr std::int32_t kCellTiles = pencil::kCellTiles;
        // Swell of a line's radius along its course, per cent either way; more would eat into the ground
        // the plan keeps for towns and mines beside it.
        constexpr std::int32_t kSwing = 25;
        constexpr std::int32_t kGapReach = 3; // tiles a gap is kept open past each side of its line

        std::int32_t toVertex(std::int32_t sub) {
            return (sub + kSub / 2) / kSub;
        }

        Point onVertex(Point p) {
            return {toVertex(p.x) * kSub, toVertex(p.y) * kSub};
        }

        // Calls `visit(x, y)` for the vertices of a plan cell, `grow` vertices further out on every side.
        template <class Visit>
        void forCellVertices(const pencil::Plan& plan, std::int32_t c, std::int32_t side, std::int32_t grow,
                             const Visit& visit) {
            const std::int32_t x0 = c % plan.cellsWide * kCellTiles;
            const std::int32_t y0 = c / plan.cellsWide * kCellTiles;
            for (std::int32_t y = std::max(y0 - grow, 0); y <= std::min(y0 + kCellTiles + grow, side - 1);
                 ++y) {
                for (std::int32_t x = std::max(x0 - grow, 0); x <= std::min(x0 + kCellTiles + grow, side - 1);
                     ++x) {
                    visit(x, y);
                }
            }
        }

        // Takes the water off a river on both sides of a dry gap `gap` sub-units to either side of `at`, so
        // that each of its two ends is round and not cut straight across. `axis` points over the river and
        // `half` is the half width of its course there.
        void roundWaterEnds(VertexMask& barrier, Point at, Point axis, std::int32_t gap, std::int32_t half) {
            // As wide as the river can swell and fray to.
            const std::int64_t wide = half * (100 + kSwing) / 100 + kSub;
            const std::int64_t across = wide + kGapReach * kSub; // of the gap, to either side of the course
            const std::int64_t reach = gap + wide;               // along the river
            const auto box = static_cast<std::int32_t>((across + reach) / kSub) + 1;
            for (std::int32_t y = toVertex(at.y) - box; y <= toVertex(at.y) + box; ++y) {
                for (std::int32_t x = toVertex(at.x) - box; x <= toVertex(at.x) + box; ++x) {
                    if (!barrier.contains(x, y) || barrier.at(x, y) != kWater) {
                        continue;
                    }
                    const std::int64_t dx = std::int64_t{x} * kSub - at.x;
                    const std::int64_t dy = std::int64_t{y} * kSub - at.y;
                    const std::int64_t u = std::abs((dx * axis.x + dy * axis.y) / kSub);
                    const std::int64_t v = std::abs((dx * axis.y - dy * axis.x) / kSub);
                    const std::int64_t cap =
                        u < wide ? core::isqrt(static_cast<std::uint64_t>(wide * wide - u * u)) : 0;
                    if (u <= across && v < reach - cap) {
                        barrier.at(x, y) = kNoBarrier;
                    }
                }
            }
        }

        // Half the line's width, in sub-units, where its course passes nearest to `at`.
        std::int32_t halfAt(const pencil::Line& line, Point at) {
            std::int32_t least = -1;
            std::int32_t half = 0;
            for (std::size_t i = 1; i < line.points.size(); ++i) {
                const Point a = line.points[i - 1];
                const Point b = line.points[i];
                const std::int32_t steps = length(b.x - a.x, b.y - a.y) / kSub + 1;
                for (std::int32_t s = 0; s <= steps; ++s) {
                    const Point p{a.x + (b.x - a.x) * s / steps, a.y + (b.y - a.y) * s / steps};
                    const std::int32_t off = length(p.x - at.x, p.y - at.y);
                    if (least < 0 || off < least) {
                        least = off;
                        half = (line.widths[i - 1] * (steps - s) + line.widths[i] * s) * kSub / (2 * steps);
                    }
                }
            }
            return half;
        }

    }

    Layout layoutOf(const Context& context, const pencil::Plan& plan) {
        const std::int32_t side = context.side();
        Layout layout;
        for (std::int32_t p = 0; p < context.players; ++p) {
            layout.homes.push_back(onVertex(plan.nodes[at(p)].centre));
        }
        layout.regionOf.assign(at(side) * at(side), kNoTown);
        for (std::size_t p = 0; p < plan.towns.size(); ++p) {
            for (const std::int32_t c : plan.towns[p].cells) {
                forCellVertices(plan, c, side, 0, [&](std::int32_t x, std::int32_t y) {
                    layout.regionOf[cell(side, x, y)] = static_cast<std::uint8_t>(p);
                });
            }
        }
        for (const pencil::Line& line : plan.lines) {
            if (line.kind != pencil::LineKind::River || line.points.empty()) {
                continue;
            }
            std::int64_t width = 0;
            for (const std::int32_t w : line.widths) {
                width += w;
            }
            layout.rivers.push_back(
                {.points = line.points,
                 .radius = static_cast<std::int32_t>(width * kSub / (2 * std::ssize(line.widths)))});
        }
        layout.coal = layout.stone = layout.homes;
        for (const pencil::Deposit& deposit : plan.deposits) {
            if (deposit.kind == pencil::DepositKind::Coal || deposit.kind == pencil::DepositKind::Stone) {
                (deposit.kind == pencil::DepositKind::Coal ? layout.coal : layout.stone)[at(deposit.player)] =
                    deposit.at;
                continue;
            }
            layout.feet.push_back({.player = deposit.player,
                                   .iron = deposit.kind == pencil::DepositKind::Iron,
                                   .west = onVertex(deposit.at),
                                   .east = onVertex(deposit.end)});
        }
        layout.wood = VertexMask(side);
        const auto plant = [&](const std::vector<std::int32_t>& cells) {
            for (const std::int32_t c : cells) {
                forCellVertices(plan, c, side, 0,
                                [&](std::int32_t x, std::int32_t y) { layout.wood.at(x, y) = 1; });
            }
        };
        for (const pencil::Mass& mass : plan.masses) {
            if (mass.kind == pencil::MassKind::Wood) {
                plant(mass.cells);
            }
        }
        for (const pencil::Quarter& quarter : plan.quarters) {
            if (quarter.kind == pencil::QuarterKind::Wood) {
                plant(quarter.cells);
            }
        }
        return layout;
    }

    void rasterise(const Context& context, const pencil::Plan& plan, Layout& layout, Masks& masks) {
        const std::int32_t side = context.side();
        masks.barrier = VertexMask(side);
        masks.keepOpen = VertexMask(side);
        masks.stamped = VertexMask(side);
        VertexMask fringe(side);
        const core::ValueNoise swell = context.noise(Pass::Barriers, 1, 11);
        const core::ValueNoise ragged = context.noise(Pass::Barriers, 2, 5);
        // The plan's ways walk open ground only; what the sweep's swell and ragged edge add over them is
        // taken back.
        VertexMask walked(side);
        for (const pencil::Way& way : plan.ways) {
            stampPath(walked, way.points, 2 * kSub, 1);
        }
        // Rock first, so that a river cuts through a ridge where they meet.
        for (const bool water : {false, true}) {
            const std::uint8_t value = water ? kWater : kRock;
            // The narrowest sweeps that leave no way across.
            const std::int32_t least = water ? kSub * 3 / 2 : kSub * 9 / 4;
            const std::int32_t reach = water ? kSub : kSub * 5 / 2; // of the ragged fringe
            const pencil::LineKind kind = water ? pencil::LineKind::River : pencil::LineKind::Range;
            for (const pencil::Line& line : plan.lines) {
                if (line.kind != kind || line.points.empty()) {
                    continue;
                }
                for (std::size_t i = 0; i + 1 < line.points.size(); ++i) {
                    const Point p = line.points[i];
                    const std::int32_t wave = swell.sample(p.x / kSub, p.y / kSub).toInt() - 128;
                    const std::int32_t even = (line.widths[i] + line.widths[i + 1]) * kSub / 4;
                    const std::int32_t radius = std::max(even * (100 + wave * kSwing / 128) / 100, least);
                    stampSegment(masks.barrier, p, line.points[i + 1], radius, value);
                    stampSegment(fringe, p, line.points[i + 1], radius + reach, value);
                }
                for (std::size_t end = 0; end < line.ends.size(); ++end) {
                    if (line.ends[end] == pencil::LineEnd::Lake) {
                        const Point p = end == 0 ? line.points.front() : line.points.back();
                        const std::int32_t radius = pencil::kLakeRadius * kSub;
                        stampSegment(masks.barrier, p, p, radius, value);
                        stampSegment(fringe, p, p, radius + reach, value);
                    }
                }
            }
            for (const pencil::Mass& mass : plan.masses) {
                const bool closes =
                    water ? mass.kind == pencil::MassKind::Lake
                          : mass.kind == pencil::MassKind::Mountain || mass.kind == pencil::MassKind::Outcrop;
                if (!closes) {
                    continue;
                }
                for (const std::int32_t c : mass.cells) {
                    forCellVertices(plan, c, side, 1,
                                    [&](std::int32_t x, std::int32_t y) { fringe.at(x, y) = value; });
                    forCellVertices(plan, c, side, 0,
                                    [&](std::int32_t x, std::int32_t y) { masks.barrier.at(x, y) = value; });
                }
            }
            for (std::int32_t y = 0; y < side; ++y) {
                for (std::int32_t x = 0; x < side; ++x) {
                    if (fringe.at(x, y) == value && walked.at(x, y) == 0 &&
                        ragged.sample(x, y).toInt() > (water ? 170 : 148)) {
                        masks.barrier.at(x, y) = value;
                    }
                }
            }
        }

        for (const pencil::Crossing& crossing : plan.crossings) {
            if (crossing.kind == pencil::CrossingKind::Bridge ||
                crossing.kind == pencil::CrossingKind::Ford) {
                continue;
            }
            const std::int32_t half = halfAt(plan.lines[at(crossing.line)], crossing.at) + kGapReach * kSub;
            const Point aside{crossing.axis.x * half / kSub, crossing.axis.y * half / kSub};
            stampSegment(masks.keepOpen, {crossing.at.x - aside.x, crossing.at.y - aside.y},
                         {crossing.at.x + aside.x, crossing.at.y + aside.y}, (crossing.width + 1) * kSub / 2,
                         1);
        }
        for (const Point& home : layout.homes) {
            stampSegment(masks.keepOpen, home, home, (context.numbers.coreRadius + 2) * kSub, 1);
        }
        for (std::size_t i = 0; i < masks.barrier.values.size(); ++i) {
            // Water stays whole there, or a way would bite holes into river banks.
            if (masks.keepOpen.values[i] != 0 ||
                (walked.values[i] != 0 && masks.barrier.values[i] == kRock)) {
                masks.barrier.values[i] = kNoBarrier;
            }
        }
        for (const pencil::Crossing& crossing : plan.crossings) {
            if (crossing.kind == pencil::CrossingKind::Marsh) {
                roundWaterEnds(masks.barrier, crossing.at, crossing.axis, (crossing.width + 1) * kSub / 2,
                               halfAt(plan.lines[at(crossing.line)], crossing.at));
            }
        }
        // After the barriers, since a crossing is placed by the shape the water has in the end.
        layCrossings(context, plan, layout, masks);
        drainSpecks(masks.barrier);
        // Ways last and only over open ground: kept open earlier, one would bite holes into river banks.
        for (std::size_t i = 0; i < walked.values.size(); ++i) {
            if (walked.values[i] != 0 && masks.barrier.values[i] == kNoBarrier) {
                masks.keepOpen.values[i] = 1;
            }
        }
    }

}
