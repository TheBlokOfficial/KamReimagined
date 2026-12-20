#include "../support/fake_transport.hpp"

#include <kr/host/host.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <variant>
#include <vector>

namespace {

    using kr::host::Host;
    using kr::host::SlotState;
    using kr::host::TurnScheduler;
    using kr::testing::FakeTransport;
    namespace net = kr::net;
    namespace sim = kr::sim;

    constexpr net::PeerId kOwner = 1;
    constexpr net::PeerId kGuest = 2;
    constexpr net::PeerId kNewGuest = 3;
    constexpr net::PeerId kOther = 4;

}

TEST_CASE("Host rejoin holds an Away slot until a final drop", "[host][rejoin]") {
    FakeTransport wire;
    Host host(TurnScheduler(2, 0));
    host.addPeer(wire, kOwner, 0);
    host.addPeer(wire, kGuest, 1, true);
    host.setOwner(kOwner);
    CHECK(host.slotState(1) == SlotState::Connected);
    CHECK(host.slotState(2) == SlotState::Left);

    REQUIRE(host.markAway(kGuest));
    CHECK(host.slotState(1) == SlotState::Away);
    CHECK(host.mayRun(2));
    CHECK_FALSE(host.mayRun(3));
    REQUIRE(host.waitedPeers(3).size() == 1);
    CHECK(host.waitedPeers(3).front().peer == kGuest);
    CHECK(host.takeLostPeers().empty());
    // The away player still counts for input delay, and traffic from the dead link cannot open the gate.
    CHECK(host.adjustDelay(1000));
    host.receive(kGuest, net::TickDone{.ticks = 100});
    CHECK_FALSE(host.mayRun(8));
    CHECK(host.adjustDelay(0));
    const auto held = host.seal(3);
    REQUIRE(held.size() == 5);
    for (const auto& turn : held) {
        CHECK(turn.commands.empty());
    }
    REQUIRE(wire.sent.size() == held.size());
    for (const auto& [peer, message] : wire.sent) {
        CHECK(peer == kOwner);
        CHECK(std::holds_alternative<net::TurnBundle>(message));
    }

    REQUIRE(host.peerLost(kGuest));
    CHECK_FALSE(host.peerLost(kGuest));
    CHECK(host.slotState(1) == SlotState::Left);
    CHECK_FALSE(host.rebind(kGuest, kNewGuest, 5));
    CHECK(host.mayRun(3));
    REQUIRE(host.takeLostPeers().size() == 1);
    const auto left = host.seal(4);
    REQUIRE(left.size() == 1);
    REQUIRE(left.front().commands.size() == 1);
    const auto& departure = left.front().commands.front().issued;
    REQUIRE(std::holds_alternative<sim::HandLeft>(departure.command));
    CHECK(std::get<sim::HandLeft>(departure.command).target == 1);
    const auto next = host.seal(5);
    REQUIRE(next.size() == 1);
    CHECK(next.front().commands.empty());
}

TEST_CASE("Host rejoin keeps a bounded turn ring despite an unpaced observer", "[host][rejoin]") {
    FakeTransport wire;
    constexpr std::uint32_t delay = 2;
    Host host(TurnScheduler(delay, 0));
    host.addPeer(wire, kOwner, 0);
    host.addPeer(wire, kGuest, 1, true);
    host.addPeer(wire, kOther, sim::kNoHand);
    constexpr std::uint64_t lastReport = 4;
    for (std::uint64_t tick = 0; tick < lastReport; ++tick) {
        host.seal(tick);
        host.receive(kGuest, net::TickDone{.ticks = tick + 1});
    }
    REQUIRE(host.markAway(kGuest));
    std::uint64_t tick = lastReport;
    do {
        host.seal(tick);
    } while (host.mayRun(tick++));
    CHECK(host.ringLowKey() == lastReport);
    CHECK(host.scheduler().firstOpenKey() - host.ringLowKey() == 2 * delay + 1);

    REQUIRE(host.adjustDelay(10000));
    REQUIRE(host.scheduler().delay() == net::kMaxInputDelay);
    constexpr std::uint64_t capacity = 2 * net::kMaxInputDelay + 1;
    --tick;
    do {
        host.seal(tick);
        CHECK(host.scheduler().firstOpenKey() - host.ringLowKey() <= capacity);
    } while (host.mayRun(tick++));
    CHECK(host.ringLowKey() == lastReport);
    CHECK(host.scheduler().firstOpenKey() - host.ringLowKey() == capacity);
    REQUIRE(host.peerLost(kGuest));
    CHECK(host.ringLowKey() == host.scheduler().firstOpenKey());
}

TEST_CASE("Host rejoin opens the gate when the returning peer already ran every turn", "[host][rejoin]") {
    FakeTransport wire;
    Host host(TurnScheduler(2, 0));
    host.addPeer(wire, kGuest, 1, true);
    for (std::uint64_t tick = 0; tick <= 3; ++tick) {
        host.seal(tick);
    }
    REQUIRE(host.markAway(kGuest));
    REQUIRE_FALSE(host.mayRun(3));
    const std::uint64_t nextKey = host.scheduler().firstOpenKey();
    REQUIRE(host.rebind(kGuest, kNewGuest, nextKey));
    host.resend(kNewGuest, nextKey);
    CHECK(host.mayRun(3));
    CHECK(host.slotState(1) == SlotState::Connected);
    CHECK_FALSE(host.peerLost(kGuest));
}

TEST_CASE("Host rejoin reports the highest intent number even if rejected", "[host][rejoin]") {
    FakeTransport wire;
    Host host;
    host.addPeer(wire, kGuest, 1, true);
    CHECK(host.rebind(kGuest, kNewGuest, 0) == net::kNoSeq);
    host.receive(kNewGuest, net::Intent{.clientSeq = 9, .command = sim::HandLeft{.target = 0}});
    host.receive(kNewGuest, net::Intent{.clientSeq = 7, .command = sim::Surrender{}});
    REQUIRE(host.markAway(kNewGuest));
    host.receive(kNewGuest, net::Intent{.clientSeq = 10, .command = sim::Surrender{}});
    CHECK(host.rebind(kNewGuest, kOther, 0) == 9);
    CHECK(host.scheduler().waiting() == 1);
}

TEST_CASE("Host rejoin refuses keys outside the kept interval", "[host][rejoin]") {
    FakeTransport wire;
    Host host(TurnScheduler(2, 0));
    host.addPeer(wire, kGuest, 1, true);
    host.seal(0);
    host.receive(kGuest, net::TickDone{.ticks = 1});
    REQUIRE(host.markAway(kGuest));
    CHECK_FALSE(host.rebind(kGuest, kNewGuest, 0));
    CHECK_FALSE(host.rebind(kGuest, kNewGuest, host.scheduler().firstOpenKey() + 1));
    CHECK(host.slotState(1) == SlotState::Away);
    CHECK(host.rebind(kGuest, kNewGuest, 1) == net::kNoSeq);
}

TEST_CASE("Host rejoin resends turns with peer acks before its kept match state", "[host][rejoin]") {
    FakeTransport wire;
    Host host(TurnScheduler(2, 0));
    host.addPeer(wire, kOwner, 0);
    host.addPeer(wire, kGuest, 1, true);
    host.addPeer(wire, kOther, 2, true);
    host.setOwner(kOwner);
    host.receive(kOwner, net::Intent{.clientSeq = 7, .command = sim::Surrender{}});
    host.receive(kGuest, net::Intent{.clientSeq = 8, .command = sim::Surrender{}});
    REQUIRE(host.markAway(kGuest));
    host.seal(1);
    std::vector<std::uint8_t> waited{0, 1}; // The owner raised their pause hand.
    host.announceWaiting(waited);
    waited.clear();
    REQUIRE(host.requestSpeed(kOwner, 20));
    host.recordHash(1, 100);
    host.receive(kOther, net::StateHash{.ticks = 1, .hash = 200});
    const auto desyncs = host.takeDesyncs();
    REQUIRE(desyncs.size() == 1);
    wire.sent.clear();

    REQUIRE(host.rebind(kGuest, kNewGuest, 1) == 8);
    host.resend(kNewGuest, 1);
    REQUIRE(wire.sent.size() == 5);
    for (const auto& [peer, message] : wire.sent) {
        CHECK(peer == kNewGuest);
    }
    const auto* empty = std::get_if<net::TurnBundle>(&wire.sent[0].second);
    REQUIRE(empty != nullptr);
    CHECK(empty->key == 1);
    CHECK(empty->ackSeqs.empty());
    const auto* withCommands = std::get_if<net::TurnBundle>(&wire.sent[1].second);
    REQUIRE(withCommands != nullptr);
    CHECK(withCommands->key == 2);
    REQUIRE(withCommands->commands.size() == 2);
    CHECK(withCommands->commands[0].hand == 0);
    CHECK(withCommands->commands[1].hand == 1);
    CHECK(withCommands->ackSeqs == std::vector<std::uint32_t>{net::kNoSeq, 8});
    const auto* waiting = std::get_if<net::Waiting>(&wire.sent[2].second);
    REQUIRE(waiting != nullptr);
    CHECK(waiting->hands == std::vector<std::uint8_t>{0, 1});
    const auto* speed = std::get_if<net::GameSpeed>(&wire.sent[3].second);
    REQUIRE(speed != nullptr);
    CHECK(speed->tenths == 20);
    const auto* desync = std::get_if<net::DesyncNotice>(&wire.sent[4].second);
    REQUIRE(desync != nullptr);
    CHECK(net::encodeMessage(*desync) == net::encodeMessage(desyncs.front()));
}
