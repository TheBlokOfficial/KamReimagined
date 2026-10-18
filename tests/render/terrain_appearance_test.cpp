#include <kr/render/terrain_appearance.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/terrain_kind.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdint>
#include <set>
#include <vector>

using kr::render::appearanceRotation;
using kr::render::appearanceTileId;
using kr::render::dominantTileKind;
using kr::render::packAppearance;
using kr::render::TerrainStyle;
using kr::render::tileAppearance;
using kr::render::tileVariantHash;
using kr::sim::Terrain;
using kr::sim::TerrainKind;

namespace {

    // Kind k has base tile 100 + k; order is the kind number except kind 3, which sorts below everything
    // (like KaM's water kinds).
    TerrainStyle testStyle() {
        std::vector<kr::data::TerrainBaseTile> kinds;
        for (std::int16_t kind = 0; kind < 5; ++kind) {
            kinds.push_back({static_cast<std::uint16_t>(100 + kind), kind == 3 ? std::int16_t{-4} : kind});
        }
        return TerrainStyle(std::move(kinds));
    }

    // 1 x 1 tile map with the given corner kinds: top-left, top-right, bottom-left, bottom-right.
    Terrain cornerTerrain(std::array<std::uint8_t, 4> corners) {
        Terrain terrain(1, 1);
        terrain.setVertexKind(0, 0, static_cast<TerrainKind>(corners[0]));
        terrain.setVertexKind(1, 0, static_cast<TerrainKind>(corners[1]));
        terrain.setVertexKind(0, 1, static_cast<TerrainKind>(corners[2]));
        terrain.setVertexKind(1, 1, static_cast<TerrainKind>(corners[3]));
        return terrain;
    }

    std::uint8_t dominant(std::array<std::uint8_t, 4> corners) {
        const Terrain terrain = cornerTerrain(corners);
        return dominantTileKind(terrain.view(), testStyle(), 0, 0);
    }

}

TEST_CASE("packAppearance keeps tile id and rotation apart", "[render][terrain]") {
    for (std::uint8_t rotation = 0; rotation < 4; ++rotation) {
        const std::uint16_t packed = packAppearance(16383, rotation);
        CHECK(appearanceTileId(packed) == 16383);
        CHECK(appearanceRotation(packed) == rotation);
    }
    CHECK(packAppearance(132, 2) == (132 | (2U << 14U)));
}

TEST_CASE("tileVariantHash is pinned", "[render][terrain]") {
    // Rotations of generated maps depend on these values; a change reshuffles every map's look.
    CHECK(tileVariantHash(0, 0, 0) == 0x00000000U);
    CHECK(tileVariantHash(1, 0, 0) == 0xE220A839U);
    CHECK(tileVariantHash(0, 1, 0) == 0x68850AC7U);
    CHECK(tileVariantHash(17, 42, 0x0123456789ABCDEFULL) == 0x0E3D7059U);
}

TEST_CASE("tileVariantHash spreads rotations over neighbouring tiles", "[render][terrain]") {
    std::array<int, 4> rotations{};
    std::set<std::uint32_t> distinct;
    for (std::int32_t y = 0; y < 32; ++y) {
        for (std::int32_t x = 0; x < 32; ++x) {
            const std::uint32_t hash = tileVariantHash(x, y, 7);
            ++rotations[hash & 3U];
            distinct.insert(hash);
        }
    }
    CHECK(distinct.size() == 1024);
    for (const int count : rotations) {
        CHECK(count > 200); // 256 expected per rotation
    }
    CHECK(tileVariantHash(3, 5, 1) != tileVariantHash(3, 5, 2));
    CHECK(tileVariantHash(3, 5, 1) != tileVariantHash(5, 3, 1));
}

TEST_CASE("dominantTileKind picks the most common corner kind", "[render][terrain]") {
    CHECK(dominant({2, 2, 2, 2}) == 2);
    CHECK(dominant({4, 4, 4, 1}) == 4);
    CHECK(dominant({1, 4, 4, 4}) == 4);
    CHECK(dominant({1, 2, 4, 4}) == 4);
}

TEST_CASE("dominantTileKind breaks ties by order, then kind number", "[render][terrain]") {
    CHECK(dominant({1, 4, 1, 4}) == 1);
    CHECK(dominant({4, 1, 4, 1}) == 1);
    CHECK(dominant({4, 3, 3, 4}) == 3); // kind 3 has order -4
    CHECK(dominant({1, 2, 4, 0}) == 0);
    CHECK(dominant({4, 2, 3, 1}) == 3);
}

TEST_CASE("tileAppearance uses the base tile and the variant rotation", "[render][terrain]") {
    const TerrainStyle style = testStyle();
    Terrain terrain(4, 3);
    terrain.setVertexKind(2, 1, static_cast<TerrainKind>(4));
    terrain.setVertexKind(3, 1, static_cast<TerrainKind>(4));
    terrain.setVertexKind(2, 2, static_cast<TerrainKind>(4));
    const auto view = terrain.view();
    for (std::int32_t y = 0; y < 3; ++y) {
        for (std::int32_t x = 0; x < 4; ++x) {
            const std::uint16_t appearance = tileAppearance(view, style, x, y, 99);
            CHECK(appearanceRotation(appearance) == (tileVariantHash(x, y, 99) & 3U));
        }
    }
    CHECK(appearanceTileId(tileAppearance(view, style, 0, 0, 99)) == 101); // all Grass
    CHECK(appearanceTileId(tileAppearance(view, style, 2, 1, 99)) == 104); // 3 of 4 corners are kind 4
    CHECK(appearanceTileId(tileAppearance(view, style, 1, 1, 99)) == 101); // 2 of 4: Grass has lower order
}

TEST_CASE("TerrainStyle falls back to kind 0 for unknown kinds", "[render][terrain]") {
    const TerrainStyle style = testStyle();
    CHECK(style.baseTile(4) == 104);
    CHECK(style.baseTile(29) == 100);
    CHECK(style.order(29) == 0);
}

TEST_CASE("computeAppearances fills only the clipped rectangle", "[render][terrain]") {
    const TerrainStyle style = testStyle();
    const Terrain terrain(3, 2);
    std::vector<std::uint16_t> out(6, 0xFFFF);
    kr::render::computeAppearances(terrain.view(), style, 5, {1, -1, 9, 1}, out);
    CHECK(out[0] == 0xFFFF);
    CHECK(out[1] == tileAppearance(terrain.view(), style, 1, 0, 5));
    CHECK(out[2] == tileAppearance(terrain.view(), style, 2, 0, 5));
    CHECK(out[3] == 0xFFFF);
    CHECK(out[4] == 0xFFFF);
    CHECK(out[5] == 0xFFFF);
}
