#include "work.hpp"

#include <algorithm>
#include <cstdlib>
#include <functional>
#include <queue>

namespace kr::mapgen {

    std::vector<Point> course(const Plan& plan, const Chain& chain) {
        std::vector<Point> result;
        for (std::size_t i = 0; i < chain.borders.size(); ++i) {
            const std::vector<Point>& path = plan.borders[static_cast<std::size_t>(chain.borders[i])].path;
            // The first point of each later border is the junction the one before ended on.
            const std::size_t skip = i == 0 ? 0 : 1;
            if (chain.reversed[i] != 0) {
                result.insert(result.end(), path.rbegin() + static_cast<std::ptrdiff_t>(skip), path.rend());
            } else {
                result.insert(result.end(), path.begin() + static_cast<std::ptrdiff_t>(skip), path.end());
            }
        }
        return result;
    }

}

namespace kr::mapgen::detail {

    namespace {

        constexpr std::int32_t kTurnLimit = -300; // cosine per mille: no turn much past a right angle
        constexpr std::int32_t kTurnCost = 16;    // tiles a full reversal would cost
        constexpr std::int32_t kTangent = 10;     // path points over which a border's direction is taken
        constexpr std::int32_t kDetourPercent = 160;
        constexpr std::int32_t kAllyPercent = 200;
        constexpr std::int32_t kDrawPercent = 85; // routes scoring this close to the best are drawn from
        constexpr std::int32_t kBranches = 3;
        constexpr std::int32_t kBranchTiles = 40; // shorter side arms read as puddles

        std::int32_t cosine(Point a, Point b) {
            const std::int64_t product = std::int64_t{length(a.x, a.y)} * length(b.x, b.y);
            return static_cast<std::int32_t>((std::int64_t{a.x} * b.x + std::int64_t{a.y} * b.y) * 1000 /
                                             std::max(product, std::int64_t{1}));
        }

        // A border walked one way. Edge 2b follows the path of border b, edge 2b + 1 runs against it.
        struct Edge {
            std::int32_t from = 0; // node
            std::int32_t to = 0;
            std::int32_t tiles = 0;
            std::int32_t climb = 0; // tiles its end lies above its start on the screen
            Point out;              // direction on leaving `from`
            Point in;               // direction on reaching `to`
        };

        struct Graph {
            std::vector<Point> nodes;
            std::vector<Edge> edges; // two per border; tiles 0 marks a loop, which no chain takes
            std::vector<std::uint8_t> onMapEdge;
            std::vector<std::vector<std::int32_t>> leaving; // edges by node
        };

        Graph build(const Context& context, const Plan& plan) {
            Graph graph;
            const Point far{context.size * kSub, context.size * kSub};
            const auto node = [&](Point p) {
                const auto found = std::ranges::find(graph.nodes, p);
                if (found != graph.nodes.end()) {
                    return static_cast<std::int32_t>(found - graph.nodes.begin());
                }
                graph.nodes.push_back(p);
                graph.onMapEdge.push_back(p.x <= 0 || p.y <= 0 || p.x >= far.x || p.y >= far.y ? 1 : 0);
                graph.leaving.emplace_back();
                return static_cast<std::int32_t>(graph.nodes.size()) - 1;
            };
            graph.edges.resize(plan.borders.size() * 2);
            for (std::size_t b = 0; b < plan.borders.size(); ++b) {
                const std::vector<Point>& path = plan.borders[b].path;
                if (path.front() == path.back()) {
                    continue;
                }
                const std::size_t last = path.size() - 1;
                const std::size_t reach = std::min(last, std::size_t{kTangent});
                const std::int32_t a = node(path.front());
                const std::int32_t z = node(path.back());
                const std::int32_t tiles = std::max(arcs(path).back() / kSub, 1);
                const Point head{path[reach].x - path[0].x, path[reach].y - path[0].y};
                const Point tail{path[last].x - path[last - reach].x, path[last].y - path[last - reach].y};
                graph.edges[b * 2] = {a, z, tiles, std::max(path[0].y - path[last].y, 0) / kSub, head, tail};
                graph.edges[b * 2 + 1] = {z,
                                          a,
                                          tiles,
                                          std::max(path[last].y - path[0].y, 0) / kSub,
                                          {-tail.x, -tail.y},
                                          {-head.x, -head.y}};
                graph.leaving[at(a)].push_back(static_cast<std::int32_t>(b * 2));
                graph.leaving[at(z)].push_back(static_cast<std::int32_t>(b * 2 + 1));
            }
            return graph;
        }

        struct Route {
            std::vector<std::int32_t> edges;
            std::int32_t from = 0;
            std::int32_t to = 0;
            std::int32_t tiles = 0;
            std::int32_t climb = 0;
        };

        struct Search {
            std::function<std::int32_t(std::int32_t)> percent; // cost of a border; negative: not to be taken
            std::function<bool(std::int32_t)> source;
            std::function<bool(std::int32_t)> target;
            std::function<bool(std::int32_t)> through; // whether a route may pass the node
        };

        // The cheapest route that nowhere visits a node twice from every source node to every target node.
        std::vector<Route> routes(const Graph& graph, const Search& search) {
            std::vector<Route> result;
            const auto nodes = static_cast<std::int32_t>(graph.nodes.size());
            using Entry = std::pair<std::int32_t, std::int32_t>; // cost, edge
            for (std::int32_t start = 0; start < nodes; ++start) {
                if (!search.source(start)) {
                    continue;
                }
                std::vector<std::int32_t> cost(graph.edges.size(), kUnreached);
                std::vector<std::int32_t> parent(graph.edges.size(), -1);
                std::priority_queue<Entry, std::vector<Entry>, std::greater<>> open;
                const auto price = [&](std::int32_t e) {
                    const Edge& edge = graph.edges[at(e)];
                    const std::int32_t percent = search.percent(e / 2);
                    return percent < 0 ? -1 : edge.tiles * percent / 100 + edge.climb * 2;
                };
                const auto offer = [&](std::int32_t e, std::int32_t reached, std::int32_t from) {
                    if (cost[at(e)] == kUnreached || reached < cost[at(e)]) {
                        cost[at(e)] = reached;
                        parent[at(e)] = from;
                        open.emplace(reached, e);
                    }
                };
                for (const std::int32_t e : graph.leaving[at(start)]) {
                    if (price(e) >= 0) {
                        offer(e, price(e), -1);
                    }
                }
                while (!open.empty()) {
                    const auto [reached, e] = open.top();
                    open.pop();
                    const Edge& edge = graph.edges[at(e)];
                    if (reached != cost[at(e)] || edge.to == start || !search.through(edge.to)) {
                        continue;
                    }
                    for (const std::int32_t next : graph.leaving[at(edge.to)]) {
                        const std::int32_t turn = cosine(edge.in, graph.edges[at(next)].out);
                        if (next / 2 == e / 2 || price(next) < 0 || turn < kTurnLimit) {
                            continue;
                        }
                        offer(next, reached + price(next) + (1000 - turn) * kTurnCost / 2000, e);
                    }
                }
                std::vector<std::int32_t> best(graph.nodes.size(), -1);
                for (std::size_t e = 0; e < graph.edges.size(); ++e) {
                    if (cost[e] == kUnreached) {
                        continue;
                    }
                    std::int32_t& kept = best[at(graph.edges[e].to)];
                    if (kept < 0 || cost[e] < cost[at(kept)]) {
                        kept = static_cast<std::int32_t>(e);
                    }
                }
                for (std::int32_t end = 0; end < nodes; ++end) {
                    if (end == start || best[at(end)] < 0 || !search.target(end)) {
                        continue;
                    }
                    Route route{.edges = {}, .from = start, .to = end};
                    std::vector<std::uint8_t> seen(graph.nodes.size(), 0);
                    seen[at(end)] = 1;
                    bool simple = true;
                    for (std::int32_t e = best[at(end)]; e >= 0 && simple; e = parent[at(e)]) {
                        const Edge& edge = graph.edges[at(e)];
                        simple = seen[at(edge.from)] == 0;
                        seen[at(edge.from)] = 1;
                        route.edges.push_back(e);
                        route.tiles += edge.tiles;
                        route.climb += edge.climb;
                    }
                    if (simple) {
                        std::reverse(route.edges.begin(), route.edges.end());
                        result.push_back(std::move(route));
                    }
                }
            }
            return result;
        }

        // One of the routes of the highest tier that holds any, drawn from those scoring near its best. A
        // route of tier below 0 is never taken.
        const Route* draw(const std::vector<Route>& found, core::RandomStream& random,
                          const std::function<std::int32_t(const Route&)>& tier,
                          const std::function<std::int32_t(const Route&)>& score) {
            std::int32_t top = -1;
            std::int32_t best = 0;
            for (const Route& route : found) {
                const std::int32_t of = tier(route);
                if (of > top) {
                    top = of;
                    best = std::max(score(route), 1);
                } else if (of == top) {
                    best = std::max(best, score(route));
                }
            }
            std::vector<const Route*> near;
            for (const Route& route : found) {
                if (top >= 0 && tier(route) == top &&
                    std::max(score(route), 1) * 100 >= best * kDrawPercent) {
                    near.push_back(&route);
                }
            }
            if (near.empty()) {
                return nullptr;
            }
            return near[at(random.below(static_cast<std::int32_t>(near.size())))];
        }

        class Chooser {
        public:
            Chooser(const Context& context, const Plan& plan)
                : m_context(context), m_plan(plan), m_graph(build(context, plan)),
                  m_random(context.random(Pass::Barriers, 0)), m_taken(plan.borders.size(), 0),
                  m_river(m_graph.nodes.size(), 0), m_ridge(m_graph.nodes.size(), 0) {
                const Range wet = context.numbers.wetness;
                m_wet = std::clamp(
                    (plan.character.wetness - wet.low) * 1000 / std::max(wet.high - wet.low, 1), 0, 1000);
                // Barriers follow the room there is: wider on a map larger than its players need, narrower
                // on a smaller one and on each retry of a map whose towns or deposits did not fit.
                const std::int32_t recommended = recommendedEdge(context.players, context.numbers);
                m_room = std::clamp(static_cast<std::int32_t>(core::isqrt(
                                        static_cast<std::uint64_t>(context.size) * 10'000 / at(recommended))),
                                    75, context.numbers.widthCapPercent) *
                         std::max(100 - 8 * context.attempt, 60) / 100;
            }

            std::vector<Chain> run() {
                const bool riverLeads = m_wet >= 500;
                if (riverLeads) {
                    mainRiver(true);
                    mainRidge(false);
                } else {
                    mainRidge(true);
                    mainRiver(false);
                }
                branches();
                return std::move(m_chains);
            }

        private:
            [[nodiscard]] bool ally(std::int32_t b) const {
                return m_plan.borders[at(b)].relation == Relation::Ally;
            }

            [[nodiscard]] std::int32_t radius(Range width) {
                return m_random.between(width.low, width.high) * kSub / 2 * m_room / 100;
            }

            // Ends on the map edge where the borders give such a route, any two nodes otherwise.
            [[nodiscard]] std::vector<Route>
            across(const std::function<std::int32_t(std::int32_t)>& percent) {
                const auto edge = [&](std::int32_t n) { return m_graph.onMapEdge[at(n)] != 0; };
                const auto inner = [&](std::int32_t n) { return m_graph.onMapEdge[at(n)] == 0; };
                std::vector<Route> found = routes(m_graph, {percent, edge, edge, inner});
                if (found.empty()) {
                    const auto any = [](std::int32_t) { return true; };
                    found = routes(m_graph, {percent, any, any, inner});
                }
                return found;
            }

            void take(const Route& route, Chain chain) {
                std::vector<std::uint8_t>& nodes = chain.material == Material::Water ? m_river : m_ridge;
                for (const std::int32_t e : route.edges) {
                    chain.borders.push_back(e / 2);
                    chain.reversed.push_back(static_cast<std::uint8_t>(e % 2));
                    m_taken[at(e / 2)] = 1;
                    nodes[at(m_graph.edges[at(e)].from)] = 1;
                    nodes[at(m_graph.edges[at(e)].to)] = 1;
                }
                m_chains.push_back(std::move(chain));
            }

            // Down the screen and as long as the borders allow: a drop is only seen from the front, so a
            // river may run sideways but not climb.
            void mainRiver(bool leads) {
                const std::vector<Route> found = across([&](std::int32_t b) {
                    return m_taken[at(b)] != 0 ? -1 : (ally(b) ? kAllyPercent : 100);
                });
                const std::int32_t height = m_context.size;
                const auto drop = [&](const Route& r) {
                    return (m_graph.nodes[at(r.to)].y - m_graph.nodes[at(r.from)].y) / kSub;
                };
                const Route* route = draw(
                    found, m_random,
                    [&](const Route& r) {
                        const Point a = m_graph.nodes[at(r.from)];
                        const Point z = m_graph.nodes[at(r.to)];
                        const std::int32_t straight = length(z.x - a.x, z.y - a.y) / kSub;
                        const bool downhill = drop(r) >= 0 && r.climb <= height / 6;
                        const bool direct = r.tiles * 100 <= straight * kDetourPercent;
                        if (downhill && direct && straight * 2 >= height) {
                            return 3;
                        }
                        return downhill ? 2 : (drop(r) >= 0 ? 1 : 0);
                    },
                    [&](const Route& r) {
                        const std::int32_t top = m_graph.nodes[at(r.from)].y == 0 ? height / 4 : 0;
                        return r.tiles + drop(r) + top - 2 * r.climb;
                    });
                if (route == nullptr) {
                    return;
                }
                Chain chain{.material = Material::Water,
                            .source = m_graph.onMapEdge[at(route->from)] != 0 ? Source::Edge : Source::Rock,
                            .mouth = Mouth::Edge,
                            .dominant = leads};
                if (leads) {
                    // As wide as it takes to hold most of the water the map is to have.
                    const Range width = m_context.numbers.mainRiverWidth;
                    const std::int32_t wanted = waterTiles() * 3 / 4 / std::max(route->tiles, 1);
                    chain.radius = std::clamp(wanted, width.low, width.high) * kSub / 2 * m_room / 100;
                } else {
                    chain.radius = radius(m_context.numbers.riverWidth);
                }
                m_water += route->tiles * chain.radius * 2 / kSub;
                take(*route, std::move(chain));
            }

            void mainRidge(bool leads) {
                const std::vector<Route> found = across([&](std::int32_t b) {
                    // Only the map's main feature may stand between friends.
                    return m_taken[at(b)] != 0 || (ally(b) && !leads) ? -1 : (ally(b) ? kAllyPercent : 100);
                });
                const Route* route = draw(
                    found, m_random,
                    [&](const Route& r) {
                        const Point a = m_graph.nodes[at(r.from)];
                        const Point z = m_graph.nodes[at(r.to)];
                        const std::int32_t straight = length(z.x - a.x, z.y - a.y) / kSub;
                        return r.tiles * 100 <= straight * kDetourPercent ? 1 : 0;
                    },
                    [&](const Route& r) {
                        const Point a = m_graph.nodes[at(r.from)];
                        const Point z = m_graph.nodes[at(r.to)];
                        // A ridge across the diagonal the tiles are split on looks jagged.
                        const bool along = std::int64_t{z.x - a.x} * (z.y - a.y) > 0;
                        return r.tiles + (along ? r.tiles / 4 : 0);
                    });
                if (route == nullptr) {
                    return;
                }
                const Range width = leads ? m_context.numbers.mainRidgeWidth : m_context.numbers.ridgeWidth;
                take(*route, {.material = Material::Rock, .dominant = leads, .radius = radius(width)});
            }

            [[nodiscard]] std::int32_t waterTiles() const {
                const Range share = m_context.numbers.waterShare;
                const std::int32_t perMille = share.low + (share.high - share.low) * m_wet / 1000;
                return static_cast<std::int32_t>(std::int64_t{m_context.size} * m_context.size * perMille /
                                                 1000);
            }

            // Side arms from the map edge or the foot of the main ridge down into a river.
            void branches() {
                if (m_chains.empty()) {
                    return;
                }
                const std::int32_t height = m_context.size;
                for (std::int32_t n = 0; n < kBranches && m_water < waterTiles(); ++n) {
                    const std::vector<Route> found = routes(
                        m_graph, {[&](std::int32_t b) { return m_taken[at(b)] != 0 || ally(b) ? -1 : 100; },
                                  [&](std::int32_t node) {
                                      return m_river[at(node)] == 0 &&
                                             (m_graph.onMapEdge[at(node)] != 0 || m_ridge[at(node)] != 0);
                                  },
                                  [&](std::int32_t node) { return m_river[at(node)] != 0; },
                                  [&](std::int32_t node) {
                                      return m_river[at(node)] == 0 && m_graph.onMapEdge[at(node)] == 0;
                                  }});
                    const auto drop = [&](const Route& r) {
                        return (m_graph.nodes[at(r.to)].y - m_graph.nodes[at(r.from)].y) / kSub;
                    };
                    const Route* route = draw(
                        found, m_random,
                        [&](const Route& r) {
                            const bool downhill = drop(r) >= -height / 16 && r.climb <= height / 8;
                            return downhill && r.tiles >= kBranchTiles && joins(r) ? 0 : -1;
                        },
                        [&](const Route& r) { return r.tiles + drop(r) - 2 * r.climb; });
                    if (route == nullptr) {
                        return;
                    }
                    Chain chain{.material = Material::Water,
                                .source =
                                    m_graph.onMapEdge[at(route->from)] != 0 ? Source::Edge : Source::Rock,
                                .mouth = Mouth::River,
                                .radius = radius(m_context.numbers.riverWidth)};
                    m_water += route->tiles * chain.radius * 2 / kSub;
                    take(*route, std::move(chain));
                }
            }

            // Whether the arm meets the river it ends on without turning back against its flow.
            [[nodiscard]] bool joins(const Route& route) const {
                const Point in = m_graph.edges[at(route.edges.back())].in;
                for (const Chain& chain : m_chains) {
                    if (chain.material != Material::Water) {
                        continue;
                    }
                    for (std::size_t i = 0; i < chain.borders.size(); ++i) {
                        const Edge& on = m_graph.edges[at(chain.borders[i] * 2 + chain.reversed[i])];
                        if (on.from == route.to) {
                            return cosine(in, on.out) >= kTurnLimit;
                        }
                    }
                }
                return false; // the river's own end, which has no water below it
            }

            const Context& m_context;
            const Plan& m_plan;
            Graph m_graph;
            core::RandomStream m_random;
            std::vector<std::uint8_t> m_taken; // per border
            std::vector<std::uint8_t> m_river; // per node: on a river chain
            std::vector<std::uint8_t> m_ridge; // per node: on the main ridge
            std::vector<Chain> m_chains;
            std::int32_t m_wet = 0;   // the map's wetness within its range, per mille
            std::int32_t m_room = 0;  // percent applied to chain widths
            std::int32_t m_water = 0; // tiles the rivers chosen so far hold
        };

    }

    std::vector<Chain> chooseChains(const Context& context, const Plan& plan) {
        return Chooser(context, plan).run();
    }

}
