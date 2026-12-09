#include <kr/render/tile_outline.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace kr::render {

    namespace {

        struct Vertex {
            std::int32_t x = 0;
            std::int32_t y = 0;

            friend constexpr auto operator<=>(const Vertex&, const Vertex&) = default;
        };

        // A boundary edge, oriented so the tiles lie on its right as seen on screen (y down).
        struct Edge {
            Vertex from;
            Vertex to;
            bool used = false;
        };

        struct Vec {
            float x = 0.0F;
            float y = 0.0F;
        };

        Vec operator+(Vec a, Vec b) {
            return {a.x + b.x, a.y + b.y};
        }

        Vec operator-(Vec a, Vec b) {
            return {a.x - b.x, a.y - b.y};
        }

        Vec operator*(Vec a, float s) {
            return {a.x * s, a.y * s};
        }

        float dot(Vec a, Vec b) {
            return a.x * b.x + a.y * b.y;
        }

        float cross(Vec a, Vec b) {
            return a.x * b.y - a.y * b.x;
        }

        float length(Vec a) {
            return std::sqrt(dot(a, a));
        }

        Vec unit(Vec from, Vec to) {
            const Vec delta = to - from;
            const float len = length(delta);
            if (len < 1e-6F) {
                return {1.0F, 0.0F};
            }
            return delta * (1.0F / len);
        }

        // Outer side of a segment travelled with the tiles on its right.
        Vec outerNormal(Vec direction) {
            return {direction.y, -direction.x};
        }

        // The two points a ring vertex contributes to one side of the band: where the quad of the incoming
        // segment ends and where the quad of the outgoing one starts. They coincide at a mitre.
        struct SidePoints {
            Vec in;
            Vec out;
        };

        struct Join {
            SidePoints outer;
            SidePoints inner;
            bool bevel = false;
            bool outerConvex = false; // the bevelled side, meaningful only when `bevel`
        };

        Join makeJoin(Vec point, Vec d0, Vec d1, float reach) {
            const Vec n0 = outerNormal(d0);
            const Vec n1 = outerNormal(d1);
            const float k = 1.0F + dot(n0, n1);
            const Vec sum = n0 + n1;
            Join join;
            // |mitre vector| = sqrt(2 / k), so the limit |m| <= kOutlineMiterLimit is k >= 2 / limit^2. The
            // test also keeps the division away from zero for a hairpin turn.
            if (k >= 2.0F / (kOutlineMiterLimit * kOutlineMiterLimit)) {
                const Vec m = sum * (1.0F / k) * reach;
                join.outer = {point + m, point + m};
                join.inner = {point - m, point - m};
                return join;
            }
            join.bevel = true;
            // Turning right on screen puts the outer side on the outside of the turn.
            join.outerConvex = cross(d0, d1) > 0.0F;
            const float sumLen = length(sum);
            const Vec bisector = sumLen < 1e-6F ? d0 * -1.0F : sum * (1.0F / sumLen);
            const Vec clamped = bisector * (kOutlineMiterLimit * reach);
            const SidePoints outerBevel{point + n0 * reach, point + n1 * reach};
            const SidePoints innerBevel{point - n0 * reach, point - n1 * reach};
            if (join.outerConvex) {
                join.outer = outerBevel;
                join.inner = {point - clamped, point - clamped};
            } else {
                join.outer = {point + clamped, point + clamped};
                join.inner = innerBevel;
            }
            return join;
        }

        struct Mesh {
            std::vector<OutlineVertex> vertices;

            void add(Vec p, float distance) { vertices.push_back({p.x, p.y, distance}); }

            // Quad a0 a1 b1 b0, where a is the outer side (+reach) and b the inner side (-reach).
            void quad(Vec a0, Vec a1, Vec b1, Vec b0, float reach) {
                add(a0, reach);
                add(a1, reach);
                add(b1, -reach);
                add(a0, reach);
                add(b1, -reach);
                add(b0, -reach);
            }
        };

        // Chooses the continuation of a chain at a corner shared by two tiles: right, then straight, then
        // left.
        int turnRank(Vertex from, Vertex via, Vertex to) {
            const std::int32_t dx0 = via.x - from.x;
            const std::int32_t dy0 = via.y - from.y;
            const std::int32_t dx1 = to.x - via.x;
            const std::int32_t dy1 = to.y - via.y;
            const std::int32_t turn = dx0 * dy1 - dy0 * dx1;
            if (turn > 0) {
                return 0;
            }
            return turn == 0 ? 1 : 2;
        }

        std::vector<std::vector<Vertex>> chainRings(std::vector<Edge>& edges) {
            std::vector<std::vector<Vertex>> rings;
            const auto outgoing = [&edges](Vertex v) {
                const auto first = std::ranges::lower_bound(edges, v, {}, &Edge::from);
                auto last = first;
                while (last != edges.end() && last->from == v) {
                    ++last;
                }
                return std::pair{first, last};
            };
            for (std::size_t start = 0; start < edges.size(); ++start) {
                if (edges[start].used) {
                    continue;
                }
                std::vector<Vertex> ring;
                std::size_t current = start;
                do {
                    edges[current].used = true;
                    ring.push_back(edges[current].from);
                    const Vertex from = edges[current].from;
                    const Vertex via = edges[current].to;
                    const auto [first, last] = outgoing(via);
                    auto best = first;
                    for (auto it = first; it != last; ++it) {
                        if (turnRank(from, via, it->to) < turnRank(from, via, best->to)) {
                            best = it;
                        }
                    }
                    current = static_cast<std::size_t>(best - edges.begin());
                } while (current != start);
                rings.push_back(std::move(ring));
            }
            return rings;
        }

        void strokeRing(const std::vector<Vertex>& ring, const OutlineCorner& corner, float reach,
                        Mesh& mesh) {
            const std::size_t count = ring.size();
            std::vector<Vec> points(count);
            for (std::size_t i = 0; i < count; ++i) {
                const OutlinePoint p = corner(ring[i].x, ring[i].y);
                points[i] = {p.x, p.y};
            }
            std::vector<Join> joins(count);
            for (std::size_t i = 0; i < count; ++i) {
                const Vec before = points[(i + count - 1) % count];
                const Vec after = points[(i + 1) % count];
                joins[i] = makeJoin(points[i], unit(before, points[i]), unit(points[i], after), reach);
                if (joins[i].bevel) {
                    const SidePoints& side = joins[i].outerConvex ? joins[i].outer : joins[i].inner;
                    const float sign = joins[i].outerConvex ? reach : -reach;
                    mesh.add(points[i], 0.0F);
                    mesh.add(side.in, sign);
                    mesh.add(side.out, sign);
                }
            }
            for (std::size_t i = 0; i < count; ++i) {
                const Join& a = joins[i];
                const Join& b = joins[(i + 1) % count];
                mesh.quad(a.outer.out, b.outer.in, b.inner.in, a.inner.out, reach);
            }
        }

        void strokeInnerEdge(Vertex from, Vertex to, const OutlineCorner& corner, float reach, Mesh& mesh) {
            const OutlinePoint p = corner(from.x, from.y);
            const OutlinePoint q = corner(to.x, to.y);
            const Vec a{p.x, p.y};
            const Vec b{q.x, q.y};
            const Vec offset = outerNormal(unit(a, b)) * reach;
            mesh.quad(a + offset, b + offset, b - offset, a - offset, reach);
        }

    } // namespace

    std::vector<OutlineVertex> buildTileOutline(std::span<const sim::TilePos> tiles,
                                                const OutlineCorner& corner, float halfWidth,
                                                bool innerEdges) {
        std::vector<Vertex> sorted;
        sorted.reserve(tiles.size());
        for (const sim::TilePos tile : tiles) {
            sorted.push_back({tile.x, tile.y});
        }
        std::ranges::sort(sorted);
        const auto [dupFirst, dupLast] = std::ranges::unique(sorted);
        sorted.erase(dupFirst, dupLast);
        const auto contains = [&sorted](std::int32_t x, std::int32_t y) {
            return std::ranges::binary_search(sorted, Vertex{x, y});
        };

        std::vector<Edge> edges;
        for (const Vertex t : sorted) {
            if (!contains(t.x, t.y - 1)) {
                edges.push_back({{t.x, t.y}, {t.x + 1, t.y}});
            }
            if (!contains(t.x + 1, t.y)) {
                edges.push_back({{t.x + 1, t.y}, {t.x + 1, t.y + 1}});
            }
            if (!contains(t.x, t.y + 1)) {
                edges.push_back({{t.x + 1, t.y + 1}, {t.x, t.y + 1}});
            }
            if (!contains(t.x - 1, t.y)) {
                edges.push_back({{t.x, t.y + 1}, {t.x, t.y}});
            }
        }
        std::ranges::sort(edges, {}, &Edge::from);

        const float reach = halfWidth + 1.0F;
        Mesh mesh;
        for (const std::vector<Vertex>& ring : chainRings(edges)) {
            strokeRing(ring, corner, reach, mesh);
        }
        if (innerEdges) {
            for (const Vertex t : sorted) {
                if (contains(t.x + 1, t.y)) {
                    strokeInnerEdge({t.x + 1, t.y}, {t.x + 1, t.y + 1}, corner, reach, mesh);
                }
                if (contains(t.x, t.y + 1)) {
                    strokeInnerEdge({t.x, t.y + 1}, {t.x + 1, t.y + 1}, corner, reach, mesh);
                }
            }
        }
        return std::move(mesh.vertices);
    }

} // namespace kr::render
