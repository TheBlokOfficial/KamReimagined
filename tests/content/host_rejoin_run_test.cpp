#include "fake_transport.hpp"
#include "rejoin_key_source.hpp"
#include "scenario_support.hpp"

#include <kr/content/command_loop.hpp>
#include <kr/host/peer_router.hpp>
#include <kr/host/turn_inbox.hpp>
#include <kr/net/loopback.hpp>
#include <kr/sim/command_codec.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace {

    using namespace kr;

    constexpr net::PeerId kLocal = 1;
    constexpr net::PeerId kOriginalGuest = 2;
    constexpr std::uint8_t kGuestHand = 0;
    constexpr std::uint64_t kEndTick = 60;

    struct WorldEnd {
        content::Scenario scenario = content::testing::loadTestScenario("school_queue_vocabulary");
        host::TurnInbox inbox{0};
        std::vector<content::CommandLogEntry> log;
        std::vector<std::uint64_t> hashes;

        std::uint64_t ticks() const { return scenario.world.tickCount(); }

        std::optional<std::uint64_t> step(const net::TurnBundle& turn) {
            const content::CommandTick sources{.preTick =
                                                   [&turn](sim::World& world) {
                                                       for (const sim::IssuedCommand& issued :
                                                            turn.commands) {
                                                           world.enqueue(issued.hand, issued.command);
                                                       }
                                                   },
                                               .log = &log,
                                               .observe = {},
                                               .controllers = {}};
            content::runCommandTick(scenario.world, sources);
            if (ticks() % 10 == 0) {
                hashes.push_back(content::testing::stateHash(scenario.world));
                return hashes.back();
            }
            return std::nullopt;
        }
    };

    struct RejoinRun {
        RejoinRun() {
            room.acceptAnyBuild();
            router.addEndpoint(wire);
            for (const net::PeerId id : {kLocal, guestPeer}) {
                wire.feed(id, net::ReceivedKind::Connected);
            }
            wire.feedMessage(kLocal, net::LobbyJoin{.name = "Host"});
            wire.feedMessage(guestPeer, net::LobbyJoin{.name = "Guest"});
            wire.feedMessage(
                kLocal, net::LobbyRequest{.kind = net::LobbyRequestKind::SetMap, .value = 7, .text = "Test"});
            wire.feedMessage(
                guestPeer,
                net::LobbyRequest{.kind = net::LobbyRequestKind::SetLocation, .row = 1, .value = kGuestHand});
            wire.feedMessage(
                guestPeer, net::LobbyRequest{.kind = net::LobbyRequestKind::SetReady, .row = 1, .value = 1});
            wire.feedMessage(kLocal, net::LobbyRequest{.kind = net::LobbyRequestKind::Start});
            poll();
            REQUIRE(router.phase() == host::RouterPhase::Start);
            const auto joined = wire.sentOf<net::JoinAccepted>();
            REQUIRE(joined.size() == 1);
            REQUIRE(joined.front().peer == guestPeer);
            key = joined.front().rejoinKey;
            const auto& start = *room.matchStart();
            REQUIRE(start.slots[1].hand == kGuestHand);
            REQUIRE(start.inputDelay == host.scheduler().delay());
            host.addPeer(*local.first, kLocal, start.slots[0].hand);
            REQUIRE(router.startMatch(host, net::MatchSnapshot{.mapKey = "Test", .mapHash = 7}));
            wire.feedMessage(guestPeer, net::MatchLoaded{.startId = start.startId});
            poll();
            REQUIRE(router.phase() == host::RouterPhase::Match);
            wire.sent.clear();
        }

        void poll() { router.poll(++nowMs); }

        void issue(bool delivered) {
            const auto seq = static_cast<std::uint32_t>(issued.size());
            const sim::SetWareDistribution command{
                .ware = 0, .house = 0, .value = static_cast<std::uint8_t>(seq + 1)};
            issued.push_back(command.value);
            const auto& intent = inFlight.emplace_back(net::Intent{.clientSeq = seq, .command = command});
            if (delivered) {
                wire.feedMessage(guestPeer, intent);
                poll();
            }
        }

        bool stepHost() {
            static_cast<void>(host.seal(authority.ticks()));
            REQUIRE(authority.inbox.receive(*local.second) == 0);
            if (!host.mayRun(authority.ticks())) {
                return false;
            }
            const auto turn = authority.inbox.take(authority.ticks());
            REQUIRE(turn);
            if (const auto hash = authority.step(*turn)) {
                host.recordHash(authority.ticks(), *hash);
            }
            return true;
        }

        void takeGuestTurns() {
            for (auto& [peer, message] : std::exchange(wire.sent, {})) {
                if (auto* turn = std::get_if<net::TurnBundle>(&message);
                    peer == guestPeer && turn != nullptr) {
                    static_cast<void>(guest.inbox.push(std::move(*turn)));
                }
            }
        }

        void stepGuest(std::uint64_t through, bool report) {
            while (guest.ticks() < through) {
                const auto turn = guest.inbox.take(guest.ticks());
                REQUIRE(turn);
                for (const auto seq : turn->ackSeqs) {
                    std::erase_if(inFlight,
                                  [seq](const net::Intent& intent) { return intent.clientSeq == seq; });
                }
                const auto hash = guest.step(*turn);
                if (report) {
                    wire.feedMessage(guestPeer, net::TickDone{.ticks = guest.ticks()});
                    if (hash) {
                        wire.feedMessage(guestPeer, net::StateHash{.ticks = guest.ticks(), .hash = *hash});
                    }
                }
            }
            poll();
        }

        void runTo(std::uint64_t tick) {
            while (authority.ticks() < tick) {
                REQUIRE(stepHost());
                takeGuestTurns();
                stepGuest(authority.ticks(), true);
            }
        }

        void runToGate() {
            for (std::uint64_t tick = 0; tick <= net::kMaxInputDelay; ++tick) {
                if (!stepHost()) {
                    return;
                }
            }
            FAIL("the host advanced past the guest's turn gate");
        }

        void cutAndReturn(bool gated, bool noIntentsReceived) {
            issue(!noIntentsReceived);
            REQUIRE(stepHost());
            if (gated) {
                runToGate();
                takeGuestTurns();
                stepGuest(host.scheduler().firstOpenKey(), false);
            } else {
                // Lose the sealed turn and its ack in transit from the host, along with a newer intent
                // travelling toward it. The guest still holds its own copies of both intents.
                REQUIRE_FALSE(wire.sentOf<net::TurnBundle>().empty());
            }
            issue(false);
            wire.sent.clear();
            wire.feed(guestPeer, net::ReceivedKind::Disconnected, {}, net::DisconnectReason::TimedOut);
            poll();
            REQUIRE(host.slotState(kGuestHand) == host::SlotState::Away);
            runToGate();
            CHECK(wire.sentOf<net::TurnBundle>().empty());
            CHECK(host.takeLostPeers().empty());

            const std::uint64_t nextKey = guest.inbox.nextKey();
            ++guestPeer;
            wire.feed(guestPeer, net::ReceivedKind::Connected);
            wire.feedMessage(guestPeer, net::Rejoin{.rejoinKey = key, .nextKey = nextKey});
            poll();
            REQUIRE(host.slotState(kGuestHand) == host::SlotState::Connected);
            REQUIRE_FALSE(wire.sent.empty());
            REQUIRE(wire.sent.front().first == guestPeer);
            const auto* accepted = std::get_if<net::RejoinAccepted>(&wire.sent.front().second);
            REQUIRE(accepted != nullptr);
            CHECK(accepted->peer == guestPeer);
            const auto lastSeq =
                noIntentsReceived ? net::kNoSeq : static_cast<std::uint32_t>(issued.size() - 2);
            CHECK(accepted->lastIntentSeq == lastSeq);
            const auto bundles = wire.sentOf<net::TurnBundle>();
            if (gated) {
                CHECK(bundles.empty());
                CHECK(host.mayRun(authority.ticks()));
            } else {
                REQUIRE_FALSE(bundles.empty());
                CHECK(bundles.front().key == nextKey);
                CHECK(bundles.back().key + 1 == host.scheduler().firstOpenKey());
            }
            for (const auto& intent : inFlight) {
                if (accepted->lastIntentSeq == net::kNoSeq || intent.clientSeq > accepted->lastIntentSeq) {
                    wire.feedMessage(guestPeer, intent);
                }
            }
            takeGuestTurns();
            stepGuest(authority.ticks(), true);
            REQUIRE(host.mayRun(authority.ticks()));
        }

        void verify() const {
            REQUIRE(authority.hashes.size() == kEndTick / 10);
            CHECK(guest.hashes == authority.hashes);
            CHECK(guest.log == authority.log);
            CHECK(inFlight.empty());
            CHECK_FALSE(host.desynced());
            std::vector<std::uint8_t> applied;
            for (const auto& entry : authority.log) {
                const auto commands = sim::decodeCommands(entry.commands);
                REQUIRE(commands);
                for (const auto& command : *commands) {
                    if (command.hand == kGuestHand) {
                        applied.push_back(std::get<sim::SetWareDistribution>(command.command).value);
                    }
                }
            }
            CHECK(applied == issued);
        }

        WorldEnd authority;
        WorldEnd guest;
        testing::FakeTransport wire;
        net::LoopbackPair local = net::makeLoopbackPair(0, kLocal);
        host::LobbyRoom room{
            kLocal, [](std::string_view) { return host::LobbyMap{.hash = 7, .humanLocations = {0, 1}}; }, 1,
            testing::testRejoinKeys()};
        host::PeerRouter router{room, kLocal};
        host::Host host{host::TurnScheduler(net::kMinInputDelay, 0)};
        net::PeerId guestPeer = kOriginalGuest;
        std::uint64_t nowMs = 0;
        std::uint64_t key = 0;
        std::vector<net::Intent> inFlight;
        std::vector<std::uint8_t> issued;
    };

}

TEST_CASE("a cut and rejoin preserves lockstep and applies guest intents once", "[content][host]") {
    RejoinRun run;
    run.runTo(16);
    SECTION("turns and intents in flight") {
        run.cutAndReturn(false, false);
    }
    SECTION("the input delay grows between two cuts") {
        run.cutAndReturn(false, false);
        run.runTo(32);
        REQUIRE(run.host.adjustDelay(1000));
        run.runTo(38);
        run.cutAndReturn(false, false);
    }
    SECTION("the host is gated and every sealed turn was delivered") {
        run.cutAndReturn(true, false);
    }
    SECTION("the host had received no guest intent") {
        run.cutAndReturn(false, true);
    }
    run.runTo(kEndTick);
    run.verify();
}

// A guest's save takes the turn of its tick into the world before the tick runs; a guest that then loses
// its link rejoins with the tick it ran, so the host stays no more than D ticks ahead.
TEST_CASE("a guest that took its due turn for a save rejoins at the tick it ran", "[content][host]") {
    RejoinRun run;
    run.runTo(16);
    run.runToGate();
    run.takeGuestTurns();
    const std::uint64_t ran = run.guest.ticks();
    const std::optional<net::TurnBundle> held = run.guest.inbox.take(ran);
    REQUIRE(held);
    run.wire.feed(run.guestPeer, net::ReceivedKind::Disconnected, {}, net::DisconnectReason::TimedOut);
    run.poll();
    REQUIRE(run.host.slotState(kGuestHand) == host::SlotState::Away);

    ++run.guestPeer;
    run.wire.feed(run.guestPeer, net::ReceivedKind::Connected);
    run.wire.feedMessage(run.guestPeer, net::Rejoin{.rejoinKey = run.key, .nextKey = ran});
    run.wire.feedMessage(run.guestPeer, net::TickDone{.ticks = ran});
    run.poll();
    REQUIRE(run.host.slotState(kGuestHand) == host::SlotState::Connected);
    const auto resent = run.wire.sentOf<net::TurnBundle>();
    REQUIRE_FALSE(resent.empty());
    CHECK(resent.front().key == ran);
    CHECK_FALSE(run.guest.inbox.push(resent.front())); // already taken by the save
    run.takeGuestTurns();
    // The gate still stands where the guest's own reports put it, the last tick it lets the host run.
    CHECK(run.authority.ticks() == ran + run.host.scheduler().delay() + 1);
    CHECK_FALSE(run.host.mayRun(run.authority.ticks()));

    static_cast<void>(run.guest.step(*held));
    run.wire.feedMessage(run.guestPeer, net::TickDone{.ticks = run.guest.ticks()});
    run.stepGuest(run.authority.ticks(), true);
    REQUIRE(run.host.mayRun(run.authority.ticks()));
    run.runTo(kEndTick);
    run.verify();
}
