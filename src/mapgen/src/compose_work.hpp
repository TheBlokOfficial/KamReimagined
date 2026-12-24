#pragma once

#include "work.hpp"

#include <kr/mapgen/compose.hpp>

#include <algorithm>
#include <array>
#include <functional>
#include <limits>
#include <queue>
#include <string>
#include <utility>
#include <vector>

// What the steps of composing a layout share.
namespace kr::mapgen::compose::parts {
    using detail::at;
    using detail::length;

    constexpr std::int32_t kCellTiles = 4; // between the nodes of the walking grid
    constexpr std::int32_t kTurn = 64 * 256;
    constexpr std::int32_t kFar = std::numeric_limits<std::int32_t>::max();

    // What a draw is for; each has its own stream, so that one does not shift another's.
    enum class Draw : std::uint32_t { Intent, Towns, Form, Ranges, Areas };

    inline core::RandomStream random(std::uint64_t seed, Draw draw, std::int32_t nonce = 0) {
        return core::RandomStream({.seed = seed,
                                   .domain = static_cast<std::uint16_t>(sim::RngDomain::MapGen),
                                   .salt = static_cast<std::uint16_t>(detail::Pass::Compose),
                                   .subject = static_cast<std::uint32_t>(draw),
                                   .nonce = static_cast<std::uint32_t>(nonce)});
    }

    // The unit vector, times 1024, of an angle in 1/kTurn of a turn.
    inline Point direction(std::int32_t angle) {
        static constexpr std::array<std::int32_t, 17> kCos{1024, 1019, 1004, 980, 946, 903, 851, 792, 724,
                                                           650,  569,  483,  392, 297, 200, 100, 0};
        const auto cosine = [](std::int32_t step) {
            const std::int32_t s = step & 63;
            const std::int32_t folded = s > 32 ? 64 - s : s;
            return folded > 16 ? -kCos[at(32 - folded)] : kCos[at(folded)];
        };
        const std::int32_t turned = angle & (kTurn - 1);
        const std::int32_t step = turned / 256;
        const std::int32_t part = turned % 256;
        const auto between = [&](std::int32_t from) {
            return (cosine(from) * (256 - part) + cosine(from + 1) * part) / 256;
        };
        return {between(step), between(step + 48)};
    }

    inline std::int64_t squared(Point a, Point b) {
        const std::int64_t dx = a.x - b.x;
        const std::int64_t dy = a.y - b.y;
        return dx * dx + dy * dy;
    }

    inline std::int64_t squaredToSegment(Point p, Point a, Point b) {
        const std::int64_t dx = b.x - a.x;
        const std::int64_t dy = b.y - a.y;
        const std::int64_t whole = dx * dx + dy * dy;
        const std::int64_t along =
            whole == 0 ? 0 : std::clamp((p.x - a.x) * dx + (p.y - a.y) * dy, std::int64_t{0}, whole);
        const Point nearest{a.x + static_cast<std::int32_t>(whole == 0 ? 0 : dx * along / whole),
                            a.y + static_cast<std::int32_t>(whole == 0 ? 0 : dy * along / whole)};
        return squared(p, nearest);
    }

    inline std::int64_t turnOf(Point a, Point b, Point c) {
        return std::int64_t{b.x - a.x} * (c.y - a.y) - std::int64_t{b.y - a.y} * (c.x - a.x);
    }

    // Whether segment pq comes within `radius` of segment ab.
    inline bool within(Point p, Point q, Point a, Point b, std::int32_t radius) {
        const std::int64_t reach = std::int64_t{radius} * radius;
        const bool crosses =
            (turnOf(p, q, a) > 0) != (turnOf(p, q, b) > 0) && (turnOf(a, b, p) > 0) != (turnOf(a, b, q) > 0);
        return crosses || squaredToSegment(p, a, b) < reach || squaredToSegment(q, a, b) < reach ||
               squaredToSegment(a, p, q) < reach || squaredToSegment(b, p, q) < reach;
    }

    // Calls `visit(a, b, radius)` for every segment of the mass.
    template <typename Visit> void segments(const Mass& mass, const Visit& visit) {
        for (std::size_t i = 0; i + 1 < mass.spine.size(); ++i) {
            visit(mass.spine[i], mass.spine[i + 1], (mass.radius[i] + mass.radius[i + 1]) / 2);
        }
    }

    // From `p` to the edge of the mass, or of the nearest of the masses, in sub-units; negative inside one.
    inline std::int32_t clearance(const Mass& mass, Point p) {
        std::int32_t nearest = kFar;
        segments(mass, [&](Point a, Point b, std::int32_t radius) {
            const auto distance =
                static_cast<std::int32_t>(core::isqrt(static_cast<std::uint64_t>(squaredToSegment(p, a, b))));
            nearest = std::min(nearest, distance - radius);
        });
        return nearest;
    }
    inline std::int32_t clearance(const std::vector<Mass>& masses, Point p) {
        std::int32_t nearest = kFar;
        for (const Mass& mass : masses) {
            nearest = std::min(nearest, clearance(mass, p));
        }
        return nearest;
    }

    // The walking grid. A step is shut when it comes within a mass's radius of its spine, so that a
    // thin body does not leak through diagonals.
    struct Grid {
        static constexpr std::array<std::array<std::int32_t, 2>, 8> kSteps{
            {{1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}}};

        std::int32_t width;
        std::int32_t height;
        std::vector<std::uint8_t> shut; // per node, a bit per step

        explicit Grid(const Settings& settings)
            : width(settings.width / kCellTiles), height(settings.height / kCellTiles),
              shut(at(width * height), 0) {}

        [[nodiscard]] std::int32_t nodes() const { return width * height; }
        [[nodiscard]] static Point point(std::int32_t x, std::int32_t y) {
            return {(x * kCellTiles + kCellTiles / 2) * kSub, (y * kCellTiles + kCellTiles / 2) * kSub};
        }
        [[nodiscard]] Point point(std::int32_t node) const { return point(node % width, node / width); }
        [[nodiscard]] std::int32_t nodeAt(Point p) const {
            return std::clamp(p.y / (kCellTiles * kSub), 0, height - 1) * width +
                   std::clamp(p.x / (kCellTiles * kSub), 0, width - 1);
        }
        // The node one step from `node`, or -1 off the grid.
        [[nodiscard]] std::int32_t next(std::int32_t node, std::size_t step) const {
            const std::int32_t x = node % width + kSteps[step][0];
            const std::int32_t y = node / width + kSteps[step][1];
            return x < 0 || y < 0 || x >= width || y >= height ? -1 : y * width + x;
        }

        void close(const Mass& mass) {
            segments(mass, [&](Point a, Point b, std::int32_t radius) {
                constexpr std::int32_t kSpan = kCellTiles * kSub;
                const std::int32_t reach = radius + 2 * kSpan;
                const std::int32_t left = std::max((std::min(a.x, b.x) - reach) / kSpan, 0);
                const std::int32_t right = std::min((std::max(a.x, b.x) + reach) / kSpan, width - 1);
                const std::int32_t top = std::max((std::min(a.y, b.y) - reach) / kSpan, 0);
                const std::int32_t bottom = std::min((std::max(a.y, b.y) + reach) / kSpan, height - 1);
                for (std::int32_t y = top; y <= bottom; ++y) {
                    for (std::int32_t x = left; x <= right; ++x) {
                        const std::int32_t node = y * width + x;
                        for (std::size_t step = 0; step < 4; ++step) {
                            const std::int32_t to = next(node, step);
                            if (to >= 0 && within(point(node), point(to), a, b, radius)) {
                                shut[at(node)] |= static_cast<std::uint8_t>(1U << step);
                                shut[at(to)] |= static_cast<std::uint8_t>(1U << (step + 4));
                            }
                        }
                    }
                }
            });
        }

        // Opens the steps of a cut's passage through whatever closed them.
        void open(const Cut& cut) {
            const Point a{cut.centre.x - cut.aside.x, cut.centre.y - cut.aside.y};
            const Point b{cut.centre.x + cut.aside.x, cut.centre.y + cut.aside.y};
            const std::int64_t reach = (cut.width / 2 + 3) * kSub;
            const auto inside = [&](std::int32_t node) {
                return squaredToSegment(point(node), a, b) <= reach * reach;
            };
            for (std::int32_t node = 0; node < nodes(); ++node) {
                for (std::size_t step = 0; step < 8 && inside(node); ++step) {
                    const std::int32_t to = next(node, step);
                    if (to >= 0 && inside(to)) {
                        shut[at(node)] &= static_cast<std::uint8_t>(~(1U << step));
                    }
                }
            }
        }

        // Tenths of a tile. A shut step costs six times its length, so that a way goes round a body
        // unless that is far, and through it where it is thin.
        [[nodiscard]] std::int32_t price(std::int32_t from, std::size_t step) const {
            return (step % 2 == 0 ? 40 : 57) * (((shut[at(from)] >> step) & 1U) != 0 ? 6 : 1);
        }

        // The nodes of a cheapest way to `target` over the costs walk() gave, from the target back.
        [[nodiscard]] std::vector<std::int32_t> trace(const std::vector<std::int32_t>& cost,
                                                      std::int32_t target) const {
            std::vector<std::int32_t> way{target};
            while (cost[at(way.back())] > 0) {
                const std::int32_t node = way.back();
                for (std::size_t step = 0; step < 8 && way.back() == node; ++step) {
                    const std::int32_t from = next(node, step);
                    if (from >= 0 && cost[at(from)] + price(node, step) == cost[at(node)]) {
                        way.push_back(from);
                    }
                }
            }
            return way;
        }

        // The middle of the first shut stretch on a cheapest way to `target`, over the costs walk()
        // gave; -1 when the way is open.
        [[nodiscard]] std::int32_t firstShut(const std::vector<std::int32_t>& cost,
                                             std::int32_t target) const {
            std::vector<std::int32_t> stretch;
            std::int32_t node = target;
            while (cost[at(node)] > 0) {
                std::int32_t from = -1;
                std::size_t taken = 0;
                for (std::size_t step = 0; step < 8 && from < 0; ++step) {
                    const std::int32_t other = next(node, step);
                    if (other >= 0 && cost[at(other)] + price(node, step) == cost[at(node)]) {
                        from = other;
                        taken = step;
                    }
                }
                if (((shut[at(node)] >> taken) & 1U) != 0) {
                    stretch.push_back(node);
                } else if (!stretch.empty()) {
                    break;
                }
                node = from;
            }
            return stretch.empty() ? -1 : stretch[stretch.size() / 2];
        }

        // Walks from the nearest of the sources to every node, in tenths of a tile, over shut steps at
        // their price.
        [[nodiscard]] std::vector<std::int32_t> walk(const std::vector<std::int32_t>& sources) const {
            using Entry = std::pair<std::int32_t, std::int32_t>;
            std::vector<std::int32_t> cost(at(nodes()), kFar);
            std::priority_queue<Entry, std::vector<Entry>, std::greater<>> open;
            for (const std::int32_t source : sources) {
                cost[at(source)] = 0;
                open.emplace(0, source);
            }
            while (!open.empty()) {
                const auto [reached, from] = open.top();
                open.pop();
                if (reached != cost[at(from)]) {
                    continue;
                }
                for (std::size_t step = 0; step < 8; ++step) {
                    const std::int32_t to = next(from, step);
                    if (to < 0) {
                        continue;
                    }
                    const std::int32_t add = price(from, step);
                    if (reached + add < cost[at(to)]) {
                        cost[at(to)] = reached + add;
                        open.emplace(reached + add, to);
                    }
                }
            }
            return cost;
        }

        // Per node the number of its side: the nodes reached from one another over open steps.
        [[nodiscard]] std::vector<std::int32_t> sides() const {
            std::vector<std::int32_t> side(at(nodes()), -1);
            std::vector<std::int32_t> open;
            std::int32_t count = 0;
            for (std::int32_t first = 0; first < nodes(); ++first) {
                if (side[at(first)] >= 0) {
                    continue;
                }
                side[at(first)] = count;
                open.assign(1, first);
                while (!open.empty()) {
                    const std::int32_t from = open.back();
                    open.pop_back();
                    for (std::size_t step = 0; step < 8; ++step) {
                        const std::int32_t to = next(from, step);
                        if (to >= 0 && side[at(to)] < 0 && ((shut[at(from)] >> step) & 1U) == 0) {
                            side[at(to)] = count;
                            open.push_back(to);
                        }
                    }
                }
                ++count;
            }
            return side;
        }
    };

    // How a point lies to the towns, in sub-units.
    struct Lie {
        std::int32_t near = kFar; // to the nearest town
        std::int32_t rim = kFar;  // how much farther the nearest town of another side is
    };
    inline Lie lieAt(const Settings& settings, const std::vector<Point>& homes, Point p) {
        Lie lie;
        std::int32_t side = -1;
        for (std::size_t h = 0; h < homes.size(); ++h) {
            const std::int32_t away = length(p.x - homes[h].x, p.y - homes[h].y);
            if (away < lie.near) {
                lie.near = away;
                side = settings.teamOf(static_cast<std::int32_t>(h));
            }
        }
        for (std::size_t h = 0; h < homes.size(); ++h) {
            if (settings.teamOf(static_cast<std::int32_t>(h)) != side) {
                lie.rim = std::min(lie.rim, length(p.x - homes[h].x, p.y - homes[h].y) - lie.near);
            }
        }
        return lie;
    }

    struct Towns {
        std::vector<std::int32_t> nodes; // by player; empty when they do not fit
        std::vector<std::string> failures;
        std::int32_t spread = kFar; // of the teams' walks to an enemy, percent
    };

    // Towns on empty ground, each side's together and the sides far apart. `attempt` 0 or more tells
    // the draws of one seed apart.
    [[nodiscard]] Towns chooseTowns(const Settings& settings, const Numbers& numbers, std::int32_t attempt);
    // Judges the towns of a finished layout on its walking grid.
    void judgeTowns(const Layout& layout, const Numbers& numbers, const Grid& grid, Towns& towns);

}