// The start snapshot of a network match: the world the host assembles, packed and loaded again, must run
// exactly like the assembled one, and a snapshot that does not fit the receiver is refused.
#include "scenario_support.hpp"
#include "test_logger.hpp"

#include <kr/content/match_assembly.hpp>
#include <kr/content/start_snapshot.hpp>
#include <kr/data/deflate.hpp>
#include <kr/sim/command.hpp>
#include <kr/sim/plan_kind.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace {

    namespace fs = std::filesystem;
    using kr::content::StartSnapshot;
    using kr::content::StartSnapshotStatus;
    using kr::content::testing::scenarioData;
    using kr::content::testing::stateHash;
    using kr::sim::TilePos;

    constexpr std::uint64_t kSeed = 20240229; // the seed of mission_determinism_test.cpp
    constexpr std::uint64_t kFingerprint = 0x0123'4567'89AB'CDEFU;
    constexpr std::uint32_t kMapHash = 0x5EED'F00DU;
    constexpr std::uint32_t kTicks = 60;
    constexpr std::uint8_t kSchoolType = 13; // houses.json ids
    constexpr std::uint8_t kWoodcutterType = 9;

    struct ScheduledCommand {
        std::uint32_t tick = 0;
        std::uint8_t hand = 0;
        kr::sim::Command command;
    };

    kr::content::MatchSetup assemble(const kr::content::MatchRequest& request) {
        const auto* data = scenarioData();
        REQUIRE(data != nullptr);
        auto assembled =
            kr::content::assembleMatch(request, data->sim, data->import, kr::content::testing::testLogger());
        INFO(assembled.error);
        REQUIRE(assembled.ok());
        return std::move(*assembled.setup);
    }

    // Across the Desert as a lobby start: Human slots on locations 0 to 2, location 3 Open, no computer hand
    // (the snapshot carries no AI controllers; those stay with the host's assembly).
    kr::content::MatchSetup assembleLobbyMatch() {
        using kr::content::SlotKind;
        kr::content::MatchRequest request;
        request.mapPath = fs::path(std::getenv("KR_KAM_REMAKE_DIR")) / "MapsMP" / "Across the Desert" /
                          "Across the Desert.map";
        request.seed = kSeed;
        request.slots = {{.kind = SlotKind::Human, .location = 0, .team = 1},
                         {.kind = SlotKind::Human, .location = 1, .team = 2},
                         {.kind = SlotKind::Human, .location = 2, .team = 1},
                         {.kind = SlotKind::Open, .location = 3, .team = 0}};
        return assemble(request);
    }

    // Plans next to each hand's first house and a walk of every group, from the initial world only, so both
    // worlds get the same script. Placements are where a loaded world's rebuilt caches could disagree with
    // the assembled world's; a refused plan changes nothing, which is as deterministic as a placed one.
    std::vector<ScheduledCommand> makeScript(const kr::sim::World& world) {
        std::vector<ScheduledCommand> script;
        std::vector<bool> anchored(kr::content::kMaxPlayers, false);
        world.houses().forEach([&](auto, const kr::sim::House& house) {
            const std::size_t owner = house.owner;
            if (owner >= anchored.size() || anchored[owner]) {
                return;
            }
            anchored[owner] = true;
            const TilePos door{house.x, house.y + 1};
            script.push_back(
                {2, house.owner, kr::sim::PlaceHousePlan{kSchoolType, house.x + 6, house.y + 3}});
            script.push_back(
                {3, house.owner, kr::sim::PlaceHousePlan{kWoodcutterType, house.x - 5, house.y + 4}});
            for (std::int32_t dx = 0; dx <= 6; ++dx) {
                script.push_back(
                    {4, house.owner,
                     kr::sim::AddFieldPlan{kr::sim::PlanKind::Road, TilePos{door.x + dx, door.y}}});
            }
        });
        std::uint32_t orderTick = 5;
        world.groups().forEach([&](auto id, const kr::sim::Group& group) {
            if (group.members.empty()) {
                return;
            }
            const kr::sim::Unit& leader = *world.units().get(group.members.front());
            script.push_back(
                {orderTick, group.owner,
                 kr::sim::OrderGroupWalk{id, TilePos{leader.tile.x + 4, leader.tile.y}, std::nullopt}});
            orderTick += 3;
        });
        return script;
    }

    void issueDue(kr::sim::World& world, const std::vector<ScheduledCommand>& script) {
        for (const ScheduledCommand& item : script) {
            if (item.tick == world.tickCount()) {
                world.enqueue(item.hand, item.command);
            }
        }
    }

    // A generated world: the refusals do not depend on the map, and it assembles fast.
    kr::content::MatchSetup assembleGenerated() {
        kr::content::MatchRequest request;
        request.seed = kSeed;
        return assemble(request);
    }

    kr::content::LoadStartSnapshotResult load(const StartSnapshot& snapshot,
                                              std::optional<std::uint64_t> fingerprint = kFingerprint,
                                              std::optional<std::uint32_t> mapHash = kMapHash) {
        return kr::content::loadStartSnapshot(snapshot, scenarioData()->sim, fingerprint, mapHash);
    }

}

TEST_CASE("a loaded start snapshot runs like the assembled world, tick by tick",
          "[content][snapshot][lobby]") {
    if (scenarioData() == nullptr || std::getenv("KR_KAM_REMAKE_DIR") == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    kr::content::MatchSetup assembled = assembleLobbyMatch();
    const StartSnapshot snapshot =
        kr::content::packStartSnapshot(assembled, kFingerprint, "Across the Desert", kMapHash);
    CHECK(snapshot.stateHash == stateHash(assembled.world));
    CHECK(snapshot.mode == assembled.mode);
    CHECK(snapshot.playerColors == assembled.playerColors);
    CHECK(snapshot.startTiles[assembled.localHand] == assembled.startTile);
    CHECK(snapshot.mapKey == "Across the Desert");
    CHECK(kr::content::packStartSnapshot(assembled, kFingerprint, "Across the Desert", kMapHash).world ==
          snapshot.world);
    CHECK(snapshot.world.size() < kr::sim::saveWorld(assembled.world).size());

    auto loaded = load(snapshot);
    REQUIRE(loaded.ok());
    kr::sim::World& world = *loaded.world;
    CHECK(loaded.worldBytes == kr::sim::saveWorld(assembled.world));
    CHECK(world.tickCount() == 0);
    // The seed comes from the snapshot, not from the rules world it is loaded into.
    CHECK(world.seed() == assembled.world.seed());
    CHECK(stateHash(world) == stateHash(assembled.world));

    const std::vector<ScheduledCommand> script = makeScript(assembled.world);
    REQUIRE(script.size() >= 3 * 9);
    const std::uint64_t startHash = stateHash(world);
    std::uint32_t firstDifference = 0;
    while (assembled.world.tickCount() < kTicks) {
        issueDue(assembled.world, script);
        issueDue(world, script);
        assembled.world.tick();
        world.tick();
        if (firstDifference == 0 && stateHash(world) != stateHash(assembled.world)) {
            firstDifference = world.tickCount();
        }
    }
    CHECK(firstDifference == 0);
    CHECK(stateHash(world) != startHash);
    CHECK(kr::sim::saveWorld(world) == kr::sim::saveWorld(assembled.world));
}

TEST_CASE("a start snapshot is refused for other rules, another map, bad bytes or another hash",
          "[content][snapshot]") {
    if (scenarioData() == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const kr::content::MatchSetup assembled = assembleGenerated();
    const StartSnapshot snapshot = kr::content::packStartSnapshot(assembled, kFingerprint, {}, kMapHash);
    REQUIRE(load(snapshot).ok());

    CHECK(load(snapshot, kFingerprint + 1).status == StartSnapshotStatus::RulesMismatch);
    CHECK(load(snapshot, std::nullopt).status == StartSnapshotStatus::RulesMismatch);
    CHECK(load(snapshot, kFingerprint, kMapHash + 1).status == StartSnapshotStatus::MapMismatch);
    CHECK(load(snapshot, kFingerprint, std::nullopt).status == StartSnapshotStatus::MapMismatch);

    StartSnapshot truncated = snapshot;
    truncated.world.resize(truncated.world.size() / 2);
    CHECK(load(truncated).status == StartSnapshotStatus::Corrupt);
    // Other rules are refused before the bytes are decoded.
    CHECK(load(truncated, kFingerprint + 1).status == StartSnapshotStatus::RulesMismatch);

    // A valid zlib stream whose world ends early.
    const std::vector<std::byte> raw = kr::sim::saveWorld(assembled.world);
    StartSnapshot cutWorld = snapshot;
    cutWorld.world = kr::data::deflate(std::span(raw.data(), raw.size() - 1));
    CHECK(load(cutWorld).status == StartSnapshotStatus::Corrupt);

    StartSnapshot otherHash = snapshot;
    otherHash.stateHash ^= 1U;
    const auto refused = load(otherHash);
    CHECK(refused.status == StartSnapshotStatus::HashMismatch);
    CHECK_FALSE(refused.world.has_value());
    CHECK(refused.worldBytes.empty());
}

TEST_CASE("a start snapshot that inflates past the cap is refused", "[content][snapshot]") {
    if (scenarioData() == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    StartSnapshot snapshot;
    snapshot.rulesFingerprint = kFingerprint;
    snapshot.mapHash = kMapHash;
    snapshot.world = kr::data::deflate(std::vector<std::byte>(kr::content::kMaxStartSnapshotWorldBytes + 1));
    CHECK(load(snapshot).status == StartSnapshotStatus::TooLarge);
}
