// A guest's load of a network start: the world it loads from the host's snapshot must be the host's, drawn
// with the host's terrain look, and a snapshot that does not fit the guest is answered with its reason.
#include "../content/scenario_support.hpp"
#include "fake_transport.hpp"
#include "guest_start.hpp"
#include "remote_lobby.hpp"

#include <kr/content/match_assembly.hpp>
#include <kr/content/start_snapshot.hpp>
#include <kr/host/start_snapshot_wire.hpp>
#include <kr/net/message.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace {

    using kr::content::testing::scenarioData;
    using kr::content::testing::stateHash;
    using kr::content::testing::testLogger;
    using kr::net::StartFailedReason;

    constexpr std::uint64_t kSeed = 20240229;
    constexpr std::uint64_t kFingerprint = 0x0123'4567'89AB'CDEFU;
    constexpr std::uint32_t kMapHash = 0x5EED'F00DU;
    constexpr std::uint32_t kStartId = 9;
    constexpr kr::net::PeerId kHostPeer = 7;
    constexpr kr::net::PeerId kOwner = 1;
    constexpr kr::net::PeerId kGuest = 5;
    constexpr const char* kMapName = "Across the Desert";

    // Across the Desert from MapsMP, as this machine's only lobby map.
    std::vector<kr::content::MapEntry> lobbyMaps(const char* remakeDir) {
        kr::content::MapEntry map;
        map.name = kMapName;
        map.mapPath =
            std::filesystem::path(remakeDir) / "MapsMP" / kMapName / (std::string(kMapName) + ".map");
        return {std::move(map)};
    }

    // The host's order: the owner on location 0, the guest on 1, a third human on 2, location 3 open.
    kr::net::MatchStart lobbyStart() {
        using kr::net::LobbySlotKind;
        kr::net::MatchStart start;
        start.mapKey = kMapName;
        start.mapHash = kMapHash;
        start.seed = kSeed;
        start.owner = kOwner;
        start.startId = kStartId;
        start.inputDelay = 3;
        start.speedTenths = 20;
        start.slots = {
            {.kind = LobbySlotKind::Human,
             .location = 0,
             .team = 1,
             .peer = kOwner,
             .hand = 0,
             .name = "Owner"},
            {.kind = LobbySlotKind::Human,
             .location = 1,
             .team = 2,
             .peer = kGuest,
             .hand = 1,
             .name = "Guest"},
            {.kind = LobbySlotKind::Human, .location = 2, .team = 1, .peer = 6, .hand = 2, .name = "Third"},
            {.kind = LobbySlotKind::Open, .location = 3}};
        return start;
    }

    // Every machine hashes its copy of the map equal to the host's.
    std::optional<std::uint32_t> sameMap(const kr::content::MapEntry&) {
        return kMapHash;
    }

    struct HostStart {
        kr::content::MatchSetup setup;
        kr::content::StartSnapshot snapshot;
        kr::net::MatchSnapshot wire;
    };

    // What the host assembles and sends for `start`, through the same lobby request the guest builds.
    HostStart hostStart(const kr::net::MatchStart& start, const std::vector<kr::content::MapEntry>& maps) {
        const auto* data = scenarioData();
        const std::optional<kr::content::MatchRequest> request =
            kr::game::lobbyMatchRequest(start, kOwner, maps, sameMap);
        REQUIRE(request.has_value());
        kr::content::AssembleResult assembled =
            kr::content::assembleMatch(*request, data->sim, data->import, testLogger());
        INFO(assembled.error);
        REQUIRE(assembled.ok());
        kr::content::StartSnapshot snapshot =
            kr::content::packStartSnapshot(*assembled.setup, kFingerprint, start.mapKey, start.mapHash);
        kr::net::MatchSnapshot wire = kr::host::toMatchSnapshot(snapshot, start.startId, start.inputDelay);
        return {std::move(*assembled.setup), std::move(snapshot), std::move(wire)};
    }

    kr::game::GuestLoad guestLoad(const kr::net::MatchStart& start, const kr::net::MatchSnapshot& wire,
                                  const std::vector<kr::content::MapEntry>& maps,
                                  std::optional<std::uint64_t> fingerprint,
                                  const kr::game::MapHashLookup& mapHash = sameMap) {
        const auto* data = scenarioData();
        return kr::game::loadGuestStart(start, wire, kGuest, maps, mapHash, data->sim, data->import,
                                        fingerprint, testLogger());
    }

}

TEST_CASE("a guest loads the host's start world with the host's terrain look", "[game][lobby][snapshot]") {
    const char* remakeDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (scenarioData() == nullptr || remakeDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }
    const std::vector<kr::content::MapEntry> maps = lobbyMaps(remakeDir);
    const kr::net::MatchStart start = lobbyStart();
    const HostStart host = hostStart(start, maps);

    const kr::game::GuestLoad load = guestLoad(start, host.wire, maps, kFingerprint);
    INFO(load.detail);
    REQUIRE(load.match.has_value());
    const kr::game::GuestMatch& match = *load.match;
    CHECK(stateHash(match.world) == host.snapshot.stateHash);
    CHECK(stateHash(match.world) == stateHash(host.setup.world));
    CHECK(match.world.tickCount() == 0);
    // The mission's fields of the seated hands are part of the look; the map file alone lacks them.
    CHECK(match.look.looks == host.setup.look.looks);
    CHECK(match.look.kindSnapshot == host.setup.look.kindSnapshot);
    CHECK(match.localHand == 1);
    CHECK(match.playerColors == host.setup.playerColors);
    CHECK(match.startTile == host.setup.startTiles[1]);
    CHECK(match.inputDelay == 3);
    CHECK(match.speedTenths == 20);
}

TEST_CASE("a guest answers a start it cannot load with StartFailed and the reason",
          "[game][lobby][snapshot]") {
    const char* remakeDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (scenarioData() == nullptr || remakeDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }
    const std::vector<kr::content::MapEntry> maps = lobbyMaps(remakeDir);
    const kr::net::MatchStart start = lobbyStart();
    const HostStart host = hostStart(start, maps);

    struct Case {
        const char* what;
        std::optional<std::uint64_t> fingerprint;
        std::optional<std::uint32_t> mapHash;
        bool flipStateHash;
        bool truncateWorld;
        StartFailedReason expected;
    };
    const Case c = GENERATE(
        Case{"other rules", kFingerprint + 1, kMapHash, false, false, StartFailedReason::Fingerprint},
        Case{"no rules fingerprint", std::nullopt, kMapHash, false, false, StartFailedReason::Fingerprint},
        Case{"another map", kFingerprint, kMapHash + 1, false, false, StartFailedReason::MapHash},
        Case{"an unreadable map", kFingerprint, std::nullopt, false, false, StartFailedReason::MapHash},
        Case{"another state hash", kFingerprint, kMapHash, true, false, StartFailedReason::StateHash},
        Case{"a truncated world", kFingerprint, kMapHash, false, true, StartFailedReason::Decode});
    INFO(c.what);
    kr::net::MatchSnapshot wire = host.wire;
    if (c.flipStateHash) {
        wire.stateHash ^= 1U;
    }
    if (c.truncateWorld) {
        wire.world.resize(wire.world.size() / 2);
    }

    auto fake = std::make_unique<kr::testing::FakeTransport>();
    kr::testing::FakeTransport* transport = fake.get();
    kr::game::RemoteLobby lobby(
        kr::game::JoinedLink{
            .transport = std::move(fake), .host = kHostPeer, .self = kGuest, .state = {}, .backlog = {}},
        maps, "Location %d", sameMap);
    transport->feedMessage(kHostPeer, start);
    transport->feedMessage(kHostPeer, wire);
    static_cast<void>(lobby.poll());
    const std::optional<kr::net::MatchSnapshot> taken = lobby.takeSnapshot();
    REQUIRE(taken.has_value());

    const std::optional<std::uint32_t> mapHash = c.mapHash;
    const kr::game::GuestLoad load = guestLoad(*lobby.start(), *taken, maps, c.fingerprint,
                                               [mapHash](const kr::content::MapEntry&) { return mapHash; });
    REQUIRE_FALSE(load.match.has_value());
    CHECK(load.failure == c.expected);
    lobby.reportLoad(load.failure);

    const std::vector<kr::net::StartFailed> failed = transport->sentOf<kr::net::StartFailed>();
    REQUIRE(failed.size() == 1);
    CHECK(failed[0].startId == kStartId);
    CHECK(failed[0].reason == c.expected);
    CHECK(transport->sentOf<kr::net::MatchLoaded>().empty());
}
