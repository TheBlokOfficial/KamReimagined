#include <kr/host/host.hpp>
#include <kr/host/turn_scheduler.hpp>
#include <kr/net/loopback.hpp>
#include <kr/net/message.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <variant>
#include <vector>

namespace {

    using kr::host::SealedTurn;
    using kr::host::TurnScheduler;

    // A command told apart by its value.
    kr::sim::Command mark(std::uint8_t value) {
        return kr::sim::SetWareDistribution{.ware = 0, .house = 0, .value = value};
    }

    std::uint8_t markOf(const kr::sim::Command& command) {
        return std::get<kr::sim::SetWareDistribution>(command).value;
    }

    std::vector<std::uint64_t> keys(const std::vector<SealedTurn>& turns) {
        std::vector<std::uint64_t> result;
        for (const SealedTurn& turn : turns) {
            result.push_back(turn.key);
        }
        return result;
    }

    std::vector<kr::net::TurnBundle> bundles(kr::net::Transport& client) {
        std::vector<kr::net::TurnBundle> result;
        for (const kr::net::Received& received : client.poll()) {
            const auto message = kr::net::decodeMessage(received.bytes);
            REQUIRE(message.has_value());
            REQUIRE(std::holds_alternative<kr::net::TurnBundle>(*message));
            result.push_back(std::get<kr::net::TurnBundle>(*message));
        }
        return result;
    }

}

TEST_CASE("at D = 1 an intent runs in the turn of the next tick, keys without gaps", "[host]") {
    TurnScheduler scheduler(1, 5);
    scheduler.submit(2, 7, mark(1));
    const auto first = scheduler.sealThrough(5);
    REQUIRE(keys(first) == std::vector<std::uint64_t>{5});
    REQUIRE(first[0].commands.size() == 1);
    CHECK(first[0].commands[0].issued.hand == 2);
    CHECK(first[0].commands[0].clientSeq == 7);
    CHECK(keys(scheduler.sealThrough(6)) == std::vector<std::uint64_t>{6});
    CHECK(keys(scheduler.sealThrough(7)) == std::vector<std::uint64_t>{7});
}

TEST_CASE("an intent arriving after its natural turn is sealed goes into S + 1", "[host]") {
    TurnScheduler scheduler(1, 0);
    REQUIRE(keys(scheduler.sealThrough(3)) == std::vector<std::uint64_t>{0, 1, 2, 3});
    scheduler.submit(1, 1, mark(1));
    CHECK(scheduler.sealThrough(3).empty()); // turn 3 is sealed and stays as it was
    CHECK(scheduler.waiting() == 1);
    const auto late = scheduler.sealThrough(4);
    REQUIRE(keys(late) == std::vector<std::uint64_t>{4});
    REQUIRE(late[0].commands.size() == 1);
    CHECK(markOf(late[0].commands[0].issued.command) == 1);
}

TEST_CASE("a growing D seals further ahead, a shrinking one waits for the sealed horizon", "[host]") {
    SECTION("1 -> 3") {
        TurnScheduler scheduler(1, 10);
        REQUIRE(keys(scheduler.sealThrough(10)) == std::vector<std::uint64_t>{10});
        scheduler.setDelay(3);
        scheduler.submit(1, 1, mark(1));
        const auto turns = scheduler.sealThrough(11);
        REQUIRE(keys(turns) == std::vector<std::uint64_t>{11, 12, 13});
        CHECK(turns[0].commands.empty());
        CHECK(turns[1].commands.empty());
        CHECK(turns[2].commands.size() == 1); // max(11 + 3 - 1, S + 1)
    }
    SECTION("3 -> 1") {
        TurnScheduler scheduler(3, 10);
        REQUIRE(keys(scheduler.sealThrough(10)) == std::vector<std::uint64_t>{10, 11, 12});
        scheduler.setDelay(1);
        scheduler.submit(1, 1, mark(1));
        scheduler.submit(1, 2, mark(2));
        CHECK(scheduler.sealThrough(11).empty());
        CHECK(scheduler.sealThrough(12).empty());
        const auto turns = scheduler.sealThrough(13);
        REQUIRE(keys(turns) == std::vector<std::uint64_t>{13});
        REQUIRE(turns[0].commands.size() == 2);
        CHECK(markOf(turns[0].commands[0].issued.command) == 1); // arrival order kept
        CHECK(markOf(turns[0].commands[1].issued.command) == 2);
    }
}

TEST_CASE("held, the scheduler seals nothing; the intents go into the first turn after resuming", "[host]") {
    TurnScheduler scheduler(1, 4);
    REQUIRE(keys(scheduler.sealThrough(4)) == std::vector<std::uint64_t>{4});
    scheduler.setHeld(true);
    scheduler.submit(1, 1, mark(1));
    CHECK(scheduler.sealThrough(5).empty());
    scheduler.submit(1, 2, mark(2));
    scheduler.setHeld(false);
    const auto turns = scheduler.sealThrough(5);
    REQUIRE(keys(turns) == std::vector<std::uint64_t>{5});
    CHECK(turns[0].commands.size() == 2);
}

TEST_CASE("the host stamps the sender's hand, drops terrain edits and acks only the sender", "[host]") {
    auto red = kr::net::makeLoopbackPair(0, 10);
    auto blue = kr::net::makeLoopbackPair(0, 11);
    auto watcher = kr::net::makeLoopbackPair(0, 12);
    kr::host::Host host;
    host.addPeer(*red.first, 10, 2);
    host.addPeer(*blue.first, 11, 3);
    host.addPeer(*watcher.first, 12, kr::sim::kNoHand);

    REQUIRE(
        blue.second->send(0, kr::net::encodeMessage(kr::net::Intent{.clientSeq = 40, .command = mark(5)})));
    REQUIRE(blue.second->send(
        0, kr::net::encodeMessage(kr::net::Intent{.clientSeq = 41, .command = kr::sim::SetVertexHeight{}})));
    REQUIRE(
        watcher.second->send(0, kr::net::encodeMessage(kr::net::Intent{.clientSeq = 1, .command = mark(6)})));
    REQUIRE(red.second->send(0, kr::net::encodeMessage(kr::net::TurnBundle{})));
    REQUIRE(red.second->send(0, std::vector<std::byte>{std::byte{0xFF}}));
    host.poll();
    CHECK(host.dropped() == 4);

    REQUIRE(keys(host.seal(0)) == std::vector<std::uint64_t>{0});
    const auto atBlue = bundles(*blue.second);
    const auto atRed = bundles(*red.second);
    REQUIRE(atBlue.size() == 1);
    REQUIRE(atRed.size() == 1);
    REQUIRE(atBlue[0].commands.size() == 1);
    CHECK(atBlue[0].commands[0].hand == 3);
    CHECK(markOf(atBlue[0].commands[0].command) == 5);
    CHECK(atBlue[0].ackSeqs == std::vector<std::uint32_t>{40});
    CHECK(atRed[0].ackSeqs == std::vector<std::uint32_t>{kr::net::kNoSeq});
    CHECK(bundles(*watcher.second).size() == 1);
}
