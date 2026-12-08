#include <kr/core/archive.hpp>
#include <kr/core/binary_stream.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

using kr::core::ReadError;
using kr::sim::BuildState;
using kr::sim::EntityId;
using kr::sim::House;
using kr::sim::TileLock;
using kr::sim::World;

namespace {

    constexpr std::uint64_t kSeed = 3;

    // Storehouse plan: position (x, y) covers x-2..x, y-2..y.
    kr::data::HouseTypeTable houseTypes() {
        kr::data::HouseTypeTable table;
        kr::data::HousePlan plan{};
        for (std::size_t row = 1; row < 4; ++row) {
            for (std::size_t column = 0; column < 3; ++column) {
                plan[row][column] = kr::data::HousePlanTile::House;
            }
        }
        plan[3][1] = kr::data::HousePlanTile::Entrance;
        table.types.push_back(
            {.id = 0, .key = "store", .scriptId = 11, .plan = plan, .mine = kr::data::MineKind::None});
        return table;
    }

    kr::sim::UnitDefinitions unitDefinitions() {
        kr::sim::UnitDefinitions definitions;
        kr::data::UnitTypeDefinition type;
        type.id = 0;
        type.key = "type_0";
        definitions.types.types.push_back(type);
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.types.rules.decayPeriod = 10;
        definitions.stats.resize(1);
        definitions.stepTicks = {{10, 14, 7, 9}};
        definitions.pathCost = {.straight = 10, .diagonal = 14, .unit = 15, .locked = 200, .offRoad = 25};
        definitions.walk.closestTileDepth = 256;
        definitions.group = {.orderDoneEvery = 7,
                             .fightCheckEvery = 5,
                             .pushbackPerMember100 = 250,
                             .pushbackExponent100 = 107,
                             .turnStay = 50,
                             .exactAssignmentMax = 25,
                             .greedySwapPasses = 4};
        return definitions;
    }

    kr::sim::PassabilityRules passabilityRules() {
        const auto kinds =
            kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
        REQUIRE(kinds.ok());
        const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        return {kinds.table, objects};
    }

    kr::sim::TreeRules treeRules() {
        const std::array<kr::data::TreeSpecies, 2> species{
            {{88, 89, 90, 90, 91, 37}, {97, 98, 99, 100, 101, 41}}};
        std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        return {species, {.age1 = 1, .age2 = 12, .age3 = 25, .full = 40}, {}, objects};
    }

    World makeWorld(kr::sim::Terrain terrain = kr::sim::Terrain(16, 16)) {
        return World(std::move(terrain), kSeed, houseTypes(), unitDefinitions(), passabilityRules(),
                     treeRules());
    }

    std::uint64_t stateHash(const World& world) {
        kr::core::StateHasher hasher;
        world.hashState(hasher);
        return hasher.value();
    }

    std::vector<std::byte> houseRecord(const House& house) {
        kr::core::BinaryWriter writer;
        kr::core::SaveArchive archive(writer);
        House::visit(archive, house);
        return writer.takeBuffer();
    }

    std::vector<std::byte> handStatsRecord(const kr::sim::HandStats& stats) {
        kr::core::BinaryWriter writer;
        kr::core::SaveArchive archive(writer);
        kr::sim::HandStats::visit(archive, stats);
        return writer.takeBuffer();
    }

    std::vector<std::byte> lockBytes(const World& world) {
        std::vector<std::byte> bytes;
        for (const std::uint8_t lock : world.terrain().locks()) {
            bytes.push_back(std::byte{lock});
        }
        return bytes;
    }

    void replaceOnce(std::vector<std::byte>& bytes, const std::vector<std::byte>& from,
                     const std::vector<std::byte>& to) {
        REQUIRE(from.size() == to.size());
        const auto found = std::ranges::search(bytes, from);
        REQUIRE(found.begin() != bytes.end());
        REQUIRE(std::ranges::search(found.end(), bytes.end(), from.begin(), from.end()).empty());
        std::ranges::copy(to, found.begin());
    }

    ReadError load(const std::vector<std::byte>& bytes) {
        World target = makeWorld();
        return kr::sim::loadWorld(bytes, target);
    }

}

// destroyHouse frees the plan's locks at once, so a Dying house owns none; a House lock left on one of its
// tiles belongs to no house and must not load (the B-026 skip in the lock check stays strict).
TEST_CASE("A Dying house with a stray House lock on a plan tile does not load", "[sim][save]") {
    World world = makeWorld();
    const EntityId<House> house = world.insertBuiltHouse(0, 0, 14, 14); // plan tiles x 12..14, y 12..14
    REQUIRE_FALSE(house.empty());
    world.tick();
    world.destroyHouse(house, 0);
    const std::vector<std::byte> dying = kr::sim::saveWorld(world);
    CHECK(load(dying) == ReadError::None);

    // Where the lock array sits in a save: the first byte that differs when tile (3, 3) holds a lock.
    kr::sim::Terrain marked(16, 16);
    marked.setTileLock(3, 3, TileLock::House);
    const std::vector<std::byte> plain = kr::sim::saveWorld(makeWorld());
    const std::vector<std::byte> withLock = kr::sim::saveWorld(makeWorld(marked));
    REQUIRE(plain.size() == withLock.size());
    const auto differs = std::ranges::mismatch(plain, withLock);
    REQUIRE(differs.in1 != plain.end());
    const auto locksAt =
        static_cast<std::size_t>(differs.in1 - plain.begin()) - world.terrain().tileIndex(3, 3);
    REQUIRE(std::ranges::all_of(lockBytes(world), [](std::byte lock) { return lock == std::byte{0}; }));

    std::vector<std::byte> bytes = dying;
    REQUIRE(bytes.size() > locksAt + world.terrain().tileIndex(13, 13));
    std::byte& tile = bytes[locksAt + world.terrain().tileIndex(13, 13)];
    REQUIRE(tile == std::byte{0});
    tile = std::byte{static_cast<std::uint8_t>(TileLock::House)};
    CHECK(load(bytes) == ReadError::InvalidValue);
}

// The B-026 case for a site: a Fenced or Wood site destroyed outside tick() is Dying until the sweep and its
// save loads and ticks the same as the original.
TEST_CASE("A Fenced or Wood site saved between destroyHouse and the sweep loads and ticks the same",
          "[sim][save]") {
    for (const BuildState state : {BuildState::Fenced, BuildState::Wood}) {
        CAPTURE(state);
        World built = makeWorld();
        const EntityId<House> id = built.insertBuiltHouse(0, 0, 14, 14);
        REQUIRE_FALSE(id.empty());
        const House done = *built.houses().get(id);
        const std::vector<std::byte> doneLocks = lockBytes(built);

        House changed = done;
        changed.buildState = state;
        changed.progress = 0;
        std::vector<std::byte> locks = doneLocks;
        for (std::int32_t y = 12; y <= 14; ++y) {
            for (std::int32_t x = 12; x <= 14; ++x) {
                locks[built.terrain().tileIndex(x, y)] = std::byte{static_cast<std::uint8_t>(
                    state == BuildState::Fenced ? TileLock::Fenced : TileLock::Digged)};
            }
        }
        std::vector<std::byte> bytes = kr::sim::saveWorld(built);
        replaceOnce(bytes, houseRecord(done), houseRecord(changed));
        replaceOnce(bytes, doneLocks, locks);
        const kr::sim::HandStats stats = built.handStats(done.owner);
        kr::sim::HandStats siteStats = stats;
        siteStats.houses[done.type] = {.quantity = 0, .wip = 1, .open = 0};
        replaceOnce(bytes, handStatsRecord(stats), handStatsRecord(siteStats));

        World site = makeWorld();
        REQUIRE(kr::sim::loadWorld(bytes, site) == ReadError::None);
        REQUIRE(site.houses().get(id)->buildState == state);
        site.destroyHouse(id, 0); // outside tick(): the site stays Dying until the next sweep

        World loaded = makeWorld();
        REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(site), loaded) == ReadError::None);
        CHECK(stateHash(loaded) == stateHash(site));
        loaded.tick();
        site.tick();
        CHECK(stateHash(loaded) == stateHash(site));
    }
}
