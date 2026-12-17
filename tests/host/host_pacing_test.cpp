#include <kr/host/host.hpp>
#include <kr/net/loopback.hpp>
#include <kr/net/message.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <variant>
#include <vector>

namespace {

    using kr::host::Host;

    constexpr kr::net::PeerId kOwner = 1;
    constexpr kr::net::PeerId kRed = 2;
    constexpr kr::net::PeerId kBlue = 3;
    constexpr kr::net::PeerId kWatcher = 4;

    kr::net::Message tickDone(std::uint64_t ticks) {
        return kr::net::TickDone{.ticks = ticks};
    }

    kr::net::Message intent(std::uint32_t seq) {
        return kr::net::Intent{.clientSeq = seq,
                               .command = kr::sim::SetWareDistribution{.ware = 0, .house = 0, .value = 1}};
    }

}

// docs/design/network-session.md section 5, P1: the host runs tick t only when every remote human reported at
// least t - D ticks done; its own player beside it and a peer that only watches never hold it.
TEST_CASE("mayRun waits for the TickDone of every paced peer and of no other", "[host][pacing]") {
    auto owner = kr::net::makeLoopbackPair(0, kOwner);
    auto red = kr::net::makeLoopbackPair(0, kRed);
    auto blue = kr::net::makeLoopbackPair(0, kBlue);
    auto watcher = kr::net::makeLoopbackPair(0, kWatcher);
    Host host(kr::host::TurnScheduler(2, 0));
    host.addPeer(*owner.first, kOwner, 0);
    host.addPeer(*red.first, kRed, 1, true);
    host.addPeer(*blue.first, kBlue, 2, true);
    host.addPeer(*watcher.first, kWatcher, kr::sim::kNoHand);

    // Nobody reported yet: the first D + 1 ticks (0..D) may run, the one after waits.
    CHECK(host.mayRun(0));
    CHECK(host.mayRun(2));
    CHECK_FALSE(host.mayRun(3));

    host.receive(kRed, tickDone(1));
    CHECK_FALSE(host.mayRun(3)); // blue has not reported
    host.receive(kOwner, tickDone(50));
    host.receive(kWatcher, tickDone(50));
    CHECK(host.dropped() == 2); // only paced peers report
    CHECK_FALSE(host.mayRun(3));

    REQUIRE(blue.second->send(0, kr::net::encodeMessage(kr::net::TickDone{.ticks = 1})));
    host.poll(*blue.first);
    CHECK(host.mayRun(3));
    CHECK_FALSE(host.mayRun(4));

    host.receive(kRed, tickDone(5));
    host.receive(kBlue, tickDone(4));
    host.receive(kBlue, tickDone(2)); // a late, lower report never lowers the mark
    CHECK(host.mayRun(6));
    CHECK_FALSE(host.mayRun(7));
    CHECK(host.dropped() == 2);
}

TEST_CASE("waitedPeers lists the paced peers behind, exactly when mayRun is closed", "[host][pacing]") {
    auto owner = kr::net::makeLoopbackPair(0, kOwner);
    auto red = kr::net::makeLoopbackPair(0, kRed);
    auto blue = kr::net::makeLoopbackPair(0, kBlue);
    auto watcher = kr::net::makeLoopbackPair(0, kWatcher);
    Host host(kr::host::TurnScheduler(2, 0));
    host.addPeer(*owner.first, kOwner, 0);
    host.addPeer(*red.first, kRed, 1, true);
    host.addPeer(*blue.first, kBlue, 2, true);
    host.addPeer(*watcher.first, kWatcher, kr::sim::kNoHand);

    CHECK(host.waitedPeers(2).empty());
    auto waited = host.waitedPeers(3);
    REQUIRE(waited.size() == 2);
    CHECK(waited[0].hand == 1);
    CHECK(waited[1].hand == 2);

    host.receive(kRed, tickDone(1));
    waited = host.waitedPeers(3);
    REQUIRE(waited.size() == 1);
    CHECK(waited[0].peer == kBlue);
    CHECK_FALSE(host.mayRun(3));

    CHECK(host.peerLost(kBlue));
    CHECK(host.waitedPeers(3).empty());
    CHECK(host.mayRun(3));
}

TEST_CASE("without paced peers mayRun never closes", "[host][pacing]") {
    auto owner = kr::net::makeLoopbackPair(0, kOwner);
    Host host(kr::host::TurnScheduler(2, 0));
    host.addPeer(*owner.first, kOwner, 0);
    CHECK(host.mayRun(0));
    CHECK(host.mayRun(1'000'000));
}

// A match with nobody remote keeps the D it was built with, the solo D of 1 included, whatever RTT or speed
// comes; once a remote human was there, the last human alone falls back to the minimum.
TEST_CASE("adjustDelay leaves a match without paced peers alone and follows the humans still in it",
          "[host][pacing]") {
    auto owner = kr::net::makeLoopbackPair(0, kOwner);
    Host solo(kr::host::TurnScheduler(1, 0));
    solo.addPeer(*owner.first, kOwner, 0);
    solo.setSpeed(30);
    CHECK_FALSE(solo.adjustDelay(5000));
    CHECK(solo.scheduler().delay() == 1);

    auto red = kr::net::makeLoopbackPair(0, kRed);
    Host host(kr::host::TurnScheduler(2, 0));
    host.addPeer(*owner.first, kOwner, 0);
    host.addPeer(*red.first, kRed, 1, true);
    CHECK(host.adjustDelay(1000));
    CHECK(host.scheduler().delay() == 7);
    REQUIRE(host.peerLost(kRed));
    CHECK(host.adjustDelay(1000));
    CHECK(host.scheduler().delay() == 2);
}

// docs/design/network-session.md section 6: a lost peer leaves the pacing and the others play on; its hand is
// not defeated, only reported by one HandLeft the host seals after the commands it already had, sent to every
// peer still in the match. The lost peer stops counting as a human at once, so the gates open for the last
// human still in the match, though its hand stays Playing.
TEST_CASE("a lost peer frees the gate, is reported once and its hand is left once", "[host][pacing]") {
    const kr::sim::World world(kr::sim::Terrain(8, 8), 1);
    auto owner = kr::net::makeLoopbackPair(0, kOwner);
    auto red = kr::net::makeLoopbackPair(0, kRed);
    auto blue = kr::net::makeLoopbackPair(0, kBlue);
    Host host(kr::host::TurnScheduler(2, 0));
    host.addPeer(*owner.first, kOwner, 0);
    host.addPeer(*red.first, kRed, 1, true);
    host.addPeer(*blue.first, kBlue, 2, true);
    host.setOwner(kOwner);
    host.receive(kRed, tickDone(8));
    host.receive(kBlue, intent(7)); // sent before the loss: it still plays
    CHECK_FALSE(host.mayRun(3));

    CHECK(host.peerLost(kBlue));
    CHECK_FALSE(host.peerLost(kBlue));
    CHECK_FALSE(host.peerLost(99));
    const std::vector<kr::host::LostPeer> lost = host.takeLostPeers();
    REQUIRE(lost.size() == 1);
    CHECK(lost[0].peer == kBlue);
    CHECK(lost[0].hand == 2);
    CHECK(host.takeLostPeers().empty());

    CHECK(host.mayRun(10));
    CHECK_FALSE(host.mayRun(11)); // red still paces

    host.receive(kBlue, intent(8));
    host.receive(kBlue, tickDone(100));
    CHECK(host.dropped() == 2);
    CHECK_FALSE(host.mayRun(11));

    const std::vector<kr::host::SealedTurn> sealed = host.seal(0);
    REQUIRE(sealed.size() == 2);
    // The intent from before the loss, then the departure; nothing the peer sent after it.
    REQUIRE(sealed[1].commands.size() == 2);
    CHECK(sealed[1].commands[0].issued.hand == 2);
    const kr::sim::IssuedCommand& left = sealed[1].commands[1].issued;
    CHECK(left.hand == kr::sim::kNoHand);
    REQUIRE(std::holds_alternative<kr::sim::HandLeft>(left.command));
    CHECK(std::get<kr::sim::HandLeft>(left.command).target == 2);
    CHECK(sealed[1].commands[1].clientSeq == kr::net::kNoSeq);
    CHECK(owner.second->poll().size() == 2);
    CHECK(red.second->poll().size() == 2);
    CHECK(blue.second->poll().empty());

    // Red still plays, so the owner is not the last human.
    CHECK(host.multiplayer());
    CHECK(host.requestSpeed(kOwner, 20)); // the speed has no human gate
    CHECK_FALSE(host.requestPause(kOwner, kr::host::PauseSource::Results, true, world));
    CHECK_FALSE(host.requestPause(kOwner, kr::host::PauseSource::Hold, true, world));

    // Red leaves too: both hands stay Playing, yet the owner is the last human in the match. The match stays
    // a multiplayer one, so the departures are still shown.
    CHECK(host.peerLost(kRed));
    REQUIRE(world.handOutcome(1) == kr::sim::HandOutcome::Playing);
    REQUIRE(world.handOutcome(2) == kr::sim::HandOutcome::Playing);
    CHECK(host.multiplayer());
    CHECK(host.requestSpeed(kOwner, 20));
    CHECK(host.requestPause(kOwner, kr::host::PauseSource::Key, true, world));
    CHECK(host.requestPause(kOwner, kr::host::PauseSource::Hold, true, world));
}

// ADR-0044: a quitting guest sends Surrender, then its link closes; both land in one turn, the surrender
// first, so every machine shows "was defeated!" before "has quit".
TEST_CASE("a Surrender sent before the link closes is sealed before the hand's departure", "[host]") {
    auto red = kr::net::makeLoopbackPair(0, kRed);
    Host host(kr::host::TurnScheduler(1, 0));
    host.addPeer(*red.first, kRed, 1, true);

    host.receive(kRed, kr::net::Intent{.clientSeq = 1, .command = kr::sim::Surrender{}});
    CHECK(host.peerLost(kRed));
    const std::vector<kr::host::SealedTurn> sealed = host.seal(0);
    REQUIRE(sealed.size() == 1);
    REQUIRE(sealed[0].commands.size() == 2);
    CHECK(std::holds_alternative<kr::sim::Surrender>(sealed[0].commands[0].issued.command));
    CHECK(sealed[0].commands[0].issued.hand == 1);
    REQUIRE(std::holds_alternative<kr::sim::HandLeft>(sealed[0].commands[1].issued.command));
    CHECK(std::get<kr::sim::HandLeft>(sealed[0].commands[1].issued.command).target == 1);
}

// docs/design/multiplayer.md: only the host reports a hand as left; a peer's or a controller's HandLeft is
// dropped, and losing a peer that only watched seals nothing. A Surrender is the player's own: sealed under
// the hand the host stamps on the peer, never one the message could name.
TEST_CASE("a HandLeft from a peer or a controller is dropped, a peer's Surrender is sealed with its hand",
          "[host]") {
    auto red = kr::net::makeLoopbackPair(0, kRed);
    auto watcher = kr::net::makeLoopbackPair(0, kWatcher);
    Host host(kr::host::TurnScheduler(1, 0));
    host.addPeer(*red.first, kRed, 1, true);
    host.addPeer(*watcher.first, kWatcher, kr::sim::kNoHand);

    host.receive(kRed, kr::net::Intent{.clientSeq = 1, .command = kr::sim::HandLeft{.target = 0}});
    host.submitController({.hand = 3, .command = kr::sim::HandLeft{.target = 1}});
    CHECK(host.dropped() == 2);
    CHECK(host.peerLost(kWatcher));
    CHECK(host.scheduler().waiting() == 0);

    host.receive(kRed, kr::net::Intent{.clientSeq = 2, .command = kr::sim::Surrender{}});
    CHECK(host.dropped() == 2);
    const std::vector<kr::host::SealedTurn> sealed = host.seal(0);
    REQUIRE(sealed.size() == 1);
    REQUIRE(sealed[0].commands.size() == 1);
    CHECK(sealed[0].commands[0].issued.hand == 1);
    CHECK(sealed[0].commands[0].clientSeq == 2);
    CHECK(std::holds_alternative<kr::sim::Surrender>(sealed[0].commands[0].issued.command));
}
