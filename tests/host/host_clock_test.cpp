#include <kr/host/host.hpp>
#include <kr/net/loopback.hpp>
#include <kr/net/message.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <utility>
#include <variant>
#include <vector>

namespace {

    using kr::host::Host;
    using kr::host::PauseSource;
    using kr::host::SealedTurn;

    constexpr kr::net::PeerId kOwner = 1;
    constexpr kr::net::PeerId kOther = 2;

    // A world whose hands all play on: no goals decide anything.
    kr::sim::World playingWorld() {
        return kr::sim::World(kr::sim::Terrain(8, 8), 1);
    }

    kr::sim::Command mark(std::uint8_t value) {
        return kr::sim::SetWareDistribution{.ware = 0, .house = 0, .value = value};
    }

    // Each sealed turn as its key and its commands' marks.
    using TurnMarks = std::pair<std::uint64_t, std::vector<std::uint8_t>>;

    std::vector<TurnMarks> marks(const std::vector<SealedTurn>& turns) {
        std::vector<TurnMarks> result;
        for (const SealedTurn& turn : turns) {
            std::vector<std::uint8_t> values;
            for (const kr::host::SealedCommand& command : turn.commands) {
                values.push_back(std::get<kr::sim::SetWareDistribution>(command.issued.command).value);
            }
            result.emplace_back(turn.key, std::move(values));
        }
        return result;
    }

}

TEST_CASE("only the owner pauses or changes the speed; clearing a pause is never refused", "[host]") {
    const kr::sim::World world = playingWorld();
    auto link = kr::net::makeLoopbackPair(0, kOwner);
    Host host;
    host.addPeer(*link.first, kOwner, 0);
    CHECK_FALSE(host.requestPause(kOwner, PauseSource::Key, true, world)); // no owner yet
    host.setOwner(kOwner);
    CHECK_FALSE(host.requestPause(kOther, PauseSource::Key, true, world));
    CHECK_FALSE(host.requestSpeed(kOther, 30));
    CHECK(host.speed() == kr::host::kNormalSpeed);
    CHECK_FALSE(host.paused());

    REQUIRE(host.requestPause(kOwner, PauseSource::Key, true, world));
    CHECK(host.paused(PauseSource::Key));
    CHECK(host.scheduler().held());
    CHECK(host.requestSpeed(kOwner, 30)); // also during the pause
    CHECK(host.speed() == 30);
    CHECK(host.requestPause(kOther, PauseSource::Key, false, world));
    CHECK_FALSE(host.paused());
    CHECK_FALSE(host.scheduler().held());
}

TEST_CASE("the owner's key pause is ungated; results pause needs no other undefeated human, the "
          "hold exactly one human",
          "[host]") {
    const kr::sim::World world = playingWorld();
    auto red = kr::net::makeLoopbackPair(0, kOwner);
    auto blue = kr::net::makeLoopbackPair(0, kOther);
    auto watcher = kr::net::makeLoopbackPair(0, 3);

    SECTION("one human and a peer that only watches") {
        Host host;
        host.addPeer(*red.first, kOwner, 0);
        host.addPeer(*watcher.first, 3, kr::sim::kNoHand);
        host.setOwner(kOwner);
        CHECK(host.requestPause(kOwner, PauseSource::Hold, true, world));
        CHECK(host.requestPause(kOwner, PauseSource::Results, true, world));
        CHECK(host.requestSpeed(kOwner, 20));
        CHECK(host.requestPause(kOwner, PauseSource::Hold, false, world));
        CHECK(host.scheduler().held()); // Results still pauses
        CHECK(host.requestPause(kOwner, PauseSource::Results, false, world));
        CHECK_FALSE(host.scheduler().held());
    }
    SECTION("two humans who both play on") {
        Host host;
        host.addPeer(*red.first, kOwner, 0);
        host.addPeer(*blue.first, kOther, 1);
        host.setOwner(kOwner);
        CHECK_FALSE(host.requestPause(kOwner, PauseSource::Results, true, world));
        CHECK_FALSE(host.requestPause(kOwner, PauseSource::Hold, true, world));
        CHECK(host.requestSpeed(kOwner, 20)); // the speed has no human gate
        CHECK(host.speed() == 20);
        CHECK_FALSE(host.requestSpeed(kOther, 30));
        CHECK(host.speed() == 20);
        // Every peer is told of the change once, and of nothing refused or unchanged.
        CHECK(host.requestSpeed(kOwner, 20));
        for (kr::net::Transport* end : {red.second.get(), blue.second.get()}) {
            const auto received = end->poll();
            REQUIRE(received.size() == 1);
            const auto decoded = kr::net::decodeMessage(received[0].bytes);
            REQUIRE(decoded.has_value());
            const auto* speed = std::get_if<kr::net::GameSpeed>(&*decoded);
            REQUIRE(speed != nullptr);
            CHECK(speed->tenths == 20);
        }
        CHECK_FALSE(host.paused());
        CHECK_FALSE(host.scheduler().held());
    }
    SECTION("a defeated owner reading statistics does not stop a guest who still plays") {
        kr::sim::World decided = playingWorld();
        decided.enqueue(0, kr::sim::Surrender{});
        decided.tick();
        REQUIRE(decided.handOutcome(0) == kr::sim::HandOutcome::Lost);
        Host host;
        host.addPeer(*red.first, kOwner, 0);
        host.addPeer(*blue.first, kOther, 1);
        host.setOwner(kOwner);
        CHECK_FALSE(host.requestPause(kOwner, PauseSource::Results, true, decided));
        CHECK_FALSE(host.scheduler().held());
        decided.enqueue(1, kr::sim::Surrender{});
        decided.tick();
        CHECK(host.requestPause(kOwner, PauseSource::Results, true, decided)); // nobody plays on
        CHECK(host.scheduler().held());
    }
    SECTION("the owner's pause stops the turn gate for every peer, a guest's request is refused") {
        Host host;
        host.addPeer(*red.first, kOwner, 0);
        host.addPeer(*blue.first, kOther, 1);
        host.setOwner(kOwner);
        CHECK_FALSE(host.requestPause(kOther, PauseSource::Key, true, world));
        CHECK_FALSE(host.scheduler().held());
        CHECK(host.requestPause(kOwner, PauseSource::Key, true, world));
        CHECK(host.scheduler().held());
        CHECK(host.requestPause(kOwner, PauseSource::Key, false, world));
        CHECK_FALSE(host.scheduler().held());
    }
}

TEST_CASE("a seal for a save during a pause takes the waiting intents and keeps the hold", "[host]") {
    const kr::sim::World world = playingWorld();
    auto link = kr::net::makeLoopbackPair(0, kOwner);
    Host host(kr::host::TurnScheduler(1, 4));
    host.addPeer(*link.first, kOwner, 2);
    host.setOwner(kOwner);
    REQUIRE(host.seal(4).size() == 1);
    REQUIRE(host.requestPause(kOwner, PauseSource::Key, true, world));
    host.scheduler().submit(2, 1, mark(1));
    host.scheduler().submit(2, 2, mark(2));
    CHECK(host.seal(5).empty());
    CHECK(host.scheduler().waiting() == 2);

    const auto saved = host.sealNow(5);
    CHECK(marks(saved) == std::vector<TurnMarks>{{5, {1, 2}}});
    CHECK(host.scheduler().held());
    CHECK(host.scheduler().waiting() == 0);

    host.scheduler().submit(2, 3, mark(3));
    CHECK(host.seal(6).empty());
    REQUIRE(host.requestPause(kOwner, PauseSource::Key, false, world));
    CHECK(host.seal(5).empty()); // turn 5 stays as sealed for the save
    CHECK(marks(host.seal(6)) == std::vector<TurnMarks>{{6, {3}}});
}

TEST_CASE("a pause between ticks leaves the sealed turns and the bundles as without it", "[host]") {
    // Ticks 0..5; before each tick the player's intents of that frame arrive, then the turn of the tick is
    // sealed. The paused run pauses after tick 2, takes intents and seal attempts during the pause, and
    // resumes before tick 3; no tick runs meanwhile, as the session never ticks a paused match.
    const kr::sim::World world = playingWorld();
    const auto run = [&world](bool withPause) {
        auto link = kr::net::makeLoopbackPair(0, kOwner);
        Host host;
        host.addPeer(*link.first, kOwner, 0);
        host.setOwner(kOwner);
        std::vector<TurnMarks> sealed;
        for (std::uint64_t tick = 0; tick < 6; ++tick) {
            if (withPause && tick == 3) {
                REQUIRE(host.requestPause(kOwner, PauseSource::Key, true, world));
                REQUIRE(link.second->send(
                    0, kr::net::encodeMessage(kr::net::Intent{.clientSeq = 30, .command = mark(30)})));
                host.poll();
                CHECK(host.seal(tick).empty());
                REQUIRE(link.second->send(
                    0, kr::net::encodeMessage(kr::net::Intent{.clientSeq = 31, .command = mark(31)})));
                REQUIRE(host.requestPause(kOwner, PauseSource::Key, false, world));
            } else if (tick == 3) {
                REQUIRE(link.second->send(
                    0, kr::net::encodeMessage(kr::net::Intent{.clientSeq = 30, .command = mark(30)})));
                REQUIRE(link.second->send(
                    0, kr::net::encodeMessage(kr::net::Intent{.clientSeq = 31, .command = mark(31)})));
            }
            if (tick == 1 || tick == 4) {
                const auto value = static_cast<std::uint8_t>(tick);
                REQUIRE(link.second->send(
                    0, kr::net::encodeMessage(kr::net::Intent{.clientSeq = value, .command = mark(value)})));
            }
            host.poll();
            const auto turns = marks(host.seal(tick));
            sealed.insert(sealed.end(), turns.begin(), turns.end());
        }
        std::vector<std::vector<std::byte>> bundles;
        for (const kr::net::Received& received : link.second->poll()) {
            bundles.push_back(received.bytes);
        }
        return std::pair{sealed, bundles};
    };
    const auto plain = run(false);
    const auto paused = run(true);
    REQUIRE(plain.first.size() == 6);
    CHECK(plain.first[3] == TurnMarks{3, {30, 31}});
    CHECK(paused.first == plain.first);
    CHECK(paused.second == plain.second);
}
