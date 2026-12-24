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
        constexpr std::int32_t kShortest = 40;  // of a line from a junction to the edge
        constexpr std::int32_t kEndRoom = 12;   // between an end inside the map and its edge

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

        // Half the ranges run about east to west: only such a course can carry mines, which face south.
        bool drawFlat(core::RandomStream& random, LineKind kind) {
            return kind == LineKind::Range && random.below(2) == 0;
        }

        // A point on the edge and the heading into the map from there; `flat` takes the west or east edge.
        std::pair<Point, std::int32_t> edgeStart(const Plan& plan, core::RandomStream& random, bool flat) {
            const std::int32_t width = plan.settings.width;
            const std::int32_t height = plan.settings.height;
            std::int32_t along =
                flat ? 2 * width + random.below(2 * height) : random.below(2 * (width + height));
            const std::int32_t slant = flat ? random.between(-4, 4) : random.between(-8, 8);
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
                // Nor may a line pass between a settlement and its feet on the first line.
                if (home.served &&
                    separates(line, home.centre,
                              {home.foot + (kIronFoot + kGoldFoot) / 2 * kSub, home.centre.y - 20 * kSub})) {
                    return false;
                }
                // A range that serves a settlement takes the place of its box.
                if (home.served || servedFoot(line, samples, home.centre, home.offset)) {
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
        // until there is ground between them, and keeps it from then on. A joined `later` begins at the
        // junction.
        bool keepsApart(std::span<const Sample> other, const Line& later, bool joined) {
            const auto tooNear = [&](const Sample& s) {
                return edgeDistanceSub(other, s.at) - s.half < kBeside * kSub;
            };
            if (!joined) {
                return std::ranges::none_of(samplesOf(later), tooNear);
            }
            bool leaving = true;
            std::int32_t before = std::numeric_limits<std::int32_t>::min();
            for (std::size_t i = 1; i < later.points.size(); ++i) {
                const Line piece{.kind = later.kind,
                                 .points = {later.points[i - 1], later.points[i]},
                                 .widths = {later.widths[i], later.widths[i]}};
                const std::int32_t at = edgeDistanceSub(other, later.points[i]) - later.widths[i] * kSub / 2;
                if (leaving) {
                    if (at <= before) {
                        return false;
                    }
                    before = at;
                    leaving = at < kBeside * kSub;
                } else if (std::ranges::any_of(samplesOf(piece), tooNear)) {
                    return false;
                }
            }
            return true;
        }

        // Steps of a line that ends inside the map: 35 to 75 % of the shorter side, so that it still reads
        // as one large form.
        std::int32_t drawSteps(const Plan& plan, core::RandomStream& random) {
            const std::int32_t shorter = std::min(plan.settings.width, plan.settings.height);
            const std::int32_t length = shorter * random.between(35, 75) / 100;
            return std::max((length + kStep / 2) / kStep, 3);
        }

        // A walk of exactly `steps` steps that ends well inside the map, or nothing.
        std::optional<std::vector<Point>> walkInside(const Plan& plan, core::RandomStream& random, Point from,
                                                     std::int32_t heading, std::int32_t steps) {
            std::vector<Point> points = walk(plan, random, from, heading, steps);
            if (static_cast<std::int32_t>(points.size()) != steps + 1 ||
                !inside(plan, points.back(), kEndRoom)) {
                return std::nullopt;
            }
            return points;
        }

        // The course of a line that rests on no other, from the edge where it touches it.
        std::optional<std::vector<Point>> freeCourse(const Plan& plan, core::RandomStream& random,
                                                     LineKind kind, Reach reach) {
            constexpr std::int32_t kMost = 100; // more steps than the longest map takes
            if (reach == Reach::Inside) {
                const Point from{random.between(kEndRoom, plan.settings.width - kEndRoom) * kSub,
                                 random.between(kEndRoom, plan.settings.height - kEndRoom) * kSub};
                const std::int32_t heading = random.below(64);
                const std::int32_t steps = drawSteps(plan, random);
                return walkInside(plan, random, from, heading, steps);
            }
            const auto [from, heading] = edgeStart(plan, random, drawFlat(random, kind));
            if (reach == Reach::FromEdge) {
                const std::int32_t steps = drawSteps(plan, random);
                return walkInside(plan, random, from, heading, steps);
            }
            std::vector<Point> points = walk(plan, random, from, heading, kMost);
            if (!onEdge(plan, points.back())) {
                return std::nullopt;
            }
            return points;
        }

        // What an end inside the map lies in.
        LineEnd insideEnd(LineKind kind, core::RandomStream& random) {
            if (kind == LineKind::Range) {
                return LineEnd::Open;
            }
            return random.below(2) == 0 ? LineEnd::Lake : LineEnd::Marsh;
        }

        // Widths, a range narrowing where it runs out into open ground.
        void shape(const Plan& plan, core::RandomStream& random, Line& line) {
            setWidths(plan, random, line);
            const std::size_t count = line.widths.size();
            for (std::size_t end = 0; end < line.ends.size(); ++end) {
                for (std::size_t i = 0; line.ends[end] == LineEnd::Open && i < 3 && i < count; ++i) {
                    std::int32_t& width = line.widths[end == 0 ? i : count - 1 - i];
                    width = std::min(width, 4 + 2 * static_cast<std::int32_t>(i));
                }
            }
        }

        void turnRound(Line& line) {
            std::ranges::reverse(line.points);
            std::ranges::reverse(line.ends);
        }

        // The ends and widths of a course that rests on no other line.
        Line freeLine(const Plan& plan, core::RandomStream& random, LineKind kind, Reach reach,
                      std::vector<Point> points) {
            Line line{.kind = kind, .points = std::move(points)};
            if (reach != Reach::Across) {
                line.ends[1] = insideEnd(kind, random);
            }
            if (reach == Reach::Inside) {
                line.ends[0] = insideEnd(kind, random);
            }
            // A river may as well rise inside the map and leave it.
            if (random.below(2) == 0) {
                turnRound(line);
            }
            shape(plan, random, line);
            return line;
        }

        // A range that passes north of a settlement still without one, to carry its mines.
        std::optional<std::vector<Point>> servingCourse(const Work& work, core::RandomStream& random,
                                                        Reach reach) {
            const Plan& plan = work.plan;
            std::vector<Point> wanting;
            for (const Home& home : work.homes) {
                if (!home.served) {
                    wanting.push_back(home.centre);
                }
            }
            if (wanting.empty()) {
                return std::nullopt;
            }
            const Point home =
                wanting[static_cast<std::size_t>(random.below(static_cast<std::int32_t>(wanting.size())))];
            const Point pivot{home.x + random.between(-12, 12) * kSub,
                              home.y - (plan.intent.rangeWidth / 2 + random.between(22, 34)) * kSub};
            if (!inside(plan, pivot, kEndRoom)) {
                return std::nullopt;
            }
            constexpr std::int32_t kMost = 100;
            const std::int32_t heading = (random.below(2) == 0 ? 0 : 32) + random.between(-4, 4);
            const std::int32_t behind = reach == Reach::Inside ? random.between(2, 4) : kMost;
            const std::int32_t before = reach == Reach::Across ? kMost : random.between(2, 4);
            std::vector<Point> points = walk(plan, random, pivot, heading + 32, behind);
            std::ranges::reverse(points);
            const std::vector<Point> ahead = walk(plan, random, pivot, heading, before);
            points.insert(points.end(), ahead.begin() + 1, ahead.end());
            const auto fitsEnd = [&](Point end, bool edge) {
                return edge ? onEdge(plan, end) : inside(plan, end, kEndRoom);
            };
            if (points.size() < 2 || !fitsEnd(points.front(), reach != Reach::Inside) ||
                !fitsEnd(points.back(), reach == Reach::Across)) {
                return std::nullopt;
            }
            return points;
        }

        // A course from a point of one of the plan's lines, squarely away from it.
        std::optional<Line> joinedLine(const Plan& plan, core::RandomStream& random, LineKind kind,
                                       Reach reach) {
            const auto joins =
                static_cast<std::size_t>(random.below(static_cast<std::int32_t>(plan.lines.size())));
            const Line& on = plan.lines[joins];
            std::vector<Sample> feet = samplesOf(on);
            std::erase_if(feet, [&](const Sample& s) { return !inside(plan, s.at, 16); });
            if (feet.empty()) {
                return std::nullopt;
            }
            const Sample& foot =
                feet[static_cast<std::size_t>(random.below(static_cast<std::int32_t>(feet.size())))];
            const auto s = static_cast<std::size_t>(foot.segment);
            const std::int32_t along =
                headingOf({on.points[s + 1].x - on.points[s].x, on.points[s + 1].y - on.points[s].y});
            const std::int32_t across = along + (random.below(2) == 0 ? 16 : 48) + random.between(-4, 4);

            Line line{.kind = kind, .joins = static_cast<std::int32_t>(joins)};
            line.ends = {LineEnd::Line, LineEnd::Edge};
            if (reach == Reach::Inside) {
                const std::int32_t steps = drawSteps(plan, random);
                auto points = walkInside(plan, random, foot.at, across, steps);
                if (!points) {
                    return std::nullopt;
                }
                line.points = std::move(*points);
                line.ends[1] = insideEnd(kind, random);
            } else {
                line.points = walk(plan, random, foot.at, across, 100);
                std::int32_t length = 0;
                for (std::size_t i = 1; i < line.points.size(); ++i) {
                    length += distanceSub(line.points[i - 1], line.points[i]);
                }
                if (!onEdge(plan, line.points.back()) || length < kShortest * kSub) {
                    return std::nullopt;
                }
            }
            shape(plan, random, line);
            return line;
        }

    }

    Reach drawReach(core::RandomStream& random) {
        const std::int32_t draw = random.below(1000);
        return draw < 333 ? Reach::Across : draw < 833 ? Reach::FromEdge : Reach::Inside;
    }

    bool cutsMap(const Line& line) {
        return line.ends[0] == LineEnd::Edge && line.ends[1] == LineEnd::Edge;
    }

    std::optional<Line> drawFirstCourse(const Plan& plan, core::RandomStream& random, Reach reach) {
        if (reach != Reach::Across) {
            auto points = freeCourse(plan, random, plan.intent.firstKind, reach);
            if (!points) {
                return std::nullopt;
            }
            return freeLine(plan, random, plan.intent.firstKind, reach, std::move(*points));
        }
        // Through a point away from the edges, so that the line does not just cut a corner off.
        const std::int32_t width = plan.settings.width;
        const std::int32_t height = plan.settings.height;
        const Point pivot{random.between(width / 6, width * 5 / 6) * kSub,
                          random.between(height / 6, height * 5 / 6) * kSub};
        const std::int32_t heading = drawFlat(random, plan.intent.firstKind)
                                         ? (random.below(2) == 0 ? 0 : 32) + random.between(-4, 4)
                                         : random.below(64);
        constexpr std::int32_t kMost = 100;
        std::vector<Point> points = walk(plan, random, pivot, heading + 32, kMost);
        std::ranges::reverse(points);
        const std::vector<Point> ahead = walk(plan, random, pivot, heading, kMost);
        points.insert(points.end(), ahead.begin() + 1, ahead.end());
        Line line{.kind = plan.intent.firstKind, .points = std::move(points)};
        shape(plan, random, line);
        return line;
    }

    bool takesCrossings(const Plan& plan, const Line& line) {
        if (!cutsMap(line) && line.kind == LineKind::Range) {
            return true;
        }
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
        if (!cutsMap(line)) {
            return !stretches.empty();
        }
        return std::ranges::any_of(stretches, [&](Point a) {
            return std::ranges::any_of(stretches,
                                       [&](Point b) { return distanceSub(a, b) >= kStretches * kSub; });
        });
    }

    std::optional<Line> drawLaterLine(const Work& work, core::RandomStream& random, LineKind kind,
                                      Reach reach, bool serving) {
        const Plan& plan = work.plan;
        std::optional<Line> line;
        if (serving && kind == LineKind::Range) {
            if (auto points = servingCourse(work, random, reach)) {
                line = freeLine(plan, random, kind, reach, std::move(*points));
            }
        } else if (reach != Reach::Across && random.below(3) == 0) {
            line = joinedLine(plan, random, kind, reach);
        } else if (auto points = freeCourse(plan, random, kind, reach)) {
            line = freeLine(plan, random, kind, reach, std::move(*points));
        }
        if (!line) {
            return std::nullopt;
        }
        for (std::size_t l = 0; l < plan.lines.size(); ++l) {
            if (!keepsApart(samplesOf(plan.lines[l]), *line, static_cast<std::int32_t>(l) == line->joins)) {
                return std::nullopt;
            }
        }
        // A river flows into a river, but rises at a range.
        if (kind == LineKind::River && line->joins >= 0 &&
            plan.lines[static_cast<std::size_t>(line->joins)].kind == LineKind::River) {
            turnRound(*line);
            shape(plan, random, *line);
        }
        if (!keepsClear(work, *line, samplesOf(*line))) {
            return std::nullopt;
        }
        return line;
    }

}
