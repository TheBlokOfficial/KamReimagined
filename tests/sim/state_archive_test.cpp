#include "archive_helpers.hpp"

#include <kr/sim/terrain_generator.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <vector>

using kr::core::BinaryWriter;
using kr::core::ReadError;
using kr::sim::generateTerrain;
using kr::sim::SetVertexHeight;
using kr::sim::Terrain;
using kr::sim::TerrainDirty;
using kr::sim::TerrainDirtyMask;
using kr::sim::TileOverlay;
using kr::sim::World;
using kr::sim::test::hashOfState;
using kr::sim::test::loadState;
using kr::sim::test::saveState;

namespace {

    constexpr std::uint64_t kSeed = 1; // a fixed match seed
    constexpr std::uint8_t kGoldExhausted =
        kr::sim::encodeDeposit({kr::data::DepositResource::Gold, 0, true});

    Terrain sampleTerrain() {
        Terrain terrain = generateTerrain({.width = 12, .height = 9, .seed = 3});
        terrain.setTileObject(4, 5, 17);
        terrain.setTileOverlay(2, 2, TileOverlay::Road);
        terrain.setTileBase(3, 1, kr::sim::kTileBaseSet | kr::sim::kTileBaseLayered | 0x05U);
        terrain.setMineSite(5, 2, kr::sim::kMineSiteMask);
        terrain.setDeposit(6, 3, kGoldExhausted);
        terrain.setVertexGround(7, 4, kr::sim::TerrainKind::Snow);
        terrain.setVertexTarget(7, 4, static_cast<std::uint8_t>(terrain.heightAt(7, 4) ^ 1U));
        return terrain;
    }

    World sampleWorld() {
        World world(sampleTerrain(), kSeed);
        world.enqueue(SetVertexHeight{.x = 1, .y = 1, .height = 200});
        world.tick();
        world.tick();
        return world;
    }

    // A hand-written 1x1 terrain stream (2x2 vertices).
    std::vector<std::byte> rawTerrain(std::int32_t width, std::uint8_t kind, std::uint8_t overlay,
                                      std::uint8_t lock = 0, std::uint8_t tileBase = 0, std::uint8_t ore = 0,
                                      std::uint8_t deposit = 0, std::uint8_t ground = 1) {
        BinaryWriter writer;
        writer.writeMarker("terrain");
        writer.writeI32(width);
        writer.writeI32(1);
        const std::vector<std::byte> vertexBytes(4, std::byte{0});
        const std::vector<std::byte> kinds{std::byte{1}, std::byte{kind}, std::byte{1}, std::byte{1}};
        writer.writeBytes(vertexBytes);
        writer.writeBytes(kinds);
        const std::vector<std::byte> grounds{std::byte{1}, std::byte{ground}, std::byte{1}, std::byte{1}};
        writer.writeBytes(grounds);
        writer.writeBytes(vertexBytes); // target
        writer.writeBytes(std::vector<std::byte>{std::byte{255}});
        writer.writeBytes(std::vector<std::byte>{std::byte{overlay}});
        writer.writeBytes(std::vector<std::byte>{std::byte{255}}); // road owner: none
        writer.writeBytes(std::vector<std::byte>{std::byte{lock}});
        writer.writeBytes(std::vector<std::byte>{std::byte{tileBase}});
        writer.writeBytes(std::vector<std::byte>{std::byte{ore}});
        writer.writeBytes(std::vector<std::byte>{std::byte{deposit}});
        return writer.takeBuffer();
    }

}

TEST_CASE("Terrain save, load and save give the same bytes and hash", "[sim][terrain][archive]") {
    const Terrain original = sampleTerrain();
    const auto bytes = saveState(original);

    Terrain loaded(1, 1);
    REQUIRE(loadState(bytes, loaded) == ReadError::None);
    CHECK(saveState(loaded) == bytes);
    CHECK(hashOfState(loaded) == hashOfState(original));
    CHECK(loaded.width() == 12);
    CHECK(loaded.height() == 9);
    CHECK(loaded.objectAt(4, 5) == 17);
    CHECK(loaded.overlayAt(2, 2) == TileOverlay::Road);
    CHECK(loaded.tileBaseAt(3, 1) == (kr::sim::kTileBaseSet | kr::sim::kTileBaseLayered | 0x05U));
    CHECK(loaded.tileBaseAt(0, 0) == kr::sim::kTileBaseNone);
    CHECK(loaded.mineSiteAt(5, 2) == kr::sim::kMineSiteMask);
    CHECK(loaded.mineSiteAt(0, 0) == 0);
    CHECK(loaded.depositAt(6, 3) == kGoldExhausted);
    CHECK(loaded.depositAt(0, 0) == kr::sim::kDepositNone);
    CHECK(loaded.groundAt(7, 4) == kr::sim::TerrainKind::Snow);
    CHECK(loaded.targetAt(7, 4) == original.targetAt(7, 4));

    Terrain otherGround = sampleTerrain();
    otherGround.setVertexGround(7, 4, kr::sim::TerrainKind::Dirt);
    CHECK(hashOfState(otherGround) != hashOfState(original));
    Terrain otherTarget = sampleTerrain();
    otherTarget.setVertexTarget(7, 4, original.heightAt(7, 4));
    CHECK(hashOfState(otherTarget) != hashOfState(original));
    Terrain withoutBase = sampleTerrain();
    withoutBase.setTileBase(3, 1, kr::sim::kTileBaseNone);
    CHECK(hashOfState(withoutBase) != hashOfState(original));
    Terrain withoutGold = sampleTerrain();
    withoutGold.setMineSite(5, 2, kr::sim::kMineSiteIron);
    CHECK(hashOfState(withoutGold) != hashOfState(original));
    Terrain otherDeposit = sampleTerrain();
    otherDeposit.setDeposit(6, 3, kr::sim::encodeDeposit({kr::data::DepositResource::Gold, 1, false}));
    CHECK(hashOfState(otherDeposit) != hashOfState(original));
}

TEST_CASE("Terrain hashState is the HashArchive visit", "[sim][terrain][archive]") {
    const Terrain terrain = sampleTerrain();
    kr::core::StateHasher hasher;
    terrain.hashState(hasher);
    CHECK(hasher.value() == hashOfState(terrain));
}

TEST_CASE("Terrain load rejects invalid content and keeps the terrain unchanged", "[sim][terrain][archive]") {
    Terrain terrain(3, 2);
    terrain.setVertexHeight(1, 1, 50);
    const auto before = saveState(terrain);

    CHECK(loadState(rawTerrain(1, 1, 0), terrain) == ReadError::None); // baseline: the raw format is valid
    REQUIRE(loadState(before, terrain) == ReadError::None);

    CHECK(loadState(rawTerrain(0, 1, 0), terrain) == ReadError::InvalidValue);
    CHECK(loadState(rawTerrain(Terrain::kMaxEdge + 1, 1, 0), terrain) == ReadError::InvalidValue);
    CHECK(loadState(rawTerrain(1, 30, 0), terrain) == ReadError::InvalidValue);         // unknown kind
    CHECK(loadState(rawTerrain(1, 1, 6), terrain) == ReadError::None);                  // WineSoil overlay
    CHECK(loadState(rawTerrain(1, 1, 7), terrain) == ReadError::InvalidValue);          // unknown overlay
    CHECK(loadState(rawTerrain(1, 1, 0, 1), terrain) == ReadError::None);               // House lock
    CHECK(loadState(rawTerrain(1, 1, 0, 5), terrain) == ReadError::None);               // FieldWork lock
    CHECK(loadState(rawTerrain(1, 1, 0, 6), terrain) == ReadError::InvalidValue);       // unknown lock
    CHECK(loadState(rawTerrain(1, 1, 0, 0, 0xDF), terrain) == ReadError::None);         // layered, all flags
    CHECK(loadState(rawTerrain(1, 1, 0, 0, 0x01), terrain) == ReadError::InvalidValue); // flags without Set
    CHECK(loadState(rawTerrain(1, 1, 0, 0, 0xA0), terrain) == ReadError::InvalidValue); // unused bit
    CHECK(loadState(rawTerrain(1, 1, 0, 0, 0, 3), terrain) == ReadError::None);         // iron and gold
    CHECK(loadState(rawTerrain(1, 1, 0, 0, 0, 4), terrain) == ReadError::InvalidValue); // unknown ore bit
    CHECK(loadState(rawTerrain(1, 1, 0, 0, 0, 0, kGoldExhausted), terrain) == ReadError::None);
    CHECK(loadState(rawTerrain(1, 1, 0, 0, 0, 0, 0x1D), terrain) == ReadError::None);          // gold stage 5
    CHECK(loadState(rawTerrain(1, 1, 0, 0, 0, 0, 0x28), terrain) == ReadError::InvalidValue);  // spent coal
    CHECK(loadState(rawTerrain(1, 1, 0, 0, 0, 0, 0x06), terrain) == ReadError::InvalidValue);  // stage 6
    CHECK(loadState(rawTerrain(1, 1, 0, 0, 0, 0, 0x18), terrain) == ReadError::InvalidValue);  // stage 0
    CHECK(loadState(rawTerrain(1, 1, 0, 0, 0, 0, 0x41), terrain) == ReadError::InvalidValue);  // unused bit
    CHECK(loadState(rawTerrain(1, 1, 0, 0, 0, 0, 0, 30), terrain) == ReadError::InvalidValue); // ground
    REQUIRE(loadState(before, terrain) == ReadError::None);
    CHECK(loadState(rawTerrain(2, 1, 0), terrain) == ReadError::InvalidValue); // arrays too short for 2x1

    auto truncated = saveState(terrain);
    truncated.pop_back();
    CHECK(loadState(truncated, terrain) == ReadError::Underflow);

    CHECK(saveState(terrain) == before);
}

TEST_CASE("World save, load and save give the same bytes and hash", "[sim][world][archive]") {
    const World original = sampleWorld();
    const auto bytes = saveState(original);

    World loaded(Terrain(1, 1), kSeed);
    REQUIRE(loadState(bytes, loaded) == ReadError::None);
    CHECK(saveState(loaded) == bytes);
    CHECK(hashOfState(loaded) == hashOfState(original));
    CHECK(loaded.tickCount() == 2);
    CHECK(loaded.terrain().heightAt(1, 1) == 200);
    // Consumers rebuild everything through the normal dirty path.
    CHECK(
        loaded.lastTerrainDirty() ==
        TerrainDirty{.rect = {0, 0, 13, 10},
                     .mask = TerrainDirtyMask::Height | TerrainDirtyMask::Kind | TerrainDirtyMask::Overlay});

    kr::core::StateHasher hasher;
    original.hashState(hasher);
    CHECK(hasher.value() == hashOfState(original));
}

TEST_CASE("World load rejects a wrong marker or a truncated stream", "[sim][world][archive]") {
    World world(Terrain(2, 2), kSeed);
    world.tick();
    const auto before = saveState(world);

    auto badMarker = saveState(sampleWorld());
    badMarker[4] = std::byte{'W'}; // first letter of "world", after the u32 length
    CHECK(loadState(badMarker, world) == ReadError::MarkerMismatch);

    auto truncated = saveState(sampleWorld());
    truncated.resize(truncated.size() / 2);
    CHECK(loadState(truncated, world) == ReadError::Underflow);

    CHECK(saveState(world) == before);
    CHECK(world.tickCount() == 1);
}
