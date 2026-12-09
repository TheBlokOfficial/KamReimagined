#include <kr/render/tile_outline.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <set>
#include <utility>
#include <vector>

using kr::render::buildTileOutline;
using kr::render::OutlineCorner;
using kr::render::OutlinePoint;
using kr::render::OutlineVertex;
using kr::sim::TilePos;

namespace {

    constexpr float kTile = 10.0F;
    constexpr float kHalf = 1.0F;
    constexpr float kReach = kHalf + 1.0F;

    OutlinePoint flat(std::int32_t x, std::int32_t y) {
        return {static_cast<float>(x) * kTile, static_cast<float>(y) * kTile};
    }

    std::vector<TilePos> block(std::int32_t w, std::int32_t h) {
        std::vector<TilePos> tiles;
        for (std::int32_t y = 0; y < h; ++y) {
            for (std::int32_t x = 0; x < w; ++x) {
                tiles.push_back({x + 2, y + 3});
            }
        }
        return tiles;
    }

    float triangleArea(const OutlineVertex& a, const OutlineVertex& b, const OutlineVertex& c) {
        return std::abs((b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y)) * 0.5F;
    }

    float totalArea(const std::vector<OutlineVertex>& mesh) {
        float area = 0.0F;
        for (std::size_t i = 0; i + 2 < mesh.size(); i += 3) {
            area += triangleArea(mesh[i], mesh[i + 1], mesh[i + 2]);
        }
        return area;
    }

    // Centre of the quad of each six-vertex group, rounded to a grid so equal centres compare equal.
    std::multiset<std::pair<long, long>> quadCentres(const std::vector<OutlineVertex>& mesh) {
        std::multiset<std::pair<long, long>> centres;
        for (std::size_t i = 0; i + 5 < mesh.size(); i += 6) {
            float x = 0.0F;
            float y = 0.0F;
            for (const std::size_t k : {0U, 1U, 2U, 5U}) {
                x += mesh[i + k].x * 0.25F;
                y += mesh[i + k].y * 0.25F;
            }
            centres.insert({std::lround(x * 100.0F), std::lround(y * 100.0F)});
        }
        return centres;
    }

} // namespace

TEST_CASE("a single flat tile is one mitred ring with the area of its band", "[render][tile_outline]") {
    const std::vector<TilePos> tiles{{4, 5}};
    const auto mesh = buildTileOutline(tiles, flat, kHalf, false);

    REQUIRE(mesh.size() == 24); // four quads, no bevel
    // Band between the squares of half side (kTile / 2 + reach) and (kTile / 2 - reach).
    REQUIRE(totalArea(mesh) == Catch::Approx(8.0F * kTile * kReach).margin(1e-3));
}

TEST_CASE("the mitre points of a sloped tile are the intersections of the offset lines",
          "[render][tile_outline]") {
    // Heights lift vertex (1, 0) by 3 tile units and shear the tile.
    const OutlineCorner sloped = [](std::int32_t x, std::int32_t y) {
        const float lift = (x == 1 && y == 0) ? 7.0F : 0.0F;
        return OutlinePoint{static_cast<float>(x) * kTile + static_cast<float>(y) * 2.0F,
                            static_cast<float>(y) * kTile - lift};
    };
    const std::vector<TilePos> tiles{{0, 0}};
    const auto mesh = buildTileOutline(tiles, sloped, kHalf, false);
    REQUIRE(mesh.size() == 24);

    for (std::size_t q = 0; q < 4; ++q) {
        const OutlineVertex* v = &mesh[q * 6]; // a0 a1 b1 a0 b1 b0
        const OutlinePoint start{(v[0].x + v[5].x) * 0.5F, (v[0].y + v[5].y) * 0.5F};
        const OutlinePoint end{(v[1].x + v[2].x) * 0.5F, (v[1].y + v[2].y) * 0.5F};
        const float len = std::hypot(end.x - start.x, end.y - start.y);
        const float nx = (end.y - start.y) / len;
        const float ny = -(end.x - start.x) / len;
        for (const std::size_t k : {0U, 1U, 2U, 5U}) {
            const float signedDistance = (v[k].x - start.x) * nx + (v[k].y - start.y) * ny;
            REQUIRE(signedDistance == Catch::Approx(v[k].distance).margin(1e-4));
        }
    }
}

TEST_CASE("a 3x3 footprint draws every inner edge once", "[render][tile_outline]") {
    const auto tiles = block(3, 3);
    const auto mesh = buildTileOutline(tiles, flat, kHalf, true);

    // 12 boundary segments and 12 inner edges, one quad each.
    REQUIRE(mesh.size() == 24 * 6);
    std::multiset<std::pair<long, long>> expected;
    const auto midpoint = [&expected](float x0, float y0, float x1, float y1) {
        expected.insert({std::lround((x0 + x1) * 50.0F), std::lround((y0 + y1) * 50.0F)});
    };
    for (std::int32_t i = 0; i < 3; ++i) {
        for (std::int32_t j = 0; j < 4; ++j) {
            const OutlinePoint a = flat(2 + j, 3 + i);
            const OutlinePoint b = flat(2 + j, 3 + i + 1);
            midpoint(a.x, a.y, b.x, b.y); // vertical edge at column j
            const OutlinePoint c = flat(2 + i, 3 + j);
            const OutlinePoint d = flat(2 + i + 1, 3 + j);
            midpoint(c.x, c.y, d.x, d.y); // horizontal edge at row j
        }
    }
    // Quads of the boundary ring are centred on their edge, so they match the edge midpoints too.
    REQUIRE(quadCentres(mesh) == expected);

    const auto perimeterOnly = buildTileOutline(tiles, flat, kHalf, false);
    REQUIRE(perimeterOnly.size() == 12 * 6);
}

TEST_CASE("an L shape is one ring and a ring of tiles has a hole", "[render][tile_outline]") {
    const std::vector<TilePos> lShape{{0, 0}, {0, 1}, {1, 1}};
    REQUIRE(buildTileOutline(lShape, flat, kHalf, false).size() == 8 * 6);

    auto ring = block(3, 3);
    ring.erase(ring.begin() + 4);                                         // the centre tile
    REQUIRE(buildTileOutline(ring, flat, kHalf, false).size() == 16 * 6); // outer 12 plus hole 4 segments

    // Two tiles touching at a corner give two separate rings, whichever order they come in.
    const std::vector<TilePos> diagonalA{{0, 0}, {1, 1}};
    const std::vector<TilePos> diagonalB{{1, 1}, {0, 0}, {1, 1}};
    const auto a = buildTileOutline(diagonalA, flat, kHalf, false);
    REQUIRE(a.size() == 8 * 6);
    const auto b = buildTileOutline(diagonalB, flat, kHalf, false);
    REQUIRE(quadCentres(a) == quadCentres(b));
}

TEST_CASE("a corner sharper than the miter limit is bevelled and stays close", "[render][tile_outline]") {
    // Vertex (1, 0) is a near hairpin: the top edge arrives from the left and the right edge goes back left.
    const OutlineCorner hairpin = [](std::int32_t x, std::int32_t y) {
        if (x == 1 && y == 1) {
            return OutlinePoint{0.0F, 3.0F};
        }
        return OutlinePoint{static_cast<float>(x) * 100.0F, static_cast<float>(y) * 100.0F};
    };
    const std::vector<TilePos> tiles{{0, 0}};
    const auto mesh = buildTileOutline(tiles, hairpin, kHalf, false);

    REQUIRE(mesh.size() > 24);
    const std::array<OutlinePoint, 4> corners{hairpin(0, 0), hairpin(1, 0), hairpin(1, 1), hairpin(0, 1)};
    for (const OutlineVertex& v : mesh) {
        REQUIRE(std::isfinite(v.x));
        REQUIRE(std::isfinite(v.y));
        const bool near = std::ranges::any_of(corners, [&v](const OutlinePoint& c) {
            return std::hypot(v.x - c.x, v.y - c.y) <= 4.0F * kReach + 1e-3F;
        });
        REQUIRE(near);
    }
}
