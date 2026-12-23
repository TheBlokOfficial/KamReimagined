#include <kr/data/deposit_table.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/terrain_transitions.hpp>
#include <kr/render/terrain_appearance.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/terrain_kind.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <bit>
#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <set>
#include <vector>

using kr::data::SavedTerrainLook;
using kr::data::TileLayerLook;
using kr::data::TileLook;
using kr::render::computedTileLook;
using kr::render::PackedTileLook;
using kr::render::packTileLook;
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

    // The style built from assets_src/terrain (KR_TERRAIN_ASSETS_DIR, set in tests/CMakeLists.txt).
    TerrainStyle realStyle() {
        const std::filesystem::path dir = KR_TERRAIN_ASSETS_DIR;
        const auto kinds = kr::data::readTerrainKinds(dir / "terrain_kinds.json");
        INFO(kinds.error.toString());
        REQUIRE(kinds.ok());
        const auto transitions =
            kr::data::readTerrainTransitions(dir / "terrain_transitions.json", kinds.table);
        INFO(transitions.error.toString());
        REQUIRE(transitions.ok());
        return TerrainStyle(kinds.table.baseTiles(), transitions.transitions);
    }

    kr::data::DepositTable realDeposits() {
        const std::filesystem::path dir = KR_TERRAIN_ASSETS_DIR;
        const auto kinds = kr::data::readTerrainKinds(dir / "terrain_kinds.json");
        REQUIRE(kinds.ok());
        const auto deposits = kr::data::readDeposits(dir / "deposits.json", kinds.table);
        INFO(deposits.error.toString());
        REQUIRE(deposits.ok());
        return deposits.table;
    }

    // Kind numbers and base tiles: research terrain-mask-selection.md section 1.1-1.2.
    constexpr std::uint8_t kGrass = 1;
    constexpr std::uint8_t kMoss = 2;
    constexpr std::uint8_t kPaleGrass = 3;
    constexpr std::uint8_t kSand = 8;
    constexpr std::uint8_t kStone = 19;
    constexpr std::uint8_t kGoldMount = 20;
    constexpr std::uint8_t kAbyss = 22;
    constexpr std::uint8_t kGravel = 23;
    constexpr std::uint8_t kWater = 27;
    constexpr std::uint8_t kLava = 29;
    constexpr std::uint16_t kGrassTile = 0;
    constexpr std::uint16_t kGravelTile = 20;
    constexpr std::uint16_t kWaterTile = 192;

    // Mask images of mkSoft2 (computedLayers): Soft1's 4949..4952 are images 0..3, Soft2's 4959 Straight,
    // 4960 Diagonal, 4961 Corner, 4962 Opposite are 4..7 (section 1.3).
    constexpr std::uint8_t kSoft2Straight = 4;
    constexpr std::uint8_t kSoft2Diagonal = 5;
    constexpr std::uint8_t kSoft2Corner = 6;
    constexpr std::uint8_t kSoft2Opposite = 7;
    constexpr std::uint8_t kComputedBlending = 8;

    constexpr std::uint8_t kNW = 0b0001;
    constexpr std::uint8_t kNE = 0b0010;
    constexpr std::uint8_t kSE = 0b0100;
    constexpr std::uint8_t kSW = 0b1000;

    TileLook plainLook(std::uint16_t tile, std::uint8_t rotation) {
        TileLook look;
        look.baseTile = tile;
        look.rotation = rotation;
        return look;
    }

    TileLook layeredLook(std::uint16_t base, std::initializer_list<TileLayerLook> layers) {
        TileLook look;
        look.baseTile = base;
        look.blendingLvl = kComputedBlending;
        std::size_t i = 0;
        for (const TileLayerLook& layer : layers) {
            look.layers[i++] = layer;
        }
        return look;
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

    // An id past the 10-bit field clamps to the last id instead of aliasing a low one.
    TileLook wide;
    wide.baseTile = 1100;
    CHECK(packTileLook(wide)[0] == 1023U);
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

TEST_CASE("computedTileLook is lookFromCorners with the tile's corners and variant hash",
          "[render][terrain]") {
    const TerrainStyle style = realStyle();
    Terrain terrain(4, 3);
    terrain.setVertexKind(2, 1, static_cast<TerrainKind>(kMoss));
    terrain.setVertexKind(3, 1, static_cast<TerrainKind>(kGravel));
    terrain.setVertexKind(2, 2, static_cast<TerrainKind>(kMoss));
    const auto view = terrain.view();
    for (std::int32_t y = 0; y < 3; ++y) {
        for (std::int32_t x = 0; x < 4; ++x) {
            // Corner order NW, NE, SE, SW; the terrain addresses vertices as (x, y).
            const std::array<std::uint8_t, 4> corners{
                view.kinds[view.vertexIndex(x, y)], view.kinds[view.vertexIndex(x + 1, y)],
                view.kinds[view.vertexIndex(x + 1, y + 1)], view.kinds[view.vertexIndex(x, y + 1)]};
            CHECK(computedTileLook(view, style, x, y, 99) ==
                  style.lookFromCorners(corners, tileVariantHash(x, y, 99)));
        }
    }
    // Tile (1, 1) has Moss at NE and SE: the Moss/Grass half tile 18 (Combo -18), upper on the right.
    CHECK(computedTileLook(view, style, 1, 1, 99) == plainLook(18, 3));
}

TEST_CASE("lookFromCorners: a solid tile is its base tile or a RandomTiling variant", "[render][terrain]") {
    const TerrainStyle style = realStyle();
    // Gravel has no RandomTiling row: base tile, rotation from hash bits 0-1.
    CHECK(style.lookFromCorners({kGravel, kGravel, kGravel, kGravel}, 0xFFFFFFFEU) ==
          plainLook(kGravelTile, 2));
    // Stone is always random (oneIn 1): bits 16+ modulo the weight sum 8 pick 129, 130, 131, 132, 134, ...
    CHECK(style.lookFromCorners({kStone, kStone, kStone, kStone}, 0x00050003U) == plainLook(135, 3));
    CHECK(style.lookFromCorners({kStone, kStone, kStone, kStone}, 0x00080000U) == plainLook(129, 0));
    // Grass (oneIn 6): bits 2-15 modulo 6 must be 0, then weights 3,3,3,3,1,1,1 for 1, 2, 3, 5, 11, 13, 14.
    CHECK(style.lookFromCorners({kGrass, kGrass, kGrass, kGrass}, (13U << 16U) | (1U << 2U) | 2U) ==
          plainLook(kGrassTile, 2));
    CHECK(style.lookFromCorners({kGrass, kGrass, kGrass, kGrass}, (13U << 16U) | (6U << 2U) | 1U) ==
          plainLook(13, 1));
    CHECK(style.lookFromCorners({kGrass, kGrass, kGrass, kGrass}, 12U << 16U) == plainLook(11, 0));
    CHECK(style.lookFromCorners({kGrass, kGrass, kGrass, kGrass}, 11U << 16U) == plainLook(5, 0));

    // Over a map about 1 in 6 Grass tiles is a variant.
    int variants = 0;
    for (std::int32_t y = 0; y < 32; ++y) {
        for (std::int32_t x = 0; x < 32; ++x) {
            const TileLook look =
                style.lookFromCorners({kGrass, kGrass, kGrass, kGrass}, tileVariantHash(x, y, 3));
            variants += look.baseTile != kGrassTile ? 1 : 0;
            CHECK(look.layers == TileLook{}.layers);
        }
    }
    CHECK(variants > 120); // 171 expected
    CHECK(variants < 220);
}

TEST_CASE("lookFromCorners: one corner of the upper kind uses the Combo one-corner tile",
          "[render][terrain]") {
    const TerrainStyle style = realStyle();
    // Combo Moss x Grass one corner = -19: layout rotation (NE 0, SE 1, SW 2, NW 3) plus a half turn.
    CHECK(style.lookFromCorners({kGrass, kMoss, kGrass, kGrass}, 0) == plainLook(19, 2));
    CHECK(style.lookFromCorners({kGrass, kGrass, kMoss, kGrass}, 0) == plainLook(19, 3));
    CHECK(style.lookFromCorners({kGrass, kGrass, kGrass, kMoss}, 0) == plainLook(19, 0));
    CHECK(style.lookFromCorners({kMoss, kGrass, kGrass, kGrass}, 0) == plainLook(19, 1));
    // PaleGrass x Grass = 66, no extra turn.
    CHECK(style.lookFromCorners({kPaleGrass, kGrass, kGrass, kGrass}, 0) == plainLook(66, 3));
    // Lava x GoldMount = -15 plus lava's quarter turn.
    CHECK(style.lookFromCorners({kGoldMount, kLava, kGoldMount, kGoldMount}, 0) == plainLook(15, 3));
    // The variant hash plays no part in transition tiles.
    CHECK(style.lookFromCorners({kGrass, kMoss, kGrass, kGrass}, 0xFFFFFFFFU) == plainLook(19, 2));
}

TEST_CASE("lookFromCorners: a half uses the Combo two-corner tile", "[render][terrain]") {
    const TerrainStyle style = realStyle();
    // Rotation 0 = upper kind on top, 1 right, 2 bottom, 3 left; Moss x Grass = -18 adds a half turn.
    CHECK(style.lookFromCorners({kMoss, kMoss, kGrass, kGrass}, 0) == plainLook(18, 2));
    CHECK(style.lookFromCorners({kGrass, kGrass, kMoss, kMoss}, 0) == plainLook(18, 0));
    CHECK(style.lookFromCorners({kPaleGrass, kGrass, kGrass, kPaleGrass}, 0) == plainLook(67, 3));
    CHECK(style.lookFromCorners({kGrass, kPaleGrass, kPaleGrass, kGrass}, 0) == plainLook(67, 1));
}

TEST_CASE("lookFromCorners: three corners of the upper kind use the Combo three-corner tile",
          "[render][terrain]") {
    const TerrainStyle style = realStyle();
    // Rotation 0 = SW missing, 1 NW, 2 NE, 3 SE; Moss x Grass three corners = 9.
    CHECK(style.lookFromCorners({kMoss, kMoss, kMoss, kGrass}, 0) == plainLook(9, 0));
    CHECK(style.lookFromCorners({kGrass, kMoss, kMoss, kMoss}, 0) == plainLook(9, 1));
    CHECK(style.lookFromCorners({kMoss, kGrass, kMoss, kMoss}, 0) == plainLook(9, 2));
    CHECK(style.lookFromCorners({kMoss, kMoss, kGrass, kMoss}, 0) == plainLook(9, 3));
    CHECK(style.lookFromCorners({kGrass, kPaleGrass, kPaleGrass, kPaleGrass}, 0) == plainLook(68, 1));
}

TEST_CASE("lookFromCorners: diagonals are drawn with an Opposite mask, not a Combo tile",
          "[render][terrain]") {
    const TerrainStyle style = realStyle();
    // deviations.md #5. GetMaskType rows 7: lower order is the base, opposite pair {0,2} -> 0, {1,3} -> 1.
    CHECK(style.lookFromCorners({kMoss, kGrass, kMoss, kGrass}, 0) ==
          layeredLook(kGrassTile, {{kMoss, kSoft2Opposite, 0, kNW | kSE}}));
    CHECK(style.lookFromCorners({kGrass, kMoss, kGrass, kMoss}, 0) ==
          layeredLook(kGrassTile, {{kMoss, kSoft2Opposite, 1, kNE | kSW}}));
    // Water (order -4) is the base although Grass has the lower kind number.
    CHECK(style.lookFromCorners({kWater, kGrass, kWater, kGrass}, 0) ==
          layeredLook(kWaterTile, {{kGrass, kSoft2Opposite, 1, kNE | kSW}}));
}

TEST_CASE("lookFromCorners: a pair without a Combo tile is drawn with masks", "[render][terrain]") {
    const TerrainStyle style = realStyle();
    // Gravel x Grass has no Combo entry. GetMaskType rows 1-6.
    CHECK(style.lookFromCorners({kGrass, kGrass, kGravel, kGrass}, 0) ==
          layeredLook(kGrassTile, {{kGravel, kSoft2Corner, 2, kSE}}));
    CHECK(style.lookFromCorners({kGravel, kGravel, kGrass, kGravel}, 0) ==
          layeredLook(kGrassTile, {{kGravel, kSoft2Diagonal, 0, kNW | kNE | kSW}}));
    CHECK(style.lookFromCorners({kGravel, kGrass, kGravel, kGravel}, 0) ==
          layeredLook(kGrassTile, {{kGravel, kSoft2Diagonal, 3, kNW | kSE | kSW}}));
    CHECK(style.lookFromCorners({kGravel, kGrass, kGrass, kGravel}, 0) ==
          layeredLook(kGrassTile, {{kGravel, kSoft2Straight, 3, kNW | kSW}}));
    CHECK(style.lookFromCorners({kGrass, kGrass, kGravel, kGravel}, 0) ==
          layeredLook(kGrassTile, {{kGravel, kSoft2Straight, 2, kSE | kSW}}));
    // Abyss x Water has only the one-corner tile (upper = Water): a Water half falls back to masks.
    CHECK(style.lookFromCorners({kWater, kAbyss, kAbyss, kAbyss}, 0) == plainLook(245, 3));
    CHECK(style.lookFromCorners({kWater, kWater, kAbyss, kAbyss}, 0) ==
          layeredLook(kWaterTile, {{kAbyss, kSoft2Straight, 2, kSE | kSW}}));
}

TEST_CASE("lookFromCorners: three kinds give two layers in TER_KIND_ORDER", "[render][terrain]") {
    const TerrainStyle style = realStyle();
    // The paired kind is the base: both layers are single corners with the Corner mask (tmt3Straight Main).
    CHECK(style.lookFromCorners({kGrass, kGrass, kSand, kGravel}, 0) ==
          layeredLook(kGrassTile, {{kSand, kSoft2Corner, 2, kSE}, {kGravel, kSoft2Corner, 3, kSW}}));
    // An adjacent pair as a layer takes tmt3Straight's Extra (Straight) mask; {3,0} rotates by 3.
    CHECK(style.lookFromCorners({kGravel, kGrass, kSand, kGravel}, 0) ==
          layeredLook(kGrassTile, {{kSand, kSoft2Corner, 2, kSE}, {kGravel, kSoft2Straight, 3, kNW | kSW}}));
    // An opposite pair takes tmt3Opposite's Extra (Opposite) mask; Water stays the base.
    CHECK(style.lookFromCorners({kWater, kSand, kGravel, kSand}, 0) ==
          layeredLook(kWaterTile, {{kSand, kSoft2Opposite, 1, kNE | kSW}, {kGravel, kSoft2Corner, 2, kSE}}));
}

TEST_CASE("lookFromCorners: four kinds give three Corner layers", "[render][terrain]") {
    const TerrainStyle style = realStyle();
    // Orders: Water -4, Grass 1, Sand 8, Gravel 23; each layer's rotation is its corner (tmt4Square).
    CHECK(style.lookFromCorners({kGravel, kGrass, kWater, kSand}, 0) ==
          layeredLook(kWaterTile, {{kGrass, kSoft2Corner, 1, kNE},
                                   {kSand, kSoft2Corner, 3, kSW},
                                   {kGravel, kSoft2Corner, 0, kNW}}));
}

TEST_CASE("lookFromCorners: a Custom or unknown corner gives tile 0", "[render][terrain]") {
    const TerrainStyle style = realStyle();
    CHECK(style.lookFromCorners({0, kGrass, kGrass, kGrass}, 7) == TileLook{});
    CHECK(style.lookFromCorners({0, 0, 0, 0}, 7) == TileLook{});
    CHECK(style.lookFromCorners({kGrass, 31, kGrass, kGrass}, 7) == TileLook{});
}

TEST_CASE("every Combo tile of terrain_transitions.json yields a tile without layers", "[render][terrain]") {
    const TerrainStyle style = realStyle();
    REQUIRE_FALSE(style.transitions().combos.empty());
    int checked = 0;
    for (const kr::data::ComboTransition& combo : style.transitions().combos) {
        for (unsigned upperBits = 1; upperBits < 15; ++upperBits) {
            if (upperBits == 0b0101U || upperBits == 0b1010U) {
                continue; // diagonals use masks
            }
            const auto& tile = combo.byUpperCorners[static_cast<std::size_t>(std::popcount(upperBits)) - 1];
            if (!tile) {
                continue;
            }
            std::array<std::uint8_t, 4> corners{};
            for (std::size_t corner = 0; corner < 4; ++corner) {
                corners[corner] = ((upperBits >> corner) & 1U) != 0 ? combo.upper : combo.lower;
            }
            const TileLook look = style.lookFromCorners(corners, 0x12345678U);
            INFO("upper " << int{combo.upper} << " lower " << int{combo.lower} << " corners " << upperBits);
            CHECK(look.baseTile == tile->tileId);
            CHECK(look.blendingLvl == 0);
            CHECK(look.layers == TileLook{}.layers);
            ++checked;
        }
    }
    CHECK(checked > 1000);
}

TEST_CASE("without transitions a mixed tile shows the lowest-order kind's base", "[render][terrain]") {
    const TerrainStyle style = testStyle();
    CHECK(style.lookFromCorners({1, 4, 4, 4}, 0) == plainLook(101, 0));
    CHECK(style.lookFromCorners({4, 3, 1, 4}, 0) == plainLook(103, 0)); // kind 3 has order -4
    CHECK(style.lookFromCorners({2, 2, 2, 2}, 0x3U) == plainLook(102, 3));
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
    REQUIRE(kr::render::terrainLookFits(saved, terrain.view()));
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

TEST_CASE("a deposit tile draws a variant of its deposit whatever its corners",
          "[render][terrain][deposit]") {
    const kr::data::DepositTable table = realDeposits();
    const TerrainStyle style(std::vector<kr::data::TerrainBaseTile>{{100, 0}, {101, 1}}, {}, table);
    // Stone stage 5 has two variants, so the pick is observable.
    const kr::data::Deposit gold{kr::data::DepositResource::Stone, 5, false};
    const auto variants = table.tiles(gold);
    REQUIRE_FALSE(variants.empty());
    Terrain terrain(4, 4);
    terrain.setDeposit(1, 1, kr::sim::encodeDeposit(gold));
    const SavedTerrainLook none;
    std::set<std::uint16_t> seen;
    for (std::uint64_t seed = 0; seed < 32; ++seed) {
        const TileLook look = tileLook(terrain.view(), style, none, 1, 1, seed);
        CHECK(table.fromTile(look.baseTile) == gold);
        CHECK(look == tileLook(terrain.view(), style, none, 1, 1, seed));
        CHECK(look.rotation < 4);
        seen.insert(look.baseTile);
    }
    CHECK(seen.size() == variants.size());
    // A tile without a deposit is unaffected.
    CHECK(tileLook(terrain.view(), style, none, 2, 2, 5) == computedTileLook(terrain.view(), style, 2, 2, 5));
}

TEST_CASE("tileLook keeps a saved look showing the same deposit and replaces another",
          "[render][terrain][deposit]") {
    const kr::data::DepositTable table = realDeposits();
    const TerrainStyle style(std::vector<kr::data::TerrainBaseTile>{{100, 0}, {101, 1}}, {}, table);
    const kr::data::Deposit gold4{kr::data::DepositResource::Gold, 4, false};
    const kr::data::Deposit gold3{kr::data::DepositResource::Gold, 3, false};
    Terrain terrain(2, 2);
    terrain.setDeposit(0, 0, kr::sim::encodeDeposit(gold4));
    SavedTerrainLook saved = savedFor(terrain);
    saved.looks[0] = plainLook(table.tiles(gold4)[0], 2);
    CHECK(tileLook(terrain.view(), style, saved, 0, 0, 9) == saved.looks[0]);

    terrain.setDeposit(0, 0, kr::sim::encodeDeposit(gold3));
    const TileLook look = tileLook(terrain.view(), style, saved, 0, 0, 9);
    CHECK(look != saved.looks[0]);
    CHECK(table.fromTile(look.baseTile) == gold3);
}

TEST_CASE("a tile style turns what is free to turn and keeps a deposit's amount", "[render][terrain]") {
    const TerrainStyle style = realStyle();
    constexpr std::uint16_t kShore = 127;
    constexpr std::uint16_t kShoreReversed = 126;
    Terrain terrain(2, 1);
    // Tile (0, 0) is water; tile (1, 0) has grass at one corner, a shore.
    for (std::int32_t y = 0; y <= 1; ++y) {
        for (std::int32_t x = 0; x <= 2; ++x) {
            terrain.setVertexKind(x, y,
                                  static_cast<kr::sim::TerrainKind>(x == 2 && y == 0 ? kGrass : kWater));
        }
    }
    SavedTerrainLook saved;
    const TileLook shore = tileLook(terrain.view(), style, saved, 1, 0, 5);
    REQUIRE(shore.baseTile == kShore);
    for (std::uint8_t turn = 0; turn < 4; ++turn) {
        saved.styles.assign(2, kr::data::makeTileStyle(turn, false));
        CHECK(tileLook(terrain.view(), style, saved, 0, 0, 5) == plainLook(kWaterTile, turn));
        const TileLook turned = tileLook(terrain.view(), style, saved, 1, 0, 5);
        CHECK(turned.rotation == shore.rotation);
        CHECK(turned.baseTile == (((turn - shore.rotation) & 3) == 3 ? kShoreReversed : kShore));
    }

    // Three kinds of corner: the base under the layers turns.
    terrain.setVertexKind(2, 1, static_cast<kr::sim::TerrainKind>(kMoss));
    saved.styles.assign(2, kr::data::makeTileStyle(2, true));
    CHECK(tileLook(terrain.view(), style, saved, 1, 0, 5).rotation == 2);

    const kr::data::DepositTable table = realDeposits();
    const TerrainStyle ores(std::vector<kr::data::TerrainBaseTile>{{100, 0}}, {}, table);
    const kr::data::Deposit stone3{kr::data::DepositResource::Stone, 3, false};
    Terrain mine(1, 1);
    mine.setDeposit(0, 0, kr::sim::encodeDeposit(stone3));
    saved.styles.assign(1, kr::data::makeTileStyle(1, false));
    for (std::uint64_t seed = 0; seed < 8; ++seed) {
        CHECK(tileLook(mine.view(), ores, saved, 0, 0, seed) == plainLook(table.tiles(stone3)[0], 1));
    }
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
    CHECK_FALSE(kr::render::terrainLookFits(saved, terrain.view()));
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

TEST_CASE("A field set in the world marks its tile, and its look is the stage's tile (KaM Remake SetField)",
          "[render][terrain][field]") {
    kr::data::FieldStages stages;
    stages.corn = {{.tile = 62, .keepObject = true}, {.tile = 61, .keepObject = true, .fromAge = 1}};
    kr::sim::World world(Terrain(6, 5), 7, {}, {}, {}, {}, {}, stages);
    REQUIRE(world.insertMissionField({2, 3}, kr::sim::FieldKind::Corn, 0));
    world.tick();
    const kr::sim::TerrainDirty& dirty = world.lastTerrainDirty();
    CHECK(kr::sim::hasAny(dirty.mask, kr::sim::TerrainDirtyMask::Field));
    CHECK(dirty.rect == kr::sim::VertexRect{2, 3, 3, 4}); // the tile's top-left vertex

    const TerrainStyle style = testStyle();
    const kr::sim::TerrainView view = world.terrainView();
    std::vector<TileLook> looks(30);
    const kr::render::TileRect all{0, 0, 6, 5};
    kr::render::computeTileLooks(view, style, {}, 5, all, looks);
    const auto grounds = kr::render::fieldGrounds(world.fields(), world.fieldStages());
    REQUIRE(grounds == std::vector<kr::render::FieldGround>{{.tile = 3 * 6 + 2, .baseTile = 62}});
    kr::render::applyFieldGrounds(view, grounds, all, looks);
    const TileLook& field = looks[3 * 6 + 2];
    CHECK(field.baseTile == 62);
    CHECK(field.rotation == 0);
    CHECK(field.layers == decltype(TileLook::layers){});
    CHECK(looks[3 * 6 + 1] == computedTileLook(view, style, 1, 3, 5));
}
