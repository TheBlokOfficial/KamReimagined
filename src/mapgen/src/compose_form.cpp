#include "work.hpp"

#include <kr/mapgen/compose.hpp>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <functional>
#include <limits>
#include <queue>
#include <utility>
#include <vector>

namespace kr::mapgen::compose {

    namespace {

        using detail::at;
        using detail::length;

        constexpr std::int32_t kCellTiles = 4; // between the nodes of the walking grid
        constexpr std::int32_t kStepTiles = 4; // between the points of a spine
        constexpr std::int32_t kTurn = 64 * 256;
        constexpr std::int32_t kFar = std::numeric_limits<std::int32_t>::max();

        // What a draw is for; each has its own stream, so that one does not shift another's.
        enum class Draw : std::uint32_t {
            Material,
            Weight,
            AnchorX,
            AnchorY,
            Heading,
            Body,
            Towns,
            Mountains
        };

        core::RandomStream random(std::uint64_t seed, Draw draw, std::int32_t nonce = 0) {
            return core::RandomStream({.seed = seed,
                                       .domain = static_cast<std::uint16_t>(sim::RngDomain::MapGen),
                                       .salt = static_cast<std::uint16_t>(detail::Pass::Compose),
                                       .subject = static_cast<std::uint32_t>(draw),
                                       .nonce = static_cast<std::uint32_t>(nonce)});
        }

        // The unit vector, times 1024, of an angle in 1/kTurn of a turn.
        Point direction(std::int32_t angle) {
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

        std::int64_t squared(Point a, Point b) {
            const std::int64_t dx = a.x - b.x;
            const std::int64_t dy = a.y - b.y;
            return dx * dx + dy * dy;
        }

        std::int64_t squaredToSegment(Point p, Point a, Point b) {
            const std::int64_t dx = b.x - a.x;
            const std::int64_t dy = b.y - a.y;
            const std::int64_t whole = dx * dx + dy * dy;
            const std::int64_t along =
                whole == 0 ? 0 : std::clamp((p.x - a.x) * dx + (p.y - a.y) * dy, std::int64_t{0}, whole);
            const Point nearest{a.x + static_cast<std::int32_t>(whole == 0 ? 0 : dx * along / whole),
                                a.y + static_cast<std::int32_t>(whole == 0 ? 0 : dy * along / whole)};
            return squared(p, nearest);
        }

        std::int64_t turnOf(Point a, Point b, Point c) {
            return std::int64_t{b.x - a.x} * (c.y - a.y) - std::int64_t{b.y - a.y} * (c.x - a.x);
        }

        // Whether segment pq comes within `radius` of segment ab.
        bool within(Point p, Point q, Point a, Point b, std::int32_t radius) {
            const std::int64_t reach = std::int64_t{radius} * radius;
            const bool crosses = (turnOf(p, q, a) > 0) != (turnOf(p, q, b) > 0) &&
                                 (turnOf(a, b, p) > 0) != (turnOf(a, b, q) > 0);
            return crosses || squaredToSegment(p, a, b) < reach || squaredToSegment(q, a, b) < reach ||
                   squaredToSegment(a, p, q) < reach || squaredToSegment(b, p, q) < reach;
        }

        // Calls `visit(a, b, radius)` for every segment of the mass.
        template <typename Visit> void segments(const Mass& mass, const Visit& visit) {
            for (std::size_t i = 0; i + 1 < mass.spine.size(); ++i) {
                visit(mass.spine[i], mass.spine[i + 1], (mass.radius[i] + mass.radius[i + 1]) / 2);
            }
        }

        // From `p` to the edge of the nearest of the masses, in sub-units; negative inside one.
        std::int32_t clearance(const std::vector<Mass>& masses, Point p) {
            std::int32_t nearest = kFar;
            for (const Mass& mass : masses) {
                segments(mass, [&](Point a, Point b, std::int32_t radius) {
                    const auto distance = static_cast<std::int32_t>(
                        core::isqrt(static_cast<std::uint64_t>(squaredToSegment(p, a, b))));
                    nearest = std::min(nearest, distance - radius);
                });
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

            Grid(const Settings& settings)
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

            // Walks from the nearest of the sources to every node, in tenths of a tile. A shut step costs
            // four times its length: it stands for the detour to a crossing that may be cut there.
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
                        const std::int32_t add =
                            (step % 2 == 0 ? 40 : 57) * ((shut[at(from)] >> step) & 1U ? 4 : 1);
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

        // Random values at every `spacing`-th step, evenly between them, 0 at step 0.
        struct Wobble {
            std::vector<std::int32_t> knots{0};
            std::int32_t spacing;

            Wobble(core::RandomStream& stream, std::int32_t range, std::int32_t knotSpacing)
                : spacing(knotSpacing) {
                for (std::int32_t i = 0; i < 24; ++i) {
                    knots.push_back(stream.signedRange(range));
                }
            }
            [[nodiscard]] std::int32_t operator()(std::int32_t step) const {
                const std::size_t i = at(step / spacing) % (knots.size() - 1);
                const std::int32_t part = step % spacing;
                return (knots[i] * (spacing - part) + knots[i + 1] * part) / spacing;
            }
        };

        struct Stroke {
            std::vector<Point> spine;
            bool ring = false;
        };

        // A spine grown from `origin`, to both sides of it or along `angle` only, with a steady turn per
        // step and a slow bend. A side ends at the map edge or before the stroke runs into itself; a stroke
        // that comes back to its other end closes into a ring.
        Stroke grow(const Settings& settings, core::RandomStream& stream, Point origin, std::int32_t angle,
                    std::int32_t curl, std::int32_t steps, std::int32_t width, bool bothWays,
                    const std::vector<Point>& others = {}) {
            struct Tip {
                std::vector<Point> points;
                std::int32_t angle;
                std::int32_t curl;
                Wobble wobble;
                bool done;
            };
            constexpr std::int32_t kBend = 5 * 256;
            // A shorter ring is a small hoop, which reads as a mark rather than as land.
            constexpr std::int32_t kRingSteps = 32;
            std::array<Tip, 2> tips{
                Tip{{origin}, angle, curl, Wobble(stream, kBend, 7), false},
                Tip{{origin}, angle + kTurn / 2, -curl, Wobble(stream, kBend, 7), !bothWays}};
            Stroke stroke;
            // Kept between the body's parts, or it would grow into one lump.
            const std::int32_t apart = (width + 10) * kSub;
            std::int32_t used = 0;
            while (used < steps && !stroke.ring && !(tips[0].done && tips[1].done)) {
                for (std::size_t side = 0; side < 2 && used < steps && !stroke.ring; ++side) {
                    Tip& tip = tips[side];
                    if (tip.done) {
                        continue;
                    }
                    const auto k = static_cast<std::int32_t>(tip.points.size()) - 1;
                    const Point way = direction(tip.angle + tip.curl * k + tip.wobble(k));
                    const Point from = tip.points.back();
                    Point to{from.x + way.x * kStepTiles * kSub / 1024,
                             from.y + way.y * kStepTiles * kSub / 1024};
                    const Point inside{std::clamp(to.x, 0, settings.width * kSub),
                                       std::clamp(to.y, 0, settings.height * kSub)};
                    tip.done = !(inside == to);
                    to = inside;
                    // The points near this tip along the stroke are its neighbours, not a meeting.
                    const std::int32_t skip = 2 * apart / (kStepTiles * kSub);
                    bool meets = false;
                    const Tip& other = tips[1 - side];
                    for (std::size_t s = 0; s < 2; ++s) {
                        const auto count = static_cast<std::int32_t>(tips[s].points.size());
                        for (std::int32_t i = 0; i < count; ++i) {
                            const std::int32_t alongSpine = s == side ? count - 1 - i : k + i;
                            meets = meets || (alongSpine > skip && squared(to, tips[s].points[at(i)]) <
                                                                       std::int64_t{apart} * apart);
                        }
                    }
                    // A fork may touch its parent where it leaves it, and nowhere else.
                    for (const Point& q : others) {
                        meets = meets || (squared(origin, q) > 4 * std::int64_t{apart} * apart &&
                                          squared(to, q) < std::int64_t{apart} * apart);
                    }
                    if (meets) {
                        const Point end = other.points.back();
                        if (steps >= kRingSteps && used > steps / 2 &&
                            squared(to, end) < 4 * std::int64_t{apart} * apart) {
                            tip.points.push_back(to);
                            tip.points.push_back(end);
                            stroke.ring = true;
                        }
                        tip.done = true;
                        continue;
                    }
                    tip.points.push_back(to);
                    ++used;
                }
            }
            stroke.spine.assign(tips[1].points.rbegin(), tips[1].points.rend());
            stroke.spine.insert(stroke.spine.end(), tips[0].points.begin() + 1, tips[0].points.end());
            return stroke;
        }

        // The stroke as a mass `width` tiles across on average: thinner towards free ends, but not towards
        // the map edge, where the body runs on out of sight, and lumpy all along.
        Mass shaped(const Settings& settings, core::RandomStream& stream, const Stroke& stroke,
                    std::int32_t width, std::int32_t narrowest, Material material) {
            Mass mass{.role = Role::Body, .material = material, .spine = stroke.spine};
            const Wobble lumps(stream, 300, 3);
            const auto count = static_cast<std::int32_t>(stroke.spine.size());
            const auto onEdge = [&](Point p) {
                return p.x == 0 || p.y == 0 || p.x == settings.width * kSub || p.y == settings.height * kSub;
            };
            for (std::int32_t i = 0; i < count; ++i) {
                std::int32_t along = count < 2 ? 500 : i * 1000 / (count - 1);
                if (stroke.ring || (along < 500 && onEdge(stroke.spine.front())) ||
                    (along > 500 && onEdge(stroke.spine.back()))) {
                    along = 500;
                }
                const std::int32_t taper = 550 + 600 * (along * (1000 - along) / 250) / 1000;
                const std::int32_t radius = width * kSub / 2 * taper / 1000 * (1000 + lumps(i + 1)) / 1000;
                mass.radius.push_back(std::max(radius, narrowest * kSub / 2));
            }
            return mass;
        }

        Intent drawIntent(const Settings& settings, const Numbers& numbers) {
            const std::uint64_t seed = settings.seed;
            Intent intent;
            intent.material = random(seed, Draw::Material).below(2) == 0 ? Material::Water : Material::Rock;
            intent.weight = random(seed, Draw::Weight).between(0, numbers.weightMax);
            // The town mountains come out of the same share of the map.
            const std::int32_t mountains =
                settings.players * numbers.mountainTiles * 1000 / (settings.width * settings.height);
            intent.weight = std::clamp(numbers.massPermille - mountains, 0, intent.weight);
            intent.anchorX = random(seed, Draw::AnchorX).between(50, 950);
            intent.anchorY = random(seed, Draw::AnchorY).between(50, 950);
            intent.heading = random(seed, Draw::Heading).below(64);
            return intent;
        }

        std::vector<Mass> drawBody(const Settings& settings, const Numbers& numbers, const Intent& intent) {
            core::RandomStream stream = random(settings.seed, Draw::Body);
            const std::int32_t area = intent.weight * (settings.width * settings.height / 1000);
            const std::int32_t diagonal = length(settings.width, settings.height);
            // How stout the body is for its weight, from a long thin range to a short massif.
            const std::int32_t stout = stream.between(650, 1900);
            std::int32_t width = numbers.bodyWidth + intent.weight * diagonal / 2800 * stout / 1000;
            width = std::max(width, area / (diagonal * 3 / 2));

            const std::int32_t roll = stream.below(100);
            const std::int32_t forks = roll < 64 ? 0 : (roll < 90 ? 1 : 2);
            std::array<std::int32_t, 2> share{};
            std::int32_t shares = 1000;
            for (std::int32_t f = 0; f < forks; ++f) {
                share[at(f)] = stream.between(250, 500);
                shares += share[at(f)];
            }
            const std::int32_t whole = area / width; // tiles of spine, forks included
            const std::int32_t steps = whole * 1000 / shares / kStepTiles;
            if (steps < 2) {
                return {};
            }

            // The turn of the whole spine: mostly a slight sweep, now and then a horseshoe or a ring. No
            // tighter than the body's own width allows.
            const std::int32_t bent = stream.below(1000);
            const std::int32_t turn =
                (stream.below(2) == 0 ? 1 : -1) *
                static_cast<std::int32_t>(std::int64_t{kTurn} * bent * bent / 1'000'000);
            const std::int32_t tightest = 4500 / std::max(width, 6);
            const std::int32_t curl = std::clamp(turn / steps, -tightest, tightest);
            const Point anchor{intent.anchorX * settings.width * kSub / 1000,
                               intent.anchorY * settings.height * kSub / 1000};
            // A body that would run off the map turns from its heading until most of it lies inside.
            Stroke main;
            for (const std::int32_t swing : {0, 7, -7, 14, -14, 22, -22, 32}) {
                core::RandomStream trial = stream;
                Stroke grown =
                    grow(settings, trial, anchor, (intent.heading + swing) * 256, curl, steps, width, true);
                if (grown.spine.size() > main.spine.size()) {
                    main = std::move(grown);
                }
                if (main.ring || static_cast<std::int32_t>(main.spine.size()) > steps * 8 / 10) {
                    break;
                }
            }
            std::vector<Mass> masses{
                shaped(settings, stream, main, width, numbers.bodyWidth, intent.material)};

            const auto points = static_cast<std::int32_t>(main.spine.size());
            for (std::int32_t f = 0; f < forks && points >= 6 && !main.ring; ++f) {
                const std::int32_t from = stream.between(points / 4, points * 3 / 4);
                const Point root = main.spine[at(from)];
                const Point before = main.spine[at(from - 1)];
                const Point after = main.spine[at(from + 1)];
                // The fork leaves at a slant to its parent, to either side.
                std::int32_t heading = 0;
                std::int64_t best = std::numeric_limits<std::int64_t>::min();
                for (std::int32_t h = 0; h < 64; ++h) {
                    const Point d = direction(h * 256);
                    const std::int64_t along =
                        std::int64_t{d.x} * (after.x - before.x) + std::int64_t{d.y} * (after.y - before.y);
                    if (along > best) {
                        best = along;
                        heading = h;
                    }
                }
                // Out of the bend, where an arm does not fill the hollow of the arc.
                const std::int64_t bend = turnOf(main.spine.front(), root, main.spine.back());
                heading += (bend > 0 ? -1 : 1) * stream.between(9, 15) + (stream.below(2) == 0 ? 0 : 32);
                const std::int32_t arm = steps * share[at(f)] / 1000;
                if (arm < 3) {
                    continue;
                }
                const std::int32_t thick =
                    std::max(masses.front().radius[at(from)] * 2 * 8 / 10 / kSub, numbers.bodyWidth);
                const Stroke branch = grow(settings, stream, root, heading * 256, stream.signedRange(256),
                                           arm, thick, false, main.spine);
                masses.push_back(shaped(settings, stream, branch, thick, numbers.bodyWidth, intent.material));
            }
            std::erase_if(masses, [](const Mass& mass) { return mass.spine.size() < 2; });
            return masses;
        }

        // What town choice knows of each node.
        struct Land {
            std::vector<std::int32_t> side;
            std::vector<std::int32_t> room; // buildable tiles within the room radius, mountain taken off
            std::vector<std::int32_t> open; // the nodes a town may stand on
        };

        Land survey(const Settings& settings, const Numbers& numbers, const Grid& grid,
                    const std::vector<Mass>& body) {
            Land land;
            land.side = grid.sides();
            std::vector<std::int32_t> gap(at(grid.nodes()));
            std::vector<std::int32_t> sideSize(at(grid.nodes()), 0);
            for (std::int32_t node = 0; node < grid.nodes(); ++node) {
                gap[at(node)] = clearance(body, grid.point(node));
                if (gap[at(node)] > 2 * kSub) {
                    ++sideSize[at(land.side[at(node)])];
                }
            }
            land.room.assign(at(grid.nodes()), 0);
            const std::int32_t reach = numbers.roomRadius / kCellTiles;
            for (std::int32_t node = 0; node < grid.nodes(); ++node) {
                const std::int32_t x = node % grid.width;
                const std::int32_t y = node / grid.width;
                std::int32_t count = 0;
                for (std::int32_t dy = -reach; dy <= reach; ++dy) {
                    for (std::int32_t dx = -reach; dx <= reach; ++dx) {
                        const std::int32_t nx = x + dx;
                        const std::int32_t ny = y + dy;
                        if (nx < 0 || ny < 0 || nx >= grid.width || ny >= grid.height ||
                            dx * dx + dy * dy > reach * reach) {
                            continue;
                        }
                        const std::int32_t other = ny * grid.width + nx;
                        count += gap[at(other)] > 2 * kSub && land.side[at(other)] == land.side[at(node)];
                    }
                }
                land.room[at(node)] = count * kCellTiles * kCellTiles - numbers.mountainTiles;
            }
            // Calm ground first; a crowded map takes what there is.
            for (const std::int32_t calm : {16, 10, 4}) {
                land.open.clear();
                for (std::int32_t node = 0; node < grid.nodes(); ++node) {
                    const Point p = grid.point(node);
                    const std::int32_t x = p.x / kSub;
                    const std::int32_t y = p.y / kSub;
                    // North of the town is its mountain's ground, which water cannot give.
                    bool north = true;
                    if (!body.empty() && body.front().material == Material::Water) {
                        for (const std::int32_t aside : {-12, 0, 12}) {
                            north =
                                north && clearance(body, {p.x + aside * kSub, p.y - 20 * kSub}) > 6 * kSub;
                        }
                    }
                    if (x >= calm && x <= settings.width - calm && y >= calm + 12 &&
                        y <= settings.height - calm && gap[at(node)] >= calm * kSub && north &&
                        land.room[at(node)] >= numbers.roomTiles &&
                        sideSize[at(land.side[at(node)])] * kCellTiles * kCellTiles >= numbers.roomTiles) {
                        land.open.push_back(node);
                    }
                }
                if (static_cast<std::int32_t>(land.open.size()) >= settings.players * 24) {
                    break;
                }
            }
            return land;
        }

        struct Towns {
            std::vector<std::int32_t> nodes; // by player; empty when they do not fit
            std::vector<std::string> failures;
            std::int32_t spread = kFar; // of the teams' walks to an enemy, percent
        };

        // Whether the values differ from their mean by more than `percent`; `worst` takes the difference.
        bool uneven(const std::vector<std::int32_t>& values, std::int32_t percent, std::int32_t& worst) {
            std::int64_t sum = 0;
            for (const std::int32_t value : values) {
                sum += value;
            }
            const auto mean = std::max<std::int64_t>(sum / static_cast<std::int64_t>(values.size()), 1);
            worst = 0;
            for (const std::int32_t value : values) {
                worst = std::max(worst, static_cast<std::int32_t>(std::abs(value - mean) * 100 / mean));
            }
            return worst > percent;
        }

        void judge(const Settings& settings, const Numbers& numbers, const Grid& grid, const Land& land,
                   Towns& towns) {
            const std::int32_t teams = settings.teams == 0 ? settings.players : settings.teams;
            std::vector<std::int32_t> walks(at(teams), 0);
            std::vector<std::int32_t> rooms(at(teams), 0);
            std::vector<std::int32_t> members(at(teams), 0);
            bool alone = false;
            for (std::int32_t p = 0; p < settings.players; ++p) {
                const std::vector<std::int32_t> walk = grid.walk({towns.nodes[at(p)]});
                std::int32_t enemy = kFar;
                std::int32_t ally = kFar;
                for (std::int32_t q = 0; q < settings.players; ++q) {
                    if (q != p) {
                        std::int32_t& nearest = settings.teamOf(q) == settings.teamOf(p) ? ally : enemy;
                        nearest = std::min(nearest, walk[at(towns.nodes[at(q)])]);
                    }
                }
                alone = alone || (ally != kFar && ally > enemy / 100 * numbers.allyPercent);
                walks[at(settings.teamOf(p))] += enemy;
                rooms[at(settings.teamOf(p))] += land.room[at(towns.nodes[at(p)])];
                ++members[at(settings.teamOf(p))];
            }
            for (std::size_t t = 0; t < walks.size(); ++t) {
                walks[t] /= members[t];
                // Room past twice the need is no advantage.
                rooms[t] = std::min(rooms[t] / members[t], 2 * numbers.roomTiles);
            }
            std::int32_t worst = 0;
            if (uneven(walks, numbers.balancePercent, towns.spread)) {
                towns.failures.emplace_back("walks to the enemy differ");
            }
            if (uneven(rooms, numbers.balancePercent, worst)) {
                towns.failures.emplace_back("home room differs");
            }
            if (alone) {
                towns.failures.emplace_back("an ally is farther than the enemy");
            }
        }

        // One placement: each team's first town far from the other teams', then its allies close by on the
        // same side and away from the enemy.
        Towns place(const Settings& settings, const Numbers& numbers, const Grid& grid, const Land& land,
                    core::RandomStream& stream, std::int32_t apart) {
            const std::int32_t teams = settings.teams == 0 ? settings.players : settings.teams;
            Towns towns;
            towns.nodes.assign(at(settings.players), -1);
            std::vector<std::int32_t> taken;
            const auto room = [&](std::int32_t node) {
                return std::ranges::all_of(taken, [&](std::int32_t other) {
                    return squared(grid.point(node), grid.point(other)) >=
                           std::int64_t{apart * kSub} * (apart * kSub);
                });
            };
            // How far from the edges the towns of this placement keep: from hugging them to well in.
            const std::int32_t margin =
                stream.between(14, std::max(std::min(settings.width, settings.height) / 5, 18)) * kSub;
            // A draw among the nodes whose score is within `slack` of the lowest; -1 when none has one.
            const auto pick = [&](const std::function<std::int32_t(std::int32_t)>& score,
                                  const std::function<std::int32_t(std::int32_t)>& slack) {
                std::vector<std::pair<std::int32_t, std::int32_t>> found;
                std::int32_t lowest = kFar;
                for (const std::int32_t node : land.open) {
                    const Point at = grid.point(node);
                    const bool inset = at.x >= margin && at.y >= margin &&
                                       at.x <= settings.width * kSub - margin &&
                                       at.y <= settings.height * kSub - margin;
                    if (!inset || !room(node)) {
                        continue;
                    }
                    const std::int32_t value = score(node);
                    if (value != kFar) {
                        found.emplace_back(value, node);
                        lowest = std::min(lowest, value);
                    }
                }
                if (found.empty()) {
                    return -1;
                }
                const std::int32_t most = lowest + slack(lowest);
                std::erase_if(found, [&](const auto& entry) { return entry.first > most; });
                return found[at(stream.below(static_cast<std::int32_t>(found.size())))].second;
            };

            const std::int32_t loose = stream.between(6, 35); // percent short of the farthest
            const std::int32_t beside = stream.between(apart, apart + 30) * 10; // walk between allies
            std::vector<std::int32_t> anchors;
            std::vector<std::int32_t> firsts(at(teams), -1);
            for (std::int32_t team = 0; team < teams; ++team) {
                std::int32_t node = -1;
                if (anchors.empty()) {
                    // Away from the middle, so that the next town finds room to be far from it.
                    node = pick(
                        [&](std::int32_t n) {
                            const Point at = grid.point(n);
                            return -length(at.x - settings.width * kSub / 2,
                                           at.y - settings.height * kSub / 2);
                        },
                        [](std::int32_t lowest) { return -lowest / 2; });
                } else {
                    const std::vector<std::int32_t> walk = grid.walk(anchors);
                    node = pick([&](std::int32_t n) { return -walk[at(n)]; },
                                [&](std::int32_t lowest) { return -lowest * loose / 100; });
                }
                if (node < 0) {
                    towns.nodes.clear();
                    return towns;
                }
                firsts[at(team)] = node;
                anchors.push_back(node);
                taken.push_back(node);
            }
            std::vector<std::vector<std::int32_t>> held(at(teams));
            for (std::int32_t team = 0; team < teams; ++team) {
                held[at(team)] = {firsts[at(team)]};
            }
            // Players of a team follow each other; the teams take turns, so none gets all the room first.
            for (std::int32_t turn = 0; turn < settings.players; ++turn) {
                for (std::int32_t p = 0; p < settings.players; ++p) {
                    const std::int32_t team = settings.teamOf(p);
                    std::int32_t index = 0;
                    for (std::int32_t q = 0; q < p; ++q) {
                        index += settings.teamOf(q) == team;
                    }
                    if (index != turn) {
                        continue;
                    }
                    if (turn == 0) {
                        towns.nodes[at(p)] = firsts[at(team)];
                        continue;
                    }
                    const std::vector<std::int32_t> own = grid.walk(held[at(team)]);
                    std::vector<std::int32_t> enemies;
                    for (std::int32_t t = 0; t < teams; ++t) {
                        if (t != team) {
                            enemies.insert(enemies.end(), held[at(t)].begin(), held[at(t)].end());
                        }
                    }
                    const std::vector<std::int32_t> enemy = grid.walk(enemies);
                    const std::int32_t node = pick(
                        [&](std::int32_t n) {
                            return land.side[at(n)] == land.side[at(firsts[at(team)])]
                                       ? std::abs(own[at(n)] - beside) - enemy[at(n)] / 3
                                       : own[at(n)] * 2 - enemy[at(n)] / 3;
                        },
                        [](std::int32_t) { return 150; });
                    if (node < 0) {
                        towns.nodes.clear();
                        return towns;
                    }
                    towns.nodes[at(p)] = node;
                    held[at(team)].push_back(node);
                    taken.push_back(node);
                }
            }
            judge(settings, numbers, grid, land, towns);
            return towns;
        }

        // The first placement that passes, else the one with the fewest failures and the evenest walks.
        Towns chooseTowns(const Settings& settings, const Numbers& numbers, const Grid& grid,
                          const Land& land) {
            Towns best;
            for (const std::int32_t apart :
                 {numbers.townsApart, numbers.townsApart * 3 / 4, numbers.townsApart / 2}) {
                for (std::int32_t i = 0; i < numbers.townPlacements; ++i) {
                    core::RandomStream stream = random(settings.seed, Draw::Towns, i);
                    Towns towns = place(settings, numbers, grid, land, stream, apart);
                    if (towns.nodes.empty()) {
                        continue;
                    }
                    if (best.nodes.empty() || towns.failures.size() < best.failures.size() ||
                        (towns.failures.size() == best.failures.size() && towns.spread < best.spread)) {
                        best = std::move(towns);
                    }
                    if (best.failures.empty()) {
                        break;
                    }
                }
                if (!best.nodes.empty()) {
                    if (apart < numbers.townsApart) {
                        best.failures.emplace_back("towns stand too close");
                    }
                    break;
                }
            }
            return best;
        }

        // The southernmost point of the mass in the column of `x`, sought northwards from `south`; false
        // when none lies within `reach` of it. All in sub-units.
        bool footAt(const Mass& mass, std::int32_t x, std::int32_t south, std::int32_t reach, Point& foot) {
            const std::vector<Mass> alone{mass};
            for (std::int32_t y = south; y >= std::max(south - reach, 0); y -= kSub) {
                if (clearance(alone, {x, y}) <= 0) {
                    foot = {x, y};
                    return true;
                }
            }
            return false;
        }

        constexpr std::int32_t kFootHalf = 7 * kSub; // half the length of a mine foot

        // Whether rock of the body can carry the mines of the town at `home`, bending it gently so that
        // its south side runs level a short way north. Adds the foot when it does; else changes nothing.
        bool bendToTown(Layout& layout, std::int32_t player) {
            const Point home = layout.homes[at(player)];
            constexpr std::int32_t kGap = 17 * kSub;  // from the town to the foot
            constexpr std::int32_t kBend = 9 * kSub;  // the farthest a point is moved
            constexpr std::int32_t kFlat = 10 * kSub; // either side of the town, moved in full
            constexpr std::int32_t kEase = 30 * kSub; // either side, past which nothing moves
            for (std::size_t m = 0; m < layout.masses.size(); ++m) {
                const Mass& mass = layout.masses[m];
                if (mass.role != Role::Body || mass.material != Material::Rock) {
                    continue;
                }
                for (std::size_t i = 1; i + 1 < mass.spine.size(); ++i) {
                    const Point p = mass.spine[i];
                    const std::int32_t along = std::abs(mass.spine[i + 1].x - mass.spine[i - 1].x);
                    const std::int32_t across = std::abs(mass.spine[i + 1].y - mass.spine[i - 1].y);
                    const std::int32_t shift = home.y - kGap - (p.y + mass.radius[i]);
                    if (std::abs(p.x - home.x) > 6 * kSub || across * 4 > along * 3 ||
                        std::abs(shift) > kBend) {
                        continue;
                    }
                    std::vector<Mass> bent = layout.masses;
                    bool fits = true;
                    for (Mass& other : bent) {
                        if (other.role != Role::Body) {
                            continue;
                        }
                        for (Point& q : other.spine) {
                            const std::int32_t aside = std::abs(q.x - home.x);
                            if (aside >= kEase || std::abs(q.y - p.y) > 20 * kSub) {
                                continue;
                            }
                            q.y += shift * std::min(kEase - aside, kEase - kFlat) / (kEase - kFlat);
                            fits = fits && q.y >= 0 && q.y <= layout.settings.height * kSub;
                        }
                    }
                    for (const Point& other : layout.homes) {
                        fits = fits && clearance(bent, other) >= 10 * kSub;
                    }
                    Grid before(layout.settings);
                    Grid after(layout.settings);
                    for (std::size_t n = 0; n < bent.size(); ++n) {
                        before.close(layout.masses[n]);
                        after.close(bent[n]);
                    }
                    const std::vector<std::int32_t> was = before.sides();
                    const std::vector<std::int32_t> is = after.sides();
                    for (const Point& a : layout.homes) {
                        for (const Point& b : layout.homes) {
                            fits = fits && (was[at(before.nodeAt(a))] == was[at(before.nodeAt(b))]) ==
                                               (is[at(after.nodeAt(a))] == is[at(after.nodeAt(b))]);
                        }
                    }
                    MineFoot foot{.player = player, .mass = static_cast<std::int32_t>(m)};
                    fits = fits &&
                           footAt(bent[m], home.x - kFootHalf, home.y - 10 * kSub, 16 * kSub, foot.west) &&
                           footAt(bent[m], home.x + kFootHalf, home.y - 10 * kSub, 16 * kSub, foot.east);
                    if (fits) {
                        layout.masses = std::move(bent);
                        layout.feet.push_back(foot);
                        return true;
                    }
                }
            }
            return false;
        }

        // A mountain from the column `west` to the column `east`, its south side `gap` tiles north of
        // `south`, bowed round the town below. False when it does not fit there.
        bool raiseMountain(const Layout& layout, core::RandomStream& stream, std::int32_t west,
                           std::int32_t east, std::int32_t south, std::int32_t gap, Mass& mountain) {
            mountain = {.role = Role::TownMountain, .material = Material::Rock};
            // Long and low or short and tall, for about the same ground, so that no two look stamped.
            const std::int32_t tiles = std::max((east - west) / kSub, 8);
            const std::int32_t thick =
                std::clamp(140 * kSub / tiles, 4 * kSub, 7 * kSub) * stream.between(85, 120) / 100;
            const std::int32_t tilt = stream.signedRange(7 * kSub);
            const std::int32_t arch = stream.between(-12, 24); // sixteenths of a tile, end against middle
            constexpr std::int32_t kLast = 5;
            for (std::int32_t i = 0; i <= kLast; ++i) {
                const std::int32_t radius =
                    thick * stream.between(70, 125) / 100 * (i == 0 || i == kLast ? 75 : 100) / 100;
                const std::int32_t off = 2 * i - kLast; // -5..5 along the mountain
                Point p{west + (east - west) * i / kLast + stream.signedRange(2 * kSub),
                        south - gap * kSub - radius + arch * (off * off - 9) / 4 + tilt * off / 10 +
                            stream.signedRange(kSub)};
                p.x = std::clamp(p.x, 0, layout.settings.width * kSub);
                p.y = std::clamp(p.y, 0, layout.settings.height * kSub);
                mountain.spine.push_back(p);
                mountain.radius.push_back(radius);
            }
            // Often a spur runs back from one end, away from the town.
            const std::int32_t spur = stream.below(5);
            const Point reach{stream.between(3, 8) * kSub, stream.between(4, 8) * kSub};
            if (spur < 2) {
                const bool atEast = stream.below(2) == 0;
                const Point end = atEast ? mountain.spine.back() : mountain.spine.front();
                const Point tip{
                    std::clamp(end.x + (atEast ? reach.x : -reach.x), 0, layout.settings.width * kSub),
                    std::max(end.y - reach.y, 0)};
                const auto place = atEast ? mountain.spine.end() : mountain.spine.begin();
                mountain.spine.insert(place, tip);
                mountain.radius.insert(atEast ? mountain.radius.end() : mountain.radius.begin(),
                                       thick * 3 / 4);
            }
            for (std::size_t i = 0; i < mountain.spine.size(); ++i) {
                const Point p = mountain.spine[i];
                if (clearance(layout.masses, p) < mountain.radius[i] + 3 * kSub) {
                    return false;
                }
            }
            const std::vector<Mass> alone{mountain};
            return std::ranges::all_of(layout.homes,
                                       [&](Point home) { return clearance(alone, home) >= 8 * kSub; });
        }

        void addMountains(Layout& layout) {
            const Settings& settings = layout.settings;
            std::vector<bool> served(at(settings.players), false);
            for (std::int32_t p = 0; p < settings.players; ++p) {
                served[at(p)] = bendToTown(layout, p);
            }
            const auto add = [&](const Mass& mountain, std::int32_t player, std::int32_t x) {
                MineFoot foot{.player = player, .mass = static_cast<std::int32_t>(layout.masses.size()) - 1};
                const std::int32_t south = layout.homes[at(player)].y - 8 * kSub;
                if (footAt(mountain, x - kFootHalf, south, 30 * kSub, foot.west) &&
                    footAt(mountain, x + kFootHalf, south, 30 * kSub, foot.east)) {
                    layout.feet.push_back(foot);
                    served[at(player)] = true;
                }
            };
            core::RandomStream stream = random(settings.seed, Draw::Mountains);
            // Allies side by side share one mountain, each with their own stretch of its foot.
            for (std::int32_t p = 0; p < settings.players; ++p) {
                for (std::int32_t q = p + 1; q < settings.players && !served[at(p)]; ++q) {
                    const Point a = layout.homes[at(p)];
                    const Point b = layout.homes[at(q)];
                    if (served[at(q)] || settings.teamOf(p) != settings.teamOf(q) ||
                        std::abs(a.x - b.x) < 18 * kSub || std::abs(a.x - b.x) > 56 * kSub ||
                        std::abs(a.y - b.y) > 9 * kSub) {
                        continue;
                    }
                    Mass mountain;
                    if (raiseMountain(layout, stream, std::min(a.x, b.x) - 4 * kSub,
                                      std::max(a.x, b.x) + 4 * kSub, std::min(a.y, b.y), 14, mountain)) {
                        mountain.player = p;
                        layout.masses.push_back(mountain);
                        add(mountain, p, a.x);
                        add(mountain, q, b.x);
                        // A mountain that only one of the two can mine is not shared.
                        if (!served[at(p)] || !served[at(q)]) {
                            if (served[at(p)] || served[at(q)]) {
                                layout.feet.pop_back();
                            }
                            served[at(p)] = false;
                            served[at(q)] = false;
                            layout.masses.pop_back();
                        }
                    }
                }
            }
            for (std::int32_t p = 0; p < settings.players; ++p) {
                if (served[at(p)]) {
                    continue;
                }
                const Point home = layout.homes[at(p)];
                // It stands to the side away from the nearest enemy, at the town's back.
                Point enemy{home.x, home.y};
                std::int64_t nearest = std::numeric_limits<std::int64_t>::max();
                for (std::int32_t q = 0; q < settings.players; ++q) {
                    const std::int64_t distance = squared(home, layout.homes[at(q)]);
                    if (settings.teamOf(q) != settings.teamOf(p) && distance < nearest) {
                        nearest = distance;
                        enemy = layout.homes[at(q)];
                    }
                }
                const std::int32_t away = enemy.x > home.x ? -1 : 1;
                for (std::int32_t attempt = 0; attempt < 4 && !served[at(p)]; ++attempt) {
                    const std::int32_t half = stream.between(8, 15 - attempt);
                    const std::int32_t off = stream.between(3, 11);
                    for (const auto& [aside, gap] :
                         {std::pair{off, 14}, std::pair{0, 15}, std::pair{-off, 14}, std::pair{off, 21},
                          std::pair{2 * off, 12}, std::pair{-2 * off, 12}, std::pair{0, 10}}) {
                        const std::int32_t middle = home.x + away * aside * kSub;
                        Mass mountain;
                        if (!raiseMountain(layout, stream, middle - half * kSub, middle + half * kSub, home.y,
                                           gap, mountain)) {
                            continue;
                        }
                        mountain.player = p;
                        layout.masses.push_back(mountain);
                        add(mountain, p, middle);
                        if (served[at(p)]) {
                            break;
                        }
                        layout.masses.pop_back();
                    }
                }
                if (!served[at(p)]) {
                    layout.failures.push_back("no mountain for player " + std::to_string(p));
                }
            }
        }

    }

    Layout composeLayout(const Settings& settings, const Numbers& numbers) {
        Layout layout{.settings = settings};
        const auto edge = [](std::int32_t tiles) { return tiles >= 96 && tiles <= 256; };
        if (!edge(settings.width) || !edge(settings.height) || settings.players < 2 ||
            settings.players > 12 || settings.teams == 1 || settings.teams < 0 ||
            settings.teams > settings.players) {
            layout.failures.emplace_back("settings out of range");
            return layout;
        }
        layout.intent = drawIntent(settings, numbers);
        layout.masses = drawBody(settings, numbers, layout.intent);
        Grid grid(settings);
        for (const Mass& mass : layout.masses) {
            grid.close(mass);
        }
        const Land land = survey(settings, numbers, grid, layout.masses);
        Towns towns = chooseTowns(settings, numbers, grid, land);
        layout.failures = std::move(towns.failures);
        if (towns.nodes.empty()) {
            layout.failures.emplace_back("the towns do not fit");
            return layout;
        }
        for (const std::int32_t node : towns.nodes) {
            layout.homes.push_back(grid.point(node));
        }
        addMountains(layout);
        return layout;
    }

}
