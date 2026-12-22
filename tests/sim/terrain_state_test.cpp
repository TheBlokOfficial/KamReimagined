#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/sim/terrain_state.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

using kr::sim::Passability;
using kr::sim::PassabilityCache;
using kr::sim::Terrain;
using kr::sim::TerrainDirty;
using kr::sim::TerrainDirtyMask;
using kr::sim::TerrainKind;
using kr::sim::TerrainState;
using kr::sim::TileLock;
using kr::sim::TileOverlay;
using kr::sim::TilePos;
using kr::sim::TileRect;
using kr::sim::World;

namespace {

    constexpr std::int32_t kEdge = 16;
    constexpr std::uint8_t kBlocker = 1;         // allBlocked
    constexpr std::uint8_t kDiagonalBlocker = 2; // diagonalBlocked
    constexpr std::uint8_t kDecoration = 3;      // blocks nothing

    const kr::sim::PassabilityRules& rules() {
        static const kr::sim::PassabilityRules value = [] {
            const auto kinds =
                kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
            REQUIRE(kinds.ok());
            std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
            objects[kBlocker].allBlocked = true;
            objects[kDiagonalBlocker].diagonalBlocked = true;
            return kr::sim::PassabilityRules(kinds.table, objects);
        }();
        return value;
    }

    TerrainState makeState() {
        TerrainState state(Terrain(kEdge, kEdge), rules());
        state.rebuild({});
        return state;
    }

    TerrainDirty dirtyAt(std::int32_t x, std::int32_t y, TerrainDirtyMask mask) {
        return {.rect = {x, y, x + 1, y + 1}, .mask = mask};
    }

    void requireFreshCache(const TerrainState& state, const std::vector<std::uint32_t>& crops) {
        PassabilityCache fresh;
        fresh.rebuild(state.terrain(), state.rules(), kr::sim::HeightScale::Terrain, crops);
        const PassabilityCache& cache = state.passability();
        for (std::size_t p = 0; p < kr::sim::kPassabilityCount; ++p) {
            const auto passability = static_cast<Passability>(p);
            REQUIRE(cache.areaCount(passability) == fresh.areaCount(passability));
        }
        for (std::int32_t y = 0; y < kEdge; ++y) {
            for (std::int32_t x = 0; x < kEdge; ++x) {
                CAPTURE(x, y);
                REQUIRE(cache.flagsAt(x, y) == fresh.flagsAt(x, y));
                for (std::size_t p = 0; p < kr::sim::kPassabilityCount; ++p) {
                    const auto passability = static_cast<Passability>(p);
                    REQUIRE(cache.walkConnectAt(x, y, passability) == fresh.walkConnectAt(x, y, passability));
                }
                for (const std::int32_t dx : {-1, 1}) {
                    if (x + dx < 0 || x + dx >= kEdge || y + 1 >= kEdge) {
                        continue;
                    }
                    const TilePos from{.x = x, .y = y};
                    const TilePos to{.x = x + dx, .y = y + 1};
                    REQUIRE(cache.canStepDiagonal(from, to) == fresh.canStepDiagonal(from, to));
                }
            }
        }
    }
}

TEST_CASE("Each terrain mutator stores its value and marks its rect", "[sim][terrain]") {
    TerrainState state = makeState();

    const auto checkPending = [&state](auto write, TerrainDirty expected) {
        REQUIRE(write());
        CHECK(state.pending() == expected);
        CHECK(state.report().empty());
        REQUIRE(state.settle());
        state.publishReport();
        CHECK_FALSE(write());
        CHECK(state.pending().empty());
        CHECK(state.report().empty());
    };
    const auto checkReport = [&state](auto write, TerrainDirty expected) {
        REQUIRE(write());
        CHECK(state.report() == expected);
        CHECK(state.pending().empty());
        state.publishReport();
        CHECK_FALSE(write());
        CHECK(state.pending().empty());
        CHECK(state.report().empty());
    };

    checkPending([&] { return state.setHeight(kEdge, kEdge, 7); },
                 dirtyAt(kEdge, kEdge, TerrainDirtyMask::Height));
    CHECK(state.terrain().heightAt(kEdge, kEdge) == 7);
    checkPending([&] { return state.setKind(2, 3, TerrainKind::Water); },
                 dirtyAt(2, 3, TerrainDirtyMask::Kind));
    CHECK(state.terrain().kindAt(2, 3) == TerrainKind::Water);
    checkPending([&] { return state.setOverlay(4, 5, TileOverlay::Road); },
                 dirtyAt(4, 5, TerrainDirtyMask::Overlay));
    CHECK(state.terrain().overlayAt(4, 5) == TileOverlay::Road);
    const std::uint8_t deposit = kr::sim::encodeDeposit({kr::data::DepositResource::Coal, 2, false});
    checkPending([&] { return state.setDeposit(6, 7, deposit); }, dirtyAt(6, 7, TerrainDirtyMask::Deposit));
    CHECK(state.terrain().depositAt(6, 7) == deposit);
    checkPending([&] { return state.setTreeObject(8, 9, kBlocker); },
                 dirtyAt(8, 9, TerrainDirtyMask::Object));
    CHECK(state.terrain().objectAt(8, 9) == kBlocker);

    checkReport([&] { return state.setObject(1, 1, kBlocker); }, dirtyAt(1, 1, TerrainDirtyMask::Object));
    CHECK(state.terrain().objectAt(1, 1) == kBlocker);
    checkReport([&] { return state.setLock(2, 2, TileLock::House); }, dirtyAt(2, 2, TerrainDirtyMask::Lock));
    CHECK(state.terrain().lockAt(2, 2) == TileLock::House);
    checkReport([&] { return state.setTileBase(3, 3, kr::sim::kTileBaseSet); },
                dirtyAt(3, 3, TerrainDirtyMask::Lock));
    CHECK(state.terrain().tileBaseAt(3, 3) == kr::sim::kTileBaseSet);
    checkReport([&] { return state.setMineSite(4, 4, kr::sim::kMineSiteGold); },
                dirtyAt(4, 4, TerrainDirtyMask::Lock));
    CHECK(state.terrain().mineSiteAt(4, 4) == kr::sim::kMineSiteGold);

    for (int i = 0; i < 2; ++i) {
        state.markField(5, 6);
        CHECK(state.pending() == dirtyAt(5, 6, TerrainDirtyMask::Field));
        REQUIRE(state.settle());
        state.publishReport();
    }

    // Both objects block nothing, so the passability cannot differ.
    CHECK(state.setTreeObject(10, 10, kDecoration));
    CHECK(state.terrain().objectAt(10, 10) == kDecoration);
    CHECK(state.pending().empty());
    CHECK(state.report().empty());
}

TEST_CASE("Settling and publishing move the terrain dirty rects", "[sim][terrain]") {
    TerrainState state = makeState();
    CHECK_FALSE(state.settle());

    state.setOverlay(2, 2, TileOverlay::Road);
    state.setLock(8, 8, TileLock::Fenced);
    const TerrainDirty pending = dirtyAt(2, 2, TerrainDirtyMask::Overlay);
    const TerrainDirty report = dirtyAt(8, 8, TerrainDirtyMask::Lock);
    state.settleNow(TileRect{0, 0, kEdge, kEdge});
    CHECK(state.pending() == pending);
    CHECK(state.report() == report);

    REQUIRE(state.settle());
    const TerrainDirty both{.rect = {2, 2, 9, 9}, .mask = TerrainDirtyMask::Overlay | TerrainDirtyMask::Lock};
    CHECK(state.pending().empty());
    CHECK(state.report() == both);
    CHECK(state.reported().empty());

    state.publishReport();
    CHECK(state.report().empty());
    CHECK(state.reported() == both);

    state.setObject(1, 1, kBlocker);
    state.publishAll();
    CHECK(state.reported() == TerrainDirty{.rect = {0, 0, kEdge + 1, kEdge + 1},
                                           .mask = TerrainDirtyMask::Height | TerrainDirtyMask::Kind |
                                                   TerrainDirtyMask::Overlay});
    CHECK(state.report() == dirtyAt(1, 1, TerrainDirtyMask::Object));

    CHECK(state.commit() == dirtyAt(1, 1, TerrainDirtyMask::Object));
    CHECK(state.reported() == dirtyAt(1, 1, TerrainDirtyMask::Object));
    CHECK(state.report().empty());
    CHECK(state.terrain().tileWrites().empty());
    CHECK(state.terrain().vertexWrites().empty());
}

TEST_CASE("Settled terrain writes leave the passability of a full rebuild", "[sim][terrain]") {
    TerrainState state = makeState();
    std::vector<std::uint32_t> crops;
    std::mt19937 rng(20261221);
    const auto below = [&rng](std::uint32_t limit) { return static_cast<std::int32_t>(rng() % limit); };

    // An edge vertex first, then writes of every kind.
    state.setKind(kEdge, kEdge, TerrainKind::Water);
    state.setHeight(0, kEdge, 200);
    for (int i = 0; i < 600; ++i) {
        const std::int32_t x = below(kEdge);
        const std::int32_t y = below(kEdge);
        const std::int32_t vx = below(kEdge + 1);
        const std::int32_t vy = below(kEdge + 1);
        const TileRect tile{x, y, x + 1, y + 1};
        const std::array<std::uint8_t, 4> objects{Terrain::kNoObject, kBlocker, kDiagonalBlocker,
                                                  kDecoration};
        const std::uint8_t object = objects[static_cast<std::size_t>(below(4))];
        switch (below(10)) {
        case 0:
            state.setHeight(vx, vy, static_cast<std::uint8_t>(below(80)));
            break;
        case 1:
            state.setKind(vx, vy, below(3) == 0 ? TerrainKind::Water : TerrainKind::Grass);
            break;
        case 2:
            state.setOverlay(x, y, static_cast<TileOverlay>(below(kr::sim::kTileOverlayMax + 1)));
            break;
        case 3:
            state.setDeposit(x, y,
                             kr::sim::encodeDeposit({kr::data::DepositResource::Stone,
                                                     static_cast<std::uint8_t>(1 + below(5)), false}));
            break;
        case 4:
            state.setTreeObject(x, y, object);
            break;
        case 5:
            state.setObject(x, y, object);
            state.settleNow(tile);
            break;
        case 6:
            state.setLock(x, y, static_cast<TileLock>(below(kr::sim::kTileLockMax + 1)));
            state.settleNow(tile);
            break;
        case 7:
            state.setTileBase(x, y, below(2) == 0 ? kr::sim::kTileBaseNone : kr::sim::kTileBaseSet);
            state.settleNow(tile);
            break;
        case 8:
            state.setMineSite(x, y, static_cast<std::uint8_t>(below(4)));
            break;
        default: {
            const auto index = static_cast<std::uint32_t>(y * kEdge + x);
            if (std::erase(crops, index) == 0) {
                crops.push_back(index);
                state.setCropField(index, true);
            } else {
                state.setCropField(index, false);
            }
            state.markField(x, y);
            break;
        }
        }
        if (i % 7 == 0) {
            state.settle();
        }
    }
    state.settle();
    requireFreshCache(state, crops);
}

TEST_CASE("Settling one tile at once keeps a deferred write pending", "[sim][terrain]") {
    TerrainState state = makeState();
    state.setTreeObject(2, 2, kBlocker);
    state.setObject(12, 12, kBlocker);
    state.settleNow(TileRect{12, 12, 13, 13});

    CHECK(state.pending() == dirtyAt(2, 2, TerrainDirtyMask::Object));
    REQUIRE(state.settle());
    requireFreshCache(state, {});
}

TEST_CASE("Tree growth and felling report the tree's tile as an object change", "[sim][terrain][trees]") {
    // A sapling that blocks nothing grows into a blocking stage, and a full tree that blocks diagonals falls
    // to a stump that blocks nothing.
    constexpr std::uint8_t kStump = 4;
    const std::array<kr::data::TreeSpecies, 1> species{
        {{kDecoration, kBlocker, kBlocker, kDiagonalBlocker, 5, kStump}}};
    const std::array<kr::data::MapElement, kr::data::kMapElementCount> elements{};
    const kr::sim::TreeRules trees(species, {.age1 = 1, .age2 = 2, .age3 = 3, .full = 4}, {}, elements, {});
    Terrain terrain(kEdge, kEdge);
    terrain.setTileObject(1, 0, kDecoration); // tile 1 takes its first growth step in tick 1
    terrain.setTileObject(8, 8, kDiagonalBlocker);
    World world(std::move(terrain), 1, {}, {}, rules(), trees);

    world.tick();
    REQUIRE(world.terrain().objectAt(1, 0) == kBlocker);
    CHECK(world.lastTerrainDirty() == dirtyAt(1, 0, TerrainDirtyMask::Object));

    REQUIRE(world.fellTree({8, 8}));
    world.tick();
    REQUIRE(world.terrain().objectAt(8, 8) == kStump);
    CHECK(world.lastTerrainDirty() == dirtyAt(8, 8, TerrainDirtyMask::Object));
}

TEST_CASE("Lock marks stay out of the pending terrain changes", "[sim][terrain]") {
    TerrainState state = makeState();
    state.setLock(3, 3, TileLock::Fenced);
    state.setTileBase(4, 4, kr::sim::kTileBaseSet);
    state.setMineSite(5, 5, kr::sim::kMineSiteIron);

    CHECK(state.report() == TerrainDirty{.rect = {3, 3, 6, 6}, .mask = TerrainDirtyMask::Lock});
    CHECK(state.pending().empty());
    CHECK_FALSE(state.settle());

    state.setOverlay(8, 8, TileOverlay::Road);
    state.setLock(3, 3, TileLock::House);
    CHECK(state.pending() == dirtyAt(8, 8, TerrainDirtyMask::Overlay));
}

TEST_CASE("Committing terrain edits keeps the journals empty and reports the batch", "[sim][terrain]") {
    World world(Terrain(kEdge, kEdge), 1, {}, {}, rules());

    for (int i = 0; i < 10'000; ++i) {
        world.terrainState().setHeight(i % (kEdge + 1), 2, static_cast<std::uint8_t>(i % 50));
        if (i % 1000 == 999) {
            world.commitTerrainEdits();
            CHECK(world.terrain().tileWrites().empty());
            CHECK(world.terrain().vertexWrites().empty());
        }
    }

    world.terrainState().setOverlay(3, 4, TileOverlay::Road);
    world.terrainState().setLock(5, 6, TileLock::Fenced);
    const TerrainDirty batch{.rect = {3, 4, 6, 7},
                             .mask = TerrainDirtyMask::Overlay | TerrainDirtyMask::Lock};
    CHECK(world.commitTerrainEdits() == batch);
    CHECK(world.lastTerrainDirty() == batch);
    CHECK(world.terrain().tileWrites().empty());
    CHECK(world.terrain().vertexWrites().empty());
}
