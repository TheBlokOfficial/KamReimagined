// A long networked match on a real multiplayer map: a host and two guests, every hand commanded, the speed
// and the input delay changed mid-match, a save at mid-match resumed through the lobby, and a guest cut off
// and rejoining after the resume. Every end must hold the state of an uninterrupted run of the same commands.
#include "../content/scenario_support.hpp"
#include "../support/fake_transport.hpp"
#include "../support/rejoin_key_source.hpp"
#include "guest_start.hpp"
#include "match_pacer.hpp"

#include <kr/content/match_assembly.hpp>
#include <kr/content/start_snapshot.hpp>
#include <kr/game/autosave.hpp>
#include <kr/host/host.hpp>
#include <kr/host/lobby_room.hpp>
#include <kr/host/peer_router.hpp>
#include <kr/host/start_snapshot_wire.hpp>
#include <kr/host/turn_inbox.hpp>
#include <kr/host/turn_save.hpp>
#include <kr/net/loopback.hpp>
#include <kr/net/message.hpp>
#include <kr/sim/command.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace {

    using kr::content::testing::scenarioData;
    using kr::content::testing::stateHash;
    using kr::game::MatchPacer;

    constexpr std::uint64_t kSeed = 20261221;
    constexpr std::uint64_t kFingerprint = 0x0123'4567'89AB'CDEFU;
    constexpr std::uint32_t kMapHash = 0x5EED'F00DU;
    constexpr std::uint32_t kStartDelay = 2;
    constexpr const char* kMapName = "Across the Desert";
    constexpr kr::net::PeerId kHostPeer = 0;
    constexpr kr::net::PeerId kOwnPlayer = 1;
    constexpr kr::net::PeerId kPeerA = 2;
    constexpr kr::net::PeerId kPeerB = 3;
    constexpr kr::net::PeerId kPeerARejoined = 4;

    constexpr std::uint64_t kEnd = 9000;
    constexpr std::uint64_t kFastAt = 2000; // the owner raises the speed to x2
    constexpr std::uint64_t kRaiseDelayAt = 3000;
    constexpr std::uint64_t kSaveAt = 4500;
    constexpr std::uint64_t kNormalAt = 5000; // back to x1
    constexpr std::uint64_t kCutAt = 6000;    // guest A's link drops (resumed run only)
    constexpr std::uint64_t kCutRounds = 40;  // rounds before it rejoins
    constexpr std::uint64_t kLowerDelayAt = 7000;
    constexpr std::uint8_t kFastTenths = 20;
    constexpr std::uint8_t kNormalTenths = 10;

    // No player has an intent in flight around the save and around the cut: an intent the host receives while
    // it waits for the cut guest is sealed later than in a run without the cut, which is pacing, not state.
    bool quiet(std::uint64_t tick) {
        return (tick + 10 >= kSaveAt && tick <= kSaveAt + 10) ||
               (tick + 10 >= kCutAt && tick <= kCutAt + 400);
    }

    // One hand's input from the start world: house plans around its first house, a road towards them and a
    // walk of its first group, if it has one. A refused plan changes nothing, which is as deterministic.
    struct HandScript {
        std::uint8_t hand = 0;
        std::optional<kr::sim::EntityId<kr::sim::Group>> group;
        kr::sim::TilePos groupOrigin;
        kr::sim::TilePos anchor;
    };

    HandScript scriptFor(const kr::sim::World& world, std::uint8_t hand) {
        HandScript script{.hand = hand, .group = std::nullopt, .groupOrigin = {}, .anchor = {}};
        world.groups().forEach([&](auto id, const kr::sim::Group& group) {
            if (!script.group && group.owner == hand && !group.members.empty()) {
                script.group = id;
                script.groupOrigin = world.units().get(group.members.front())->tile;
            }
        });
        bool anchored = false;
        world.houses().forEach([&](auto, const kr::sim::House& house) {
            if (!anchored && house.owner == hand) {
                script.anchor = {house.x, house.y};
                anchored = true;
            }
        });
        REQUIRE(anchored);
        return script;
    }

    struct PlannedHouse {
        std::uint64_t tick;
        std::uint8_t type; // houses.json id
        std::int32_t dx;
        std::int32_t dy;
    };
    constexpr std::array kPlans{PlannedHouse{3, 13, 6, 3},      PlannedHouse{300, 26, -6, 3},
                                PlannedHouse{600, 14, 0, 8},    PlannedHouse{900, 9, 6, -5},
                                PlannedHouse{1200, 0, -6, -5},  PlannedHouse{2600, 8, 10, 8},
                                PlannedHouse{4800, 22, -10, 8}, PlannedHouse{7600, 16, 12, -2}};

    std::optional<kr::sim::Command> scripted(const HandScript& script, std::uint64_t tick) {
        if (quiet(tick)) {
            return std::nullopt;
        }
        for (const PlannedHouse& plan : kPlans) {
            if (plan.tick == tick) {
                return kr::sim::PlaceHousePlan{plan.type, script.anchor.x + plan.dx,
                                               script.anchor.y + plan.dy};
            }
        }
        if (tick % 97 == 11) {
            const auto step = static_cast<std::int32_t>((tick / 97) % 6);
            return kr::sim::AddFieldPlan{.kind = kr::sim::PlanKind::Road,
                                         .tile = {script.anchor.x + 1 + step, script.anchor.y + 2}};
        }
        if (script.group && tick % 50 == 7) {
            const std::int32_t dx = (tick / 50) % 2 == 0 ? 4 : -2;
            return kr::sim::OrderGroupWalk{
                *script.group, {script.groupOrigin.x + dx, script.groupOrigin.y}, std::nullopt};
        }
        return std::nullopt;
    }

    // A transport that hands what a remote guest sends to the router's endpoint as that peer's packets.
    class GuestSide final : public kr::net::Transport {
    public:
        GuestSide(kr::testing::FakeTransport& endpoint, kr::net::PeerId self)
            : m_endpoint(endpoint), m_self(self) {}
        bool send(kr::net::PeerId, std::vector<std::byte> bytes, kr::net::Lane) override {
            m_endpoint.feed(m_self, kr::net::ReceivedKind::Data, std::move(bytes));
            return true;
        }
        std::vector<kr::net::Received> poll() override { return {}; }
        void disconnect(kr::net::PeerId, std::uint32_t) override {}
        void setPeerTimeout(kr::net::PeerId, std::uint32_t, std::uint32_t) override {}
        std::uint32_t roundTripMs(kr::net::PeerId) const override { return 0; }

    private:
        kr::testing::FakeTransport& m_endpoint;
        kr::net::PeerId m_self;
    };

    // One end of the match: its world, its inbox and its player's script.
    struct End {
        kr::sim::World world;
        kr::host::TurnInbox inbox;
        HandScript script;
        std::uint32_t nextSeq = 0;
        std::uint64_t issuedFor = ~std::uint64_t{0};
        std::size_t speedNotices = 0;
        std::size_t rejoinsAccepted = 0;

        End(kr::sim::World loaded, HandScript handScript)
            : world(std::move(loaded)), inbox(world.tickCount()), script(handScript) {}

        // Sends this end's intent of its current tick, once per tick.
        void issue(kr::net::Transport& toHost) {
            const std::uint64_t tick = world.tickCount();
            if (issuedFor == tick) {
                return;
            }
            issuedFor = tick;
            if (const auto command = scripted(script, tick)) {
                REQUIRE(toHost.send(kHostPeer, kr::net::encodeMessage(kr::net::Intent{.clientSeq = nextSeq++,
                                                                                      .command = *command})));
            }
        }
    };

    // The host's tick, then each guest's ticks up to it. The order of reads, sends and seals is the same in
    // every phase, so an intent sent at a tick is sealed into the same turn in every run.
    struct Guest {
        End* end = nullptr;
        kr::net::Transport* toHost = nullptr;
        MatchPacer* pacer = nullptr;
        std::function<std::vector<kr::net::Message>()> receive;
        bool cut = false;
    };

    struct Round {
        kr::host::Host* host = nullptr;
        End* hostEnd = nullptr;
        kr::net::Transport* ownSide = nullptr;
        MatchPacer* hostPacer = nullptr;
        std::function<void()> pollRemotes;
        std::array<Guest, 2> guests;
        std::map<std::uint64_t, std::uint64_t>* hashes = nullptr; // host's every 10 ticks, by tick
        const std::map<std::uint64_t, std::uint64_t>* expected = nullptr;
        std::size_t compared = 0;

        void hostEvents(std::uint64_t ran) {
            if (ran == kFastAt) {
                REQUIRE(host->requestSpeed(kOwnPlayer, kFastTenths));
            } else if (ran == kNormalAt) {
                REQUIRE(host->requestSpeed(kOwnPlayer, kNormalTenths));
            } else if (ran == kRaiseDelayAt) {
                REQUIRE(host->adjustDelay(1000));
                CHECK(host->scheduler().delay() > kStartDelay);
            } else if (ran == kLowerDelayAt) {
                const std::uint32_t raised = host->scheduler().delay();
                REQUIRE(host->adjustDelay(0));
                CHECK(host->scheduler().delay() < raised);
            }
        }

        void check(const End& end) {
            const std::uint64_t tick = end.world.tickCount();
            if (tick % 10 != 0) {
                return;
            }
            const std::uint64_t hash = stateHash(end.world);
            if (expected != nullptr) {
                const auto found = expected->find(tick);
                REQUIRE(found != expected->end());
                CAPTURE(tick);
                CHECK(hash == found->second);
                ++compared;
            }
            if (hashes != nullptr && &end == hostEnd) {
                (*hashes)[tick] = hash;
            } else if (hashes != nullptr) {
                CHECK(hashes->at(tick) == hash);
            }
        }

        void step() {
            pollRemotes();
            const std::uint64_t tick = hostEnd->world.tickCount();
            hostEnd->issue(*ownSide);
            hostPacer->deliverTurns(tick, false);
            if (hostPacer->mayTick(tick)) {
                hostPacer->runTick(hostEnd->world, {});
                check(*hostEnd);
                hostEvents(hostEnd->world.tickCount());
            }
            for (Guest& guest : guests) {
                if (guest.cut) {
                    continue;
                }
                for (kr::net::Message& message : guest.receive()) {
                    if (auto* turn = std::get_if<kr::net::TurnBundle>(&message)) {
                        static_cast<void>(guest.pacer->pushTurn(std::move(*turn)));
                    } else if (std::holds_alternative<kr::net::GameSpeed>(message)) {
                        ++guest.end->speedNotices;
                    } else if (std::holds_alternative<kr::net::RejoinAccepted>(message)) {
                        ++guest.end->rejoinsAccepted;
                    }
                }
                while (guest.end->world.tickCount() < hostEnd->world.tickCount() &&
                       guest.pacer->mayTick(guest.end->world.tickCount())) {
                    guest.end->issue(*guest.toHost);
                    guest.pacer->runTick(guest.end->world, {});
                    check(*guest.end);
                }
                guest.end->issue(*guest.toHost);
            }
        }
    };

    std::vector<kr::net::Message> drainLoopback(kr::net::Transport& end) {
        std::vector<kr::net::Message> messages;
        for (const kr::net::Received& received : end.poll()) {
            auto message = kr::net::decodeMessage(received.bytes);
            REQUIRE(message);
            messages.push_back(std::move(*message));
        }
        return messages;
    }

    std::vector<kr::net::Message> drainFake(kr::testing::FakeTransport& endpoint, kr::net::PeerId peer) {
        std::vector<kr::net::Message> messages;
        std::erase_if(endpoint.sent, [&](auto& sent) {
            if (sent.first != peer) {
                return false;
            }
            messages.push_back(std::move(sent.second));
            return true;
        });
        return messages;
    }

    kr::content::MatchSetup assembleLobbyMatch(const char* remakeDir) {
        using kr::content::SlotKind;
        kr::content::MatchRequest request;
        request.mapPath =
            std::filesystem::path(remakeDir) / "MapsMP" / kMapName / (std::string(kMapName) + ".map");
        request.seed = kSeed;
        request.slots = {{.kind = SlotKind::Human, .location = 0, .team = 0},
                         {.kind = SlotKind::Human, .location = 1, .team = 0},
                         {.kind = SlotKind::Human, .location = 2, .team = 0},
                         {.kind = SlotKind::Open, .location = 3, .team = 0}};
        auto assembled = kr::content::assembleMatch(request, scenarioData()->sim, scenarioData()->import,
                                                    kr::content::testing::testLogger());
        INFO(assembled.error);
        REQUIRE(assembled.ok());
        return std::move(*assembled.setup);
    }

    // A fresh match of host (hand 0) and guests A (hand 1) and B (hand 2) on loopback links straight to the
    // host, from the start snapshot to `until`. With `save`, the host writes the match to `save` at kSaveAt
    // instead of going on, as a host leaving to the lobby does.
    struct FreshRun {
        const kr::content::StartSnapshot& snapshot;
        const std::array<HandScript, 3>& scripts;
        std::map<std::uint64_t, std::uint64_t> hashes;
        std::array<std::size_t, 2> speedNotices{};
        std::uint32_t delayAtSave = 0;

        void run(std::uint64_t until, kr::content::SaveFile* save) {
            auto load = [&] {
                auto loaded =
                    kr::content::loadStartSnapshot(snapshot, scenarioData()->sim, kFingerprint, kMapHash);
                REQUIRE(loaded.ok());
                return std::move(*loaded.world);
            };
            End host(load(), scripts[0]);
            End guestA(load(), scripts[1]);
            End guestB(load(), scripts[2]);
            auto ownLink = kr::net::makeLoopbackPair(kHostPeer, kOwnPlayer);
            auto linkA = kr::net::makeLoopbackPair(kHostPeer, kPeerA);
            auto linkB = kr::net::makeLoopbackPair(kHostPeer, kPeerB);
            kr::host::Host hostSide(kr::host::TurnScheduler(kStartDelay, 0));
            hostSide.addPeer(*ownLink.first, kOwnPlayer, 0);
            hostSide.addPeer(*linkA.first, kPeerA, 1, true);
            hostSide.addPeer(*linkB.first, kPeerB, 2, true);
            hostSide.setOwner(kOwnPlayer);
            auto hostPacer = MatchPacer::forHost(hostSide, host.inbox, *ownLink.first, *ownLink.second);
            auto pacerA = MatchPacer::forPeer(guestA.inbox, *linkA.second, kHostPeer);
            auto pacerB = MatchPacer::forPeer(guestB.inbox, *linkB.second, kHostPeer);
            Round round{.host = &hostSide,
                        .hostEnd = &host,
                        .ownSide = ownLink.second.get(),
                        .hostPacer = &hostPacer,
                        .pollRemotes =
                            [&] {
                                hostSide.poll(*linkA.first);
                                hostSide.poll(*linkB.first);
                            },
                        .guests = {Guest{.end = &guestA,
                                         .toHost = linkA.second.get(),
                                         .pacer = &pacerA,
                                         .receive = [&] { return drainLoopback(*linkA.second); }},
                                   Guest{.end = &guestB,
                                         .toHost = linkB.second.get(),
                                         .pacer = &pacerB,
                                         .receive = [&] { return drainLoopback(*linkB.second); }}},
                        .hashes = &hashes,
                        .expected = nullptr};
            const std::uint64_t stop = save != nullptr ? kSaveAt : until;
            for (std::uint64_t rounds = 0; host.world.tickCount() < stop || guestA.world.tickCount() < stop ||
                                           guestB.world.tickCount() < stop;
                 ++rounds) {
                REQUIRE(rounds < 2 * stop + 100);
                round.step();
            }
            speedNotices = {guestA.speedNotices, guestB.speedNotices};
            if (save == nullptr) {
                hostSide.poll(*linkA.first);
                hostSide.poll(*linkB.first);
                CHECK_FALSE(hostSide.desynced());
                return;
            }
            // The save of a host that leaves to the lobby: its own and the guests' reads are done.
            round.pollRemotes();
            hostPacer.sealForSave(host.world, {});
            delayAtSave = hostSide.scheduler().delay();
            save->header.rulesFingerprint = kFingerprint;
            save->header.gameTicks = kSaveAt;
            save->header.localHand = 0;
            save->session.localHand = 0;
            save->session.seed = host.world.seed();
            save->world = kr::sim::saveWorld(host.world);
            save->turns = kr::host::saveTurns(hostSide.scheduler(), host.inbox, kSaveAt);
            save->session.netMatch = {
                .mapKey = kMapName,
                .mapHash = kMapHash,
                .speedTenths = static_cast<std::uint8_t>(hostSide.speed()),
                .stateHash = stateHash(host.world),
                .hands = {{.hand = 0, .location = 0, .name = "Host", .inMatch = true},
                          {.hand = 1, .location = 1, .name = "GuestA", .inMatch = true},
                          {.hand = 2, .location = 2, .name = "GuestB", .inMatch = true}}};
        }
    };

}

TEST_CASE("a long three-player match with speed and delay changes, a save resumed through the lobby and a "
          "guest's rejoin ends in the state of the uninterrupted match",
          "[game][net][save][determinism][kam][slow]") {
    const auto* data = scenarioData();
    const char* remakeDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (data == nullptr || remakeDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }
    kr::content::MatchSetup setup = assembleLobbyMatch(remakeDir);
    const kr::content::StartSnapshot snapshot =
        kr::content::packStartSnapshot(setup, kFingerprint, kMapName, kMapHash);
    auto startLoad = kr::content::loadStartSnapshot(snapshot, data->sim, kFingerprint, kMapHash);
    REQUIRE(startLoad.ok());
    const std::array<HandScript, 3> scripts{scriptFor(*startLoad.world, 0), scriptFor(*startLoad.world, 1),
                                            scriptFor(*startLoad.world, 2)};

    // The control: the whole match without a break.
    FreshRun control{.snapshot = snapshot, .scripts = scripts, .hashes = {}};
    control.run(kEnd, nullptr);
    REQUIRE(control.hashes.size() == kEnd / 10);
    CHECK(control.speedNotices == std::array<std::size_t, 2>{2, 2});

    // The same match up to the save, which a lobby of the same three players then resumes.
    kr::content::SaveFile save;
    save.startSnapshot = kr::sim::saveWorld(*startLoad.world);
    save.session.look = setup.look;
    FreshRun first{.snapshot = snapshot, .scripts = scripts, .hashes = {}};
    first.run(kEnd, &save);
    for (const auto& [tick, hash] : first.hashes) {
        CAPTURE(tick);
        CHECK(control.hashes.at(tick) == hash);
    }
    CHECK(first.delayAtSave > kStartDelay);
    const auto dir = std::filesystem::temp_directory_path() / "kr_mp_long_run";
    const std::string name = "mid_match";
    const auto path = dir / (name + ".krsave");
    REQUIRE(kr::game::writeNamedSave(dir, name, save));
    auto loaded = kr::content::loadSave(path, data->sim, kFingerprint);
    REQUIRE(loaded.status == kr::content::SaveStatus::Ok);

    kr::testing::FakeTransport remotes; // guest A's links reach the router through this endpoint
    auto ownerLobby = kr::net::makeLoopbackPair(kHostPeer, kOwnPlayer);
    auto lobbyB = kr::net::makeLoopbackPair(kHostPeer, kPeerB);
    kr::host::LobbyRoom room(kOwnPlayer, {}, kSeed, kr::testing::testRejoinKeys());
    room.acceptAnyBuild();
    kr::host::PeerRouter router(room, kOwnPlayer);
    REQUIRE(room.addPeer(*ownerLobby.first, kOwnPlayer));
    REQUIRE(room.addPeer(*lobbyB.first, kPeerB));
    router.addLocal(*ownerLobby.first, kOwnPlayer);
    router.addLocal(*lobbyB.first, kPeerB);
    router.addEndpoint(remotes);
    std::uint64_t nowMs = 0;
    const auto sendToRoom = [](kr::net::Transport& transport, const kr::net::Message& message) {
        REQUIRE(transport.send(kHostPeer, kr::net::encodeMessage(message)));
    };
    sendToRoom(*ownerLobby.second, kr::net::LobbyJoin{.name = "Host"});
    sendToRoom(*lobbyB.second, kr::net::LobbyJoin{.name = "GuestB"});
    remotes.feed(kPeerA, kr::net::ReceivedKind::Connected);
    remotes.feedMessage(kPeerA, kr::net::LobbyJoin{.name = "GuestA"});
    router.poll(nowMs++);
    const auto accepted = remotes.sentOf<kr::net::JoinAccepted>();
    REQUIRE(accepted.size() == 1);
    const std::uint64_t rejoinKey = accepted.front().rejoinKey;
    const kr::host::LobbySave description = kr::host::describeSave(name, *loaded.save, data->sim);
    room.setOfferedSaves({description.name});
    REQUIRE(room.enterSaveMode(description));
    for (std::uint8_t row = 0; row < room.state().slots.size(); ++row) {
        const auto& slot = room.state().slots[row];
        if (slot.kind == kr::net::LobbySlotKind::Human && slot.peer == kPeerA) {
            remotes.feedMessage(
                kPeerA,
                kr::net::LobbyRequest{.kind = kr::net::LobbyRequestKind::SetReady, .row = row, .value = 1});
        } else if (slot.kind == kr::net::LobbySlotKind::Human && slot.peer == kPeerB) {
            sendToRoom(
                *lobbyB.second,
                kr::net::LobbyRequest{.kind = kr::net::LobbyRequestKind::SetReady, .row = row, .value = 1});
        }
    }
    router.poll(nowMs++);
    sendToRoom(*ownerLobby.second, kr::net::LobbyRequest{.kind = kr::net::LobbyRequestKind::Start});
    router.poll(nowMs++);
    REQUIRE(router.phase() == kr::host::RouterPhase::Start);
    REQUIRE(room.matchStart());
    const kr::net::MatchStart matchStart = *room.matchStart();
    CHECK(matchStart.inputDelay == first.delayAtSave);
    CHECK(matchStart.speedTenths == kFastTenths); // the speed stored in the save

    auto resume = kr::host::loadSavedMatchStart(path, description, matchStart, {}, data->sim, kFingerprint);
    REQUIRE(resume.match);
    auto& resumed = *resume.match;
    CHECK(resumed.absentHands.empty());
    End host(std::move(resumed.world), scripts[0]);
    host.inbox = std::move(resumed.turns.inbox);
    kr::host::Host hostSide(std::move(resumed.turns.scheduler));
    hostSide.restoreTurnHistory(host.inbox);
    hostSide.setSpeed(matchStart.speedTenths);
    auto ownLink = kr::net::makeLoopbackPair(kHostPeer, kOwnPlayer);
    hostSide.addPeer(*ownLink.first, kOwnPlayer, 0);
    REQUIRE(router.startMatch(hostSide, std::move(resumed.snapshot)));
    hostSide.setOwner(kOwnPlayer);

    // Each guest loads the snapshot the router sent it, as a guest's shell does.
    const kr::content::MapEntry map{.name = kMapName,
                                    .mapPath = std::filesystem::path(remakeDir) / "MapsMP" / kMapName /
                                               (std::string(kMapName) + ".map"),
                                    .texts = {},
                                    .locations = {}};
    const auto loadGuest = [&](std::vector<kr::net::Message> messages, kr::net::PeerId self) {
        std::optional<kr::net::MatchStart> start;
        std::optional<kr::net::MatchSnapshot> wire;
        for (auto& message : messages) {
            if (auto* found = std::get_if<kr::net::MatchStart>(&message)) {
                start = std::move(*found);
            } else if (auto* snapshotMessage = std::get_if<kr::net::MatchSnapshot>(&message)) {
                wire = std::move(*snapshotMessage);
            }
        }
        REQUIRE(start);
        REQUIRE(wire);
        auto guestLoad = kr::game::loadGuestStart(
            *start, *wire, self, std::span(&map, 1), [](const auto&) { return kMapHash; }, data->sim,
            data->import, kFingerprint, kr::content::testing::testLogger());
        INFO(guestLoad.detail);
        REQUIRE(guestLoad.match);
        CHECK(stateHash(guestLoad.match->world) == loaded.save->session.netMatch.stateHash);
        return std::move(*guestLoad.match);
    };
    auto matchA = loadGuest(drainFake(remotes, kPeerA), kPeerA);
    auto matchB = loadGuest(drainLoopback(*lobbyB.second), kPeerB);
    End guestA(std::move(matchA.world), scripts[1]);
    guestA.inbox = std::move(matchA.inbox);
    End guestB(std::move(matchB.world), scripts[2]);
    guestB.inbox = std::move(matchB.inbox);
    remotes.feedMessage(kPeerA, kr::net::MatchLoaded{.startId = matchStart.startId});
    sendToRoom(*lobbyB.second, kr::net::MatchLoaded{.startId = matchStart.startId});
    router.poll(nowMs++);
    REQUIRE(router.phase() == kr::host::RouterPhase::Match);

    auto hostPacer = MatchPacer::forHost(hostSide, host.inbox, *ownLink.first, *ownLink.second);
    GuestSide sideA(remotes, kPeerA);
    GuestSide sideA2(remotes, kPeerARejoined);
    auto pacerA = MatchPacer::forPeer(guestA.inbox, sideA, kHostPeer);
    auto pacerA2 = MatchPacer::forPeer(guestA.inbox, sideA2, kHostPeer);
    auto pacerB = MatchPacer::forPeer(guestB.inbox, *lobbyB.second, kHostPeer);
    kr::net::PeerId peerA = kPeerA;
    Round round{.host = &hostSide,
                .hostEnd = &host,
                .ownSide = ownLink.second.get(),
                .hostPacer = &hostPacer,
                .pollRemotes = [&] { router.poll(nowMs++); },
                .guests = {Guest{.end = &guestA,
                                 .toHost = &sideA,
                                 .pacer = &pacerA,
                                 .receive = [&] { return drainFake(remotes, peerA); }},
                           Guest{.end = &guestB,
                                 .toHost = lobbyB.second.get(),
                                 .pacer = &pacerB,
                                 .receive = [&] { return drainLoopback(*lobbyB.second); }}},
                .hashes = nullptr,
                .expected = &control.hashes};
    std::uint64_t cutRounds = 0;
    bool rejoined = false;
    for (std::uint64_t rounds = 0;
         host.world.tickCount() < kEnd || guestA.world.tickCount() < kEnd || guestB.world.tickCount() < kEnd;
         ++rounds) {
        REQUIRE(rounds < 2 * kEnd);
        Guest& a = round.guests[0];
        if (!rejoined && !a.cut && guestA.world.tickCount() == kCutAt) {
            remotes.feed(kPeerA, kr::net::ReceivedKind::Disconnected, {},
                         kr::net::DisconnectReason::TimedOut);
            a.cut = true;
        } else if (a.cut && ++cutRounds == kCutRounds) {
            // The host has run as far as the gate lets it without guest A.
            CHECK(host.world.tickCount() <= kCutAt + hostSide.scheduler().delay() + 1);
            CHECK(hostSide.slotState(1) == kr::host::SlotState::Away);
            static_cast<void>(drainFake(remotes, kPeerA));
            remotes.feed(kPeerARejoined, kr::net::ReceivedKind::Connected);
            remotes.feedMessage(kPeerARejoined,
                                kr::net::Rejoin{.rejoinKey = rejoinKey, .nextKey = guestA.world.tickCount()});
            sideA2.send(kHostPeer,
                        kr::net::encodeMessage(kr::net::TickDone{.ticks = guestA.world.tickCount()}),
                        kr::net::Lane::Control);
            peerA = kPeerARejoined;
            a.toHost = &sideA2;
            a.pacer = &pacerA2;
            a.cut = false;
            rejoined = true;
        }
        round.step();
        if (rejoined && cutRounds == kCutRounds) {
            CHECK(guestA.rejoinsAccepted == 1);
            CHECK(hostSide.slotState(1) == kr::host::SlotState::Connected);
            ++cutRounds;
        }
    }
    router.poll(nowMs++);
    CHECK(rejoined);
    CHECK_FALSE(hostSide.desynced());
    // The cut was a link lost and won back, never a departure: guest A still holds hand 1.
    CHECK(hostSide.slotState(1) == kr::host::SlotState::Connected);
    CHECK(guestA.rejoinsAccepted == 1);
    // Every tenth tick of the three ends after the save matched the control.
    CHECK(round.compared == 3 * (kEnd - kSaveAt) / 10);
    CHECK(stateHash(host.world) == control.hashes.at(kEnd));
    CHECK(stateHash(guestA.world) == control.hashes.at(kEnd));
    CHECK(stateHash(guestB.world) == control.hashes.at(kEnd));
    std::filesystem::remove_all(dir);
}
