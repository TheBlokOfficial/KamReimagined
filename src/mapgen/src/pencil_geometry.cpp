#include "pass.hpp"
#include "pencil_work.hpp"

#include <kr/core/isqrt.hpp>
#include <kr/sim/rng_domain.hpp>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <limits>

namespace kr::mapgen::pencil::detail {

    namespace {

        // sin of 0..16 sixty-fourths of a turn, times 4096.
        constexpr std::array<std::int32_t, 17> kSine{0,    401,  799,  1189, 1567, 1931, 2276, 2598, 2896,
                                                     3166, 3406, 3612, 3784, 3920, 4017, 4076, 4096};

        std::int32_t sine(std::int32_t heading) {
            const std::int32_t h = heading & 63;
            const std::int32_t quarter = h & 15;
            const std::int32_t value =
                kSine[static_cast<std::size_t>((h & 16) != 0 ? 16 - quarter : quarter)];
            return h < 32 ? value : -value;
        }

    }

    core::RandomStream stream(const Plan& plan, std::size_t stage, std::int32_t thing) {
        return core::RandomStream(
            {.seed = plan.settings.seed,
             .domain = static_cast<std::uint16_t>(sim::RngDomain::MapGen),
             .salt = static_cast<std::uint16_t>(mapgen::detail::Pass::Plan),
             .subject = static_cast<std::uint32_t>(stage << 24) | static_cast<std::uint32_t>(thing),
             .nonce = plan.draws[stage - 1]});
    }

    std::int32_t distanceSub(Point a, Point b) {
        const std::int64_t dx = a.x - b.x;
        const std::int64_t dy = a.y - b.y;
        return static_cast<std::int32_t>(core::isqrt(static_cast<std::uint64_t>(dx * dx + dy * dy)));
    }

    std::int32_t boxDistanceSub(Point point, const Box& box) {
        const Point nearest{std::clamp(point.x, box.x0 * kSub, box.x1 * kSub),
                            std::clamp(point.y, box.y0 * kSub, box.y1 * kSub)};
        return distanceSub(point, nearest);
    }

    Point stepAt(std::int32_t heading, std::int32_t length) {
        return {sine(heading + 16) * length / 4096, sine(heading) * length / 4096};
    }

    std::int32_t headingOf(Point vector) {
        std::int32_t best = 0;
        std::int64_t most = std::numeric_limits<std::int64_t>::min();
        for (std::int32_t heading = 0; heading < 64; ++heading) {
            const std::int64_t dot =
                std::int64_t{vector.x} * sine(heading + 16) + std::int64_t{vector.y} * sine(heading);
            if (dot > most) {
                most = dot;
                best = heading;
            }
        }
        return best;
    }

    std::vector<Sample> samplesOf(const Line& line) {
        std::vector<Sample> samples;
        for (std::size_t s = 0; s + 1 < line.points.size(); ++s) {
            const Point a = line.points[s];
            const Point b = line.points[s + 1];
            const std::int32_t steps = distanceSub(a, b) / kSub + 1;
            for (std::int32_t i = 0; i <= steps; ++i) {
                samples.push_back(
                    {.at = {a.x + (b.x - a.x) * i / steps, a.y + (b.y - a.y) * i / steps},
                     .half = (line.widths[s] * (steps - i) + line.widths[s + 1] * i) * kSub / (2 * steps),
                     .segment = static_cast<std::int32_t>(s)});
            }
        }
        for (std::size_t end = 0; end < line.ends.size(); ++end) {
            if (line.ends[end] == LineEnd::Lake) {
                samples.push_back(
                    {.at = end == 0 ? line.points.front() : line.points.back(),
                     .half = kLakeRadius * kSub,
                     .segment = end == 0 ? 0 : static_cast<std::int32_t>(line.points.size()) - 2});
            }
        }
        return samples;
    }

    std::int32_t edgeDistanceSub(std::span<const Sample> line, Point point) {
        std::int32_t least = std::numeric_limits<std::int32_t>::max();
        for (const Sample& sample : line) {
            least = std::min(least, distanceSub(sample.at, point) - sample.half);
        }
        return least;
    }

    bool separates(const Line& line, Point a, Point b) {
        // Which side of the way from `p` to `q` the point `r` is on.
        const auto side = [](Point p, Point q, Point r) {
            const std::int64_t cross =
                std::int64_t{q.x - p.x} * (r.y - p.y) - std::int64_t{q.y - p.y} * (r.x - p.x);
            return cross > 0;
        };
        for (std::size_t i = 1; i < line.points.size(); ++i) {
            const Point c = line.points[i - 1];
            const Point d = line.points[i];
            if (side(a, b, c) != side(a, b, d) && side(c, d, a) != side(c, d, b)) {
                return true;
            }
        }
        return false;
    }

    std::optional<std::int32_t> servedFoot(const Line& line, std::span<const Sample> samples, Point centre,
                                           std::int32_t offset) {
        if (line.kind != LineKind::Range) {
            return std::nullopt;
        }
        constexpr std::int32_t kSpan = kIronFoot + kGoldFoot;
        constexpr std::int32_t kAside = 24;                 // how far east or west the feet may stand
        constexpr std::int32_t kReach = kAside + kSpan / 2; // of the columns looked at
        std::array<bool, 2 * kReach + 1> covered{};
        for (const Sample& sample : samples) {
            const std::int32_t north = centre.y - (sample.at.y + sample.half);
            const std::int32_t from = sample.at.x - centre.x;
            if (north < 20 * kSub || north > 44 * kSub || std::abs(from) > (kReach + 1) * kSub) {
                continue;
            }
            const auto s = static_cast<std::size_t>(sample.segment);
            const std::int32_t run = std::abs(line.points[s + 1].x - line.points[s].x);
            const std::int32_t rise = std::abs(line.points[s + 1].y - line.points[s].y);
            // Within 30 degrees of east-west: tan 30 = 0.577.
            if (rise * 1000 > run * 577) {
                continue;
            }
            for (std::int32_t dx = -kReach; dx <= kReach; ++dx) {
                if (std::abs(from - dx * kSub) <= kSub && oreInReach(dx, north / kSub)) {
                    covered[static_cast<std::size_t>(dx + kReach)] = true;
                }
            }
        }
        std::optional<std::int32_t> best;
        std::int32_t least = 0;
        for (std::int32_t aside = -kAside; aside <= kAside; ++aside) {
            const auto first = covered.begin() + (aside - kSpan / 2 + kReach);
            if (std::all_of(first, first + kSpan + 1, [](bool c) { return c; }) &&
                (!best || std::abs(aside - offset) < least)) {
                least = std::abs(aside - offset);
                best = centre.x + (aside - kSpan / 2) * kSub;
            }
        }
        return best;
    }

    std::vector<std::int32_t> openAreas(const Plan& plan) {
        std::vector<std::int32_t> area(plan.cells.size(), -1);
        std::vector<std::int32_t> open;
        std::int32_t count = 0;
        for (std::int32_t c = 0; c < static_cast<std::int32_t>(plan.cells.size()); ++c) {
            const auto i = static_cast<std::size_t>(c);
            if (area[i] >= 0 || plan.cells[i].closed != Closed::None) {
                continue;
            }
            area[i] = count;
            open.assign(1, c);
            while (!open.empty()) {
                const std::int32_t cell = open.back();
                open.pop_back();
                forNeighbours(plan, cell, [&](std::int32_t next, bool) {
                    if (area[static_cast<std::size_t>(next)] < 0) {
                        area[static_cast<std::size_t>(next)] = count;
                        open.push_back(next);
                    }
                });
            }
            ++count;
        }
        return area;
    }

    std::int32_t teamCount(const Settings& settings) {
        return settings.teams < 2 || settings.teams > settings.players ? settings.players : settings.teams;
    }

    bool teamsBalanced(const Plan& plan, std::span<const Home> homes) {
        const std::int32_t players = plan.settings.players;
        const std::int32_t teams = teamCount(plan.settings);
        if (teams == players) {
            return true;
        }
        const std::vector<std::int32_t> area = openAreas(plan);
        std::vector<std::int32_t> of;
        for (const Home& home : homes) {
            of.push_back(area[static_cast<std::size_t>(cellAt(plan, home.centre))]);
        }
        std::vector<std::int32_t> held = of;
        std::ranges::sort(held);
        held.erase(std::ranges::unique(held).begin(), held.end());

        bool whole = true;
        bool even = true;
        for (std::int32_t team = 0; team < teams; ++team) {
            std::int32_t least = players;
            std::int32_t most = 0;
            std::int32_t size = 0;
            for (const std::int32_t a : held) {
                std::int32_t here = 0;
                for (std::int32_t p = 0; p < players; ++p) {
                    here += p * teams / players == team && of[static_cast<std::size_t>(p)] == a;
                }
                least = std::min(least, here);
                most = std::max(most, here);
                size += here;
            }
            whole = whole && most == size;
            even = even && most - least <= 1;
        }
        return whole || even;
    }

    Point cellCentre(const Plan& plan, std::int32_t cell) {
        constexpr std::int32_t kEdge = kCellTiles * kSub;
        return {(cell % plan.cellsWide) * kEdge + kEdge / 2, (cell / plan.cellsWide) * kEdge + kEdge / 2};
    }

    std::int32_t cellAt(const Plan& plan, Point point) {
        constexpr std::int32_t kEdge = kCellTiles * kSub;
        return std::clamp(point.y / kEdge, 0, plan.cellsHigh - 1) * plan.cellsWide +
               std::clamp(point.x / kEdge, 0, plan.cellsWide - 1);
    }

    void closeLines(Plan& plan) {
        plan.cells.assign(static_cast<std::size_t>(plan.cellsWide * plan.cellsHigh), {});
        constexpr std::int32_t kEdge = kCellTiles * kSub;
        for (std::size_t l = 0; l < plan.lines.size(); ++l) {
            for (const Sample& sample : samplesOf(plan.lines[l])) {
                const std::int32_t reach = sample.half / kEdge + 1;
                for (std::int32_t dy = -reach; dy <= reach; ++dy) {
                    for (std::int32_t dx = -reach; dx <= reach; ++dx) {
                        const std::int32_t x = sample.at.x / kEdge + dx;
                        const std::int32_t y = sample.at.y / kEdge + dy;
                        if (x < 0 || y < 0 || x >= plan.cellsWide || y >= plan.cellsHigh) {
                            continue;
                        }
                        const std::int32_t index = y * plan.cellsWide + x;
                        Cell& cell = plan.cells[static_cast<std::size_t>(index)];
                        if (cell.closed == Closed::None &&
                            distanceSub(cellCentre(plan, index), sample.at) <= sample.half) {
                            cell.closed = Closed::Line;
                            cell.owner = static_cast<std::int32_t>(l);
                        }
                    }
                }
            }
        }
    }

}
