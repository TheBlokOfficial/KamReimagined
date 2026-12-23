// A guest's load of a network start: the world it loads from the host's snapshot must be the host's, drawn
// with the host's terrain look, and a snapshot that does not fit the guest is answered with its reason.
#include "../content/scenario_support.hpp"
#include "delayed_wire.hpp"
#include "fake_transport.hpp"
#include "guest_start.hpp"
#include "remote_lobby.hpp"

#include <kr/content/match_assembly.hpp>
#include <kr/content/start_snapshot.hpp>
#include <kr/host/host.hpp>
#include <kr/host/start_snapshot_wire.hpp>
#include <kr/host/turn_inbox.hpp>
#include <kr/host/turn_scheduler.hpp>
#include <kr/net/loopback.hpp>
#include <kr/net/message.hpp>
#include <kr/sim/command.hpp>
#include <kr/sim/plan_kind.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <variant>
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

TEST_CASE("a guest loads a tactic map's start, whose lobby does not set the fight flag",
          "[game][lobby][snapshot]") {
    const char* remakeDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (scenarioData() == nullptr || remakeDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }
    std::vector<kr::content::MapEntry> maps = lobbyMaps(remakeDir);
    maps[0].fightMode = true;
    const kr::net::MatchStart start = lobbyStart();
    REQUIRE_FALSE(start.fightMode);
    const HostStart host = hostStart(start, maps);
    REQUIRE(host.snapshot.mode == kr::content::MissionMode::Fight);

    const kr::game::GuestLoad load = guestLoad(start, host.wire, maps, kFingerprint);
    INFO(load.detail);
    REQUIRE(load.match.has_value());
    CHECK(load.match->mode == kr::content::MissionMode::Fight);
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

namespace {

    constexpr std::uint64_t kRunTicks = 90;
    constexpr kr::net::PeerId kHostEndId = 0;
    constexpr kr::net::PeerId kThirdPeer = 6;
    constexpr std::uint8_t kSchoolType = 13; // houses.json ids
    constexpr std::uint8_t kWoodcutterType = 9;

    struct ScheduledCommand {
        std::uint64_t tick = 0;
        kr::sim::Command command;
    };

    // The orders of `hand`, from the start world alone: plans beside its first house, a road from its door
    // and a walk of its first group.
    std::vector<ScheduledCommand> handScript(const kr::sim::World& world, std::uint8_t hand) {
        using kr::sim::TilePos;
        std::vector<ScheduledCommand> script;
        bool anchored = false;
        world.houses().forEach([&](auto, const kr::sim::House& house) {
            if (house.owner != hand || anchored) {
                return;
            }
            anchored = true;
            script.push_back({2, kr::sim::PlaceHousePlan{kSchoolType, house.x + 6, house.y + 3}});
            script.push_back({3, kr::sim::PlaceHousePlan{kWoodcutterType, house.x - 5, house.y + 4}});
            for (std::int32_t dx = 0; dx <= 6; ++dx) {
                script.push_back(
                    {4, kr::sim::AddFieldPlan{kr::sim::PlanKind::Road, TilePos{house.x + dx, house.y + 1}}});
            }
        });
        bool walked = false;
        world.groups().forEach([&](auto id, const kr::sim::Group& group) {
            if (group.owner != hand || group.members.empty() || walked) {
                return;
            }
            walked = true;
            const kr::sim::Unit& leader = *world.units().get(group.members.front());
            script.push_back(
                {6, kr::sim::OrderGroupWalk{id, TilePos{leader.tile.x + 4, leader.tile.y}, std::nullopt}});
        });
        return script;
    }

    // A world fed only by the turns that reach it, with the state hash after each of its ticks.
    struct TurnEnd {
        kr::sim::World* world = nullptr;
        kr::host::TurnInbox inbox{0};
        std::vector<std::uint64_t> hashes;
        std::set<std::uint8_t> hands; // the hands of the commands its turns carried
    };

    void tickTurnEnd(TurnEnd& end) {
        REQUIRE(end.inbox.ready(end.world->tickCount()));
        if (const std::optional<kr::net::TurnBundle> turn = end.inbox.take(end.world->tickCount())) {
            for (const kr::sim::IssuedCommand& issued : turn->commands) {
                end.hands.insert(issued.hand);
                end.world->enqueue(issued.hand, issued.command);
            }
        }
        end.world->tick();
        end.hashes.push_back(stateHash(*end.world));
    }

    // A guest peer: the world it loaded, its ends of the wire and the orders of its hand still to send.
    struct GuestPeer {
        GuestPeer(kr::net::PeerId peerId, std::uint64_t lag, std::uint64_t batch, int ticksPerFrame)
            : id(peerId), wire{.lag = lag, .batch = batch, .now = 0, .toHost = {}, .toPeer = {}},
              hostEnd(wire, wire.toPeer, wire.toHost, kHostEndId, peerId),
              peerEnd(wire, wire.toHost, wire.toPeer, peerId, kHostEndId), speed(ticksPerFrame) {}

        kr::net::PeerId id;
        kr::testing::Wire wire;
        kr::testing::WireEnd hostEnd;
        kr::testing::WireEnd peerEnd;
        int speed;
        kr::game::GuestLoad load;
        TurnEnd end;
        std::vector<ScheduledCommand> script;
        std::size_t sent = 0;
    };

}

// A guest that starts from the host's snapshot, sent in its wire form, and is then fed only by sealed turns
// stays in step with the host: the same state hash after every tick, with orders from the host's hand and
// from both guests' hands, over a wire that delays and reorders.
TEST_CASE("guests started from the host's snapshot stay in step with the host through the turn pipeline",
          "[game][lobby][snapshot][determinism]") {
    const char* remakeDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (scenarioData() == nullptr || remakeDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }
    const std::vector<kr::content::MapEntry> maps = lobbyMaps(remakeDir);
    const kr::net::MatchStart start = lobbyStart();
    HostStart host = hostStart(start, maps);

    // The snapshot as it travels: encoded, and decoded again by each guest.
    const std::vector<std::byte> snapshotBytes = kr::net::encodeMessage(host.wire);
    const auto* data = scenarioData();
    // A slow far guest whose messages come late and out of order, and a quick near one.
    std::vector<std::unique_ptr<GuestPeer>> guests;
    guests.push_back(std::make_unique<GuestPeer>(kGuest, 3, 3, 1));
    guests.push_back(std::make_unique<GuestPeer>(kThirdPeer, 1, 1, 3));
    for (const auto& guest : guests) {
        const auto decoded = kr::net::decodeMessage(snapshotBytes);
        REQUIRE(decoded.has_value());
        guest->load =
            kr::game::loadGuestStart(start, std::get<kr::net::MatchSnapshot>(*decoded), guest->id, maps,
                                     sameMap, data->sim, data->import, kFingerprint, testLogger());
        INFO(guest->load.detail);
        REQUIRE(guest->load.match.has_value());
        guest->end.world = &guest->load.match->world;
        REQUIRE(stateHash(*guest->end.world) == host.snapshot.stateHash);
        guest->script = handScript(host.setup.world, guest->load.match->localHand);
        REQUIRE_FALSE(guest->script.empty());
    }
    REQUIRE(guests[0]->load.match->localHand == 1);
    REQUIRE(guests[1]->load.match->localHand == 2);

    kr::sim::World& hostWorld = host.setup.world;
    const std::vector<ScheduledCommand> hostScript = handScript(hostWorld, 0);
    REQUIRE_FALSE(hostScript.empty());
    const std::uint64_t startHash = stateHash(hostWorld);

    auto local = kr::net::makeLoopbackPair(kHostEndId, kOwner);
    kr::host::Host turnHost(kr::host::TurnScheduler(start.inputDelay, 0));
    turnHost.addPeer(*local.first, kOwner, 0);
    for (const auto& guest : guests) {
        turnHost.addPeer(guest->hostEnd, guest->id, guest->load.match->localHand, true);
    }

    TurnEnd hostEnd{.world = &hostWorld, .inbox = kr::host::TurnInbox{0}, .hashes = {}, .hands = {}};
    std::size_t hostSent = 0;
    std::uint32_t seq = 0;
    const auto allDone = [&] {
        return hostWorld.tickCount() >= kRunTicks && std::ranges::all_of(guests, [](const auto& guest) {
                   return guest->end.world->tickCount() >= kRunTicks;
               });
    };
    for (int frame = 0; !allDone(); ++frame) {
        REQUIRE(frame < 4000);
        turnHost.poll(*local.first);
        for (const auto& guest : guests) {
            turnHost.poll(guest->hostEnd);
        }
        const std::uint64_t tick = hostWorld.tickCount();
        if (tick < kRunTicks) {
            while (hostSent < hostScript.size() && hostScript[hostSent].tick <= tick) {
                turnHost.scheduler().submit(0, seq++, hostScript[hostSent++].command);
            }
            static_cast<void>(turnHost.seal(tick));
            static_cast<void>(hostEnd.inbox.receive(*local.second));
            if (turnHost.mayRun(tick)) {
                tickTurnEnd(hostEnd);
            }
        }
        for (const auto& guest : guests) {
            for (const kr::net::Received& received : guest->peerEnd.poll()) {
                const auto decoded = kr::net::decodeMessage(received.bytes);
                REQUIRE(decoded.has_value());
                REQUIRE(guest->end.inbox.push(std::get<kr::net::TurnBundle>(*decoded)));
            }
            kr::sim::World& world = *guest->end.world;
            for (int i = 0; i < guest->speed && world.tickCount() < kRunTicks; ++i) {
                while (guest->sent < guest->script.size() &&
                       guest->script[guest->sent].tick <= world.tickCount()) {
                    REQUIRE(guest->peerEnd.send(
                        kHostEndId, kr::net::encodeMessage(
                                        kr::net::Intent{.clientSeq = static_cast<std::uint32_t>(guest->sent),
                                                        .command = guest->script[guest->sent].command})));
                    ++guest->sent;
                }
                if (!guest->end.inbox.ready(world.tickCount())) {
                    break;
                }
                tickTurnEnd(guest->end);
                REQUIRE(guest->peerEnd.send(
                    kHostEndId, kr::net::encodeMessage(kr::net::TickDone{.ticks = world.tickCount()})));
            }
            ++guest->wire.now;
        }
    }

    REQUIRE(hostEnd.hashes.size() == kRunTicks);
    CHECK(hostEnd.hashes.back() != startHash);
    for (const auto& guest : guests) {
        REQUIRE(guest->end.hashes.size() == kRunTicks);
        std::size_t firstDifference = 0;
        for (std::size_t i = 0; i < kRunTicks && firstDifference == 0; ++i) {
            if (guest->end.hashes[i] != hostEnd.hashes[i]) {
                firstDifference = i + 1;
            }
        }
        INFO("guest " << guest->id);
        CHECK(firstDifference == 0);
        // Every hand's orders reached the turns.
        CHECK(guest->end.hands == std::set<std::uint8_t>{0, 1, 2});
    }
}
TEST_CASE("a guest refuses a snapshot that does not fit the start and builds no match",
          "[game][lobby][snapshot]") {
    const char* remakeDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (scenarioData() == nullptr || remakeDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }
    const std::vector<kr::content::MapEntry> maps = lobbyMaps(remakeDir);
    const kr::net::MatchStart goodStart = lobbyStart();
    const HostStart host = hostStart(goodStart, maps);

    struct Case {
        const char* what;
        void (*damage)(kr::net::MatchStart&, kr::net::MatchSnapshot&);
        StartFailedReason expected;
    };
    const Case c =
        GENERATE(Case{"another map key",
                      [](kr::net::MatchStart&, kr::net::MatchSnapshot& wire) { wire.mapKey = "Other map"; },
                      StartFailedReason::MapHash},
                 Case{"another world version",
                      [](kr::net::MatchStart&, kr::net::MatchSnapshot& wire) { ++wire.worldVersion; },
                      StartFailedReason::Decode},
                 Case{"another mode",
                      [](kr::net::MatchStart& start, kr::net::MatchSnapshot&) { start.fightMode = true; },
                      StartFailedReason::Decode},
                 Case{"another input delay",
                      [](kr::net::MatchStart& start, kr::net::MatchSnapshot&) { start.inputDelay = 4; },
                      StartFailedReason::Decode},
                 Case{"a seated hand the snapshot lacks",
                      [](kr::net::MatchStart&, kr::net::MatchSnapshot& wire) { wire.hands.resize(2); },
                      StartFailedReason::Decode},
                 Case{"a hand two slots share",
                      [](kr::net::MatchStart& start, kr::net::MatchSnapshot&) { start.slots[1].hand = 0; },
                      StartFailedReason::Decode},
                 Case{"a world of another tick",
                      [](kr::net::MatchStart&, kr::net::MatchSnapshot& wire) { wire.tick = 5; },
                      StartFailedReason::Decode});
    INFO(c.what);
    kr::net::MatchStart start = goodStart;
    kr::net::MatchSnapshot wire = host.wire;
    c.damage(start, wire);

    const kr::game::GuestLoad load = guestLoad(start, wire, maps, kFingerprint);
    REQUIRE_FALSE(load.match.has_value());
    CHECK(load.failure == c.expected);
}
