#include <kr/render/terrain_appearance.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/terrain_kind.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdint>
#include <set>
#include <vector>

using kr::data::TileLook;
using kr::render::computedTileLook;
using kr::render::dominantTileKind;
using kr::render::PackedTileLook;
using kr::render::packTileLook;
using kr::render::SavedTerrainLook;
using kr::render::TerrainStyle;
using kr::render::tileLook;
using kr::render::tileVariantHash;
using kr::render::unpackTileLook;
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

    TileLook sampleLook() {
        TileLook look;
        look.baseTile = 1023;
        look.rotation = 3;
        look.blendingLvl = 15;
        look.layers[0] = {31, 19, 2, 0b1010};
        look.layers[1] = {5, 4, 1, 0b0001};
        return look;
    }

    // Saved look of the whole terrain with its current kinds as the snapshot; tile i gets base tile 500 + i.
    SavedTerrainLook savedFor(const Terrain& terrain) {
        SavedTerrainLook saved;
        const auto kinds = terrain.view().kinds;
        saved.kindSnapshot.assign(kinds.begin(), kinds.end());
        for (std::int32_t i = 0; i < terrain.width() * terrain.height(); ++i) {
            TileLook look;
            look.baseTile = static_cast<std::uint16_t>(500 + i);
            look.blendingLvl = 8;
            look.layers[0] = {2, 5, 1, 0b0011};
            saved.looks.push_back(look);
        }
        return saved;
    }

}

TEST_CASE("packTileLook layout is pinned (ADR-0006, point 5)", "[render][terrain]") {
    const PackedTileLook packed = packTileLook(sampleLook());
    CHECK(packed[0] == (1023U | (3U << 10U) | (15U << 12U)));
    CHECK(packed[1] == (31U | (19U << 5U) | (2U << 10U) | (0b1010U << 12U)));
    CHECK(packed[2] == (5U | (4U << 5U) | (1U << 10U) | (0b0001U << 12U)));
    CHECK(packed[3] == 0);
    CHECK(packTileLook(TileLook{}) == PackedTileLook{});
}

TEST_CASE("unpackTileLook inverts packTileLook", "[render][terrain]") {
    CHECK(unpackTileLook(packTileLook(sampleLook())) == sampleLook());
    TileLook look;
    look.baseTile = 7;
    look.rotation = 1;
    look.layers[2] = {1, 16, 3, 0b1111};
    CHECK(unpackTileLook(packTileLook(look)) == look);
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

TEST_CASE("computedTileLook uses the base tile and the variant rotation, no layers", "[render][terrain]") {
    const TerrainStyle style = testStyle();
    Terrain terrain(4, 3);
    terrain.setVertexKind(2, 1, static_cast<TerrainKind>(4));
    terrain.setVertexKind(3, 1, static_cast<TerrainKind>(4));
    terrain.setVertexKind(2, 2, static_cast<TerrainKind>(4));
    const auto view = terrain.view();
    for (std::int32_t y = 0; y < 3; ++y) {
        for (std::int32_t x = 0; x < 4; ++x) {
            const TileLook look = computedTileLook(view, style, x, y, 99);
            CHECK(look.rotation == (tileVariantHash(x, y, 99) & 3U));
            CHECK(look.blendingLvl == 0);
            CHECK(look.layers == TileLook{}.layers);
        }
    }
    CHECK(computedTileLook(view, style, 0, 0, 99).baseTile == 101); // all Grass
    CHECK(computedTileLook(view, style, 2, 1, 99).baseTile == 104); // 3 of 4 corners are kind 4
    CHECK(computedTileLook(view, style, 1, 1, 99).baseTile == 101); // 2 of 4: Grass has lower order
}

TEST_CASE("TerrainStyle falls back to kind 0 for unknown kinds", "[render][terrain]") {
    const TerrainStyle style = testStyle();
    CHECK(style.baseTile(4) == 104);
    CHECK(style.baseTile(29) == 100);
    CHECK(style.order(29) == 0);
}

TEST_CASE("tileLook keeps the saved look while the corners match the snapshot", "[render][terrain]") {
    const TerrainStyle style = testStyle();
    Terrain terrain(3, 2);
    const SavedTerrainLook saved = savedFor(terrain);
    REQUIRE(saved.fits(terrain.view()));
    CHECK(tileLook(terrain.view(), style, saved, 1, 1, 5) == saved.looks[4]);

    // Vertex (2, 1) is a corner of tiles (1, 0), (2, 0), (1, 1), (2, 1); the rest keep their saved look.
    terrain.setVertexKind(2, 1, static_cast<TerrainKind>(2));
    const auto view = terrain.view();
    for (std::int32_t y = 0; y < 2; ++y) {
        for (std::int32_t x = 0; x < 3; ++x) {
            const bool touched = x >= 1;
            const TileLook expected = touched ? computedTileLook(view, style, x, y, 5)
                                              : saved.looks[static_cast<std::size_t>(y * 3 + x)];
            CHECK(tileLook(view, style, saved, x, y, 5) == expected);
        }
    }

    // Painting the original kind back restores the saved look.
    terrain.setVertexKind(2, 1, TerrainKind::Grass);
    CHECK(tileLook(terrain.view(), style, saved, 2, 1, 5) == saved.looks[5]);
}

TEST_CASE("tileLook never computes a tile with a Custom corner", "[render][terrain]") {
    const TerrainStyle style = testStyle();
    Terrain terrain(2, 1);
    const SavedTerrainLook saved = savedFor(terrain);
    // Custom on a corner differs from the snapshot, yet the saved look stays.
    terrain.setVertexKind(1, 0, TerrainKind::Custom);
    CHECK(tileLook(terrain.view(), style, saved, 0, 0, 5) == saved.looks[0]);
    CHECK(tileLook(terrain.view(), style, saved, 1, 0, 5) == saved.looks[1]);
    // Without a saved look such a tile is tile 0, while its neighbour without Custom is computed.
    terrain.setVertexKind(0, 0, TerrainKind::Custom);
    terrain.setVertexKind(1, 0, TerrainKind::Grass);
    CHECK(tileLook(terrain.view(), style, {}, 0, 0, 5) == TileLook{});
    CHECK(tileLook(terrain.view(), style, {}, 1, 0, 5) == computedTileLook(terrain.view(), style, 1, 0, 5));
}

TEST_CASE("tileLook ignores a saved look of another size", "[render][terrain]") {
    const TerrainStyle style = testStyle();
    const Terrain small(2, 2);
    const Terrain terrain(3, 2);
    const SavedTerrainLook saved = savedFor(small);
    CHECK_FALSE(saved.fits(terrain.view()));
    CHECK(tileLook(terrain.view(), style, saved, 1, 1, 5) ==
          computedTileLook(terrain.view(), style, 1, 1, 5));
}

TEST_CASE("computeTileLooks fills only the clipped rectangle", "[render][terrain]") {
    const TerrainStyle style = testStyle();
    const Terrain terrain(3, 2);
    TileLook marker;
    marker.baseTile = 999;
    std::vector<TileLook> out(6, marker);
    kr::render::computeTileLooks(terrain.view(), style, {}, 5, {1, -1, 9, 1}, out);
    CHECK(out[0] == marker);
    CHECK(out[1] == computedTileLook(terrain.view(), style, 1, 0, 5));
    CHECK(out[2] == computedTileLook(terrain.view(), style, 2, 0, 5));
    CHECK(out[3] == marker);
    CHECK(out[4] == marker);
    CHECK(out[5] == marker);
}
