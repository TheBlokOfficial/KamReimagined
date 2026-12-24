#include "pencil_lines.hpp"

#include <algorithm>
#include <cstdlib>
#include <limits>

namespace kr::mapgen::pencil::detail {

    namespace {

        constexpr std::int32_t kStep = 12;      // tiles
        constexpr std::int32_t kWander = 12;    // of 64: how far a course turns from its first heading
        constexpr std::int32_t kStretches = 56; // apart, for two crossings
        constexpr std::int32_t kBeside = 16;    // between the edges of two lines that do not join
        constexpr std::int32_t kShortest = 40;  // of a later line

        bool inside(const Plan& plan, Point p, std::int32_t margin) {
            return p.x >= margin * kSub && p.y >= margin * kSub &&
                   p.x <= (plan.settings.width - margin) * kSub &&
                   p.y <= (plan.settings.height - margin) * kSub;
        }

        // The point where the segment from `from`, inside the map, to `to`, outside it, meets the edge.
        Point clipped(const Plan& plan, Point from, Point to) {
            const std::int32_t right = plan.settings.width * kSub;
            const std::int32_t bottom = plan.settings.height * kSub;
            Point p = to;
            if (p.x < 0 || p.x > right) {
                const std::int32_t x = std::clamp(p.x, 0, right);
                p = {x, from.y + (p.y - from.y) * (x - from.x) / (p.x - from.x)};
            }
            if (p.y < 0 || p.y > bottom) {
                const std::int32_t y = std::clamp(p.y, 0, bottom);
                p = {from.x + (p.x - from.x) * (y - from.y) / (p.y - from.y), y};
            }
            return p;
        }

        // Steps from `from` until the edge or for `steps` steps; `from` comes first. The turn is bounded so
        // that no course comes round to itself.
        std::vector<Point> walk(const Plan& plan, core::RandomStream& random, Point from,
                                std::int32_t heading, std::int32_t steps) {
            std::vector<Point> points{from};
            std::int32_t turn = 0;
            for (std::int32_t i = 0; i < steps; ++i) {
                turn = std::clamp(turn + random.between(-2, 2), -kWander, kWander);
                const Point step = stepAt(heading + turn, kStep * kSub);
                const Point last = points.back();
                const Point next{last.x + step.x, last.y + step.y};
                if (!inside(plan, next, 0)) {
                    const Point end = clipped(plan, last, next);
                    if (end != last) {
                        points.push_back(end);
                    }
                    break;
                }
                points.push_back(next);
            }
            return points;
        }

        bool onEdge(const Plan& plan, Point p) {
            return p.x == 0 || p.y == 0 || p.x == plan.settings.width * kSub ||
                   p.y == plan.settings.height * kSub;
        }

        void setWidths(const Plan& plan, core::RandomStream& random, Line& line) {
            const auto count = static_cast<std::int32_t>(line.points.size());
            line.widths.assign(line.points.size(), plan.intent.rangeWidth);
            if (line.kind == LineKind::River) {
                const std::int32_t source = random.between(5, 7);
                const std::int32_t mouth = source + random.between(2, 4);
                for (std::int32_t i = 0; i < count; ++i) {
                    line.widths[static_cast<std::size_t>(i)] =
                        source + (mouth - source) * i / std::max(count - 1, 1);
                }
            }
        }

        // A point on the edge and the heading into the map from there.
        std::pair<Point, std::int32_t> edgeStart(const Plan& plan, core::RandomStream& random) {
            const std::int32_t width = plan.settings.width;
            const std::int32_t height = plan.settings.height;
            std::int32_t along = random.below(2 * (width + height));
            const std::int32_t slant = random.between(-8, 8);
            if (along < width) {
                return {{along * kSub, 0}, 16 + slant};
            }
            along -= width;
            if (along < width) {
                return {{along * kSub, height * kSub}, 48 + slant};
            }
            along -= width;
            if (along < height) {
                return {{0, along * kSub}, slant};
            }
            return {{width * kSub, (along - height) * kSub}, 32 + slant};
        }

        bool keepsClear(const Work& work, const Line& line, std::span<const Sample> samples) {
            for (const Home& home : work.homes) {
                if (edgeDistanceSub(samples, home.centre) < 20 * kSub) {
                    return false;
                }
                // A range that serves a settlement takes the place of its box.
                if (home.served || serves(line, samples, home.centre)) {
                    continue;
                }
                if (std::ranges::any_of(samples, [&](const Sample& s) {
                        return boxDistanceSub(s.at, home.box) - s.half < 20 * kSub;
                    })) {
                    return false;
                }
            }
            return true;
        }

        // Lines neither cross nor run side by side: from a junction the later line draws away at every step
        // until there is ground between them, and keeps it from then on. `path` begins at the junction.
        bool keepsApart(std::span<const Sample> first, const Line& later, bool joined) {
            bool leaving = joined;
            std::int32_t before = std::numeric_limits<std::int32_t>::min();
            for (std::size_t i = joined ? 1 : 0; i < later.points.size(); ++i) {
                const Line piece{.kind = later.kind,
                                 .points = {later.points[i == 0 ? 0 : i - 1], later.points[i]},
                                 .widths = {later.widths[i], later.widths[i]}};
                const std::vector<Sample> samples = samplesOf(piece);
                const std::int32_t at = edgeDistanceSub(first, later.points[i]) - later.widths[i] * kSub / 2;
                if (leaving) {
                    if (at <= before) {
                        return false;
                    }
                    before = at;
                    leaving = at < kBeside * kSub;
                } else if (std::ranges::any_of(samples, [&](const Sample& s) {
                               return edgeDistanceSub(first, s.at) - s.half < kBeside * kSub;
                           })) {
                    return false;
                }
            }
            return true;
        }

    }

    Line drawFirstCourse(const Plan& plan, core::RandomStream& random) {
        const std::int32_t width = plan.settings.width;
        const std::int32_t height = plan.settings.height;
        const Point pivot{random.between(width / 4, width * 3 / 4) * kSub,
                          random.between(height / 4, height * 3 / 4) * kSub};
        const std::int32_t heading = random.below(64);
        constexpr std::int32_t kMost = 100; // more steps than the longest map takes
        std::vector<Point> points = walk(plan, random, pivot, heading + 32, kMost);
        std::ranges::reverse(points);
        const std::vector<Point> ahead = walk(plan, random, pivot, heading, kMost);
        points.insert(points.end(), ahead.begin() + 1, ahead.end());
        Line line{.kind = plan.intent.firstKind, .points = std::move(points)};
        setWidths(plan, random, line);
        return line;
    }

    bool takesTwoCrossings(const Plan& plan, const Line& line) {
        std::vector<Point> stretches;
        for (std::size_t i = 1; i < line.points.size(); ++i) {
            const Point a = line.points[i - 1];
            const Point b = line.points[i];
            const Point middle{(a.x + b.x) / 2, (a.y + b.y) / 2};
            const std::int32_t dx = std::abs(b.x - a.x);
            const std::int32_t dy = std::abs(b.y - a.y);
            // A bridge runs along a row or column: 4 of 64 of a turn either way, tan = 0.414.
            const bool straight = std::min(dx, dy) * 1000 <= std::max(dx, dy) * 414;
            if (inside(plan, middle, 8) && (line.kind == LineKind::Range || straight)) {
                stretches.push_back(middle);
            }
        }
        return std::ranges::any_of(stretches, [&](Point a) {
            return std::ranges::any_of(stretches,
                                       [&](Point b) { return distanceSub(a, b) >= kStretches * kSub; });
        });
    }

    std::optional<Line> drawLaterLine(const Work& work, core::RandomStream& random, LineKind kind) {
        const Plan& plan = work.plan;
        const Line& first = plan.lines.front();
        const std::vector<Sample> firstSamples = samplesOf(first);
        const bool river = kind == LineKind::River;

        LineEnd end = LineEnd::Edge;
        const std::int32_t choice = random.below(river ? 2 : 3);
        if (plan.intent.lead == Lead::Both) {
            end = LineEnd::Line;
        } else if (choice == 1 && (!river || first.kind == LineKind::River)) {
            end = LineEnd::Line;
        } else if (choice == 2) {
            end = LineEnd::Open;
        }

        Line line{.kind = kind};
        constexpr std::int32_t kMost = 100;
        if (end == LineEnd::Line) {
            std::vector<std::size_t> feet;
            for (std::size_t i = 0; i < firstSamples.size(); ++i) {
                if (inside(plan, firstSamples[i].at, 16)) {
                    feet.push_back(i);
                }
            }
            if (feet.empty()) {
                return std::nullopt;
            }
            const Sample& foot =
                firstSamples[feet[static_cast<std::size_t>(random.below(static_cast<int>(feet.size())))]];
            const auto s = static_cast<std::size_t>(foot.segment);
            const std::int32_t along = headingOf(
                {first.points[s + 1].x - first.points[s].x, first.points[s + 1].y - first.points[s].y});
            const std::int32_t across = along + (random.below(2) == 0 ? 16 : 48) + random.between(-4, 4);
            line.points = walk(plan, random, foot.at, across, kMost);
        } else {
            const auto [from, heading] = edgeStart(plan, random);
            const std::int32_t steps = end == LineEnd::Open ? random.between(4, 7) : kMost;
            line.points = walk(plan, random, from, heading, steps);
        }
        std::int32_t length = 0;
        for (std::size_t i = 1; i < line.points.size(); ++i) {
            length += distanceSub(line.points[i - 1], line.points[i]);
        }
        if (length < kShortest * kSub) {
            return std::nullopt;
        }
        if (end == LineEnd::Open && onEdge(plan, line.points.back())) {
            end = LineEnd::Edge;
        }
        line.ends = {end == LineEnd::Line ? LineEnd::Line : LineEnd::Edge,
                     end == LineEnd::Line ? LineEnd::Edge : end};
        line.joins = end == LineEnd::Line ? 0 : -1;

        setWidths(plan, random, line);
        if (!keepsApart(firstSamples, line, end == LineEnd::Line)) {
            return std::nullopt;
        }
        // A river flows into a river, but rises at a range.
        if (river && end == LineEnd::Line && first.kind == LineKind::River) {
            std::ranges::reverse(line.points);
            std::ranges::reverse(line.ends);
            setWidths(plan, random, line);
        }
        if (end == LineEnd::Open) {
            const std::size_t count = line.widths.size();
            for (std::size_t i = 0; i < 3 && i < count; ++i) {
                std::int32_t& width = line.widths[count - 1 - i];
                width = std::min(width, 4 + 2 * static_cast<std::int32_t>(i));
            }
        }
        if (!keepsClear(work, line, samplesOf(line))) {
            return std::nullopt;
        }
        return line;
    }

}
