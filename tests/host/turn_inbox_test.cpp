#include <kr/host/turn_inbox.hpp>
#include <kr/net/loopback.hpp>
#include <kr/net/message.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <variant>
#include <vector>

namespace {

    using kr::host::TurnInbox;
    using kr::net::TurnBundle;

    // A bundle of one command told apart by `value`.
    TurnBundle bundle(std::uint64_t key, std::uint8_t value) {
        return {
            .key = key,
            .commands = {{.hand = 0,
                          .command = kr::sim::SetWareDistribution{.ware = 0, .house = 0, .value = value}}},
            .ackSeqs = {kr::net::kNoSeq}};
    }

    std::uint8_t markOf(const TurnBundle& bundle) {
        return std::get<kr::sim::SetWareDistribution>(bundle.commands.at(0).command).value;
    }

}

TEST_CASE("a bundle arriving ahead of its key waits; its tick is not ready before the earlier turn",
          "[host]") {
    TurnInbox inbox(5);
    REQUIRE(inbox.push(bundle(6, 60)));
    CHECK_FALSE(inbox.ready(5)); // turn 5 has not arrived, so tick 5 must not run
    CHECK_FALSE(inbox.ready(6)); // and tick 6 cannot run before tick 5
    CHECK_FALSE(inbox.take(5).has_value());
    CHECK_FALSE(inbox.take(6).has_value()); // a turn is never taken ahead of its tick

    REQUIRE(inbox.push(bundle(5, 50)));
    REQUIRE(inbox.ready(5));
    const auto first = inbox.take(5);
    REQUIRE(first.has_value());
    CHECK(markOf(*first) == 50);
    CHECK(inbox.nextKey() == 6);
    REQUIRE(inbox.ready(6));
    const auto second = inbox.take(6);
    REQUIRE(second.has_value());
    CHECK(markOf(*second) == 60);
    CHECK(inbox.kept() == 0);
    CHECK_FALSE(inbox.ready(7));
}

TEST_CASE("the inbox refuses a duplicate key and a turn already taken", "[host]") {
    TurnInbox inbox(3);
    REQUIRE(inbox.push(bundle(3, 1)));
    CHECK_FALSE(inbox.push(bundle(3, 2))); // a sealed turn never changes
    const auto taken = inbox.take(3);
    REQUIRE(taken.has_value());
    CHECK(markOf(*taken) == 1);
    CHECK_FALSE(inbox.push(bundle(3, 3)));
    CHECK_FALSE(inbox.push(bundle(2, 4)));
    CHECK(inbox.kept() == 0);
}

TEST_CASE("after a load the tick of the saved turn runs without a bundle", "[host]") {
    // The save sealed turn 8 into the world's queue, so the loaded end starts at key 9.
    TurnInbox inbox(9);
    CHECK(inbox.ready(8));
    CHECK_FALSE(inbox.take(8).has_value()); // its commands are already in the queue
    CHECK_FALSE(inbox.ready(9));
    CHECK_FALSE(inbox.push(bundle(8, 1)));
}

TEST_CASE("the inbox takes the bundles from a transport and drops anything else", "[host]") {
    auto link = kr::net::makeLoopbackPair(0, 1);
    REQUIRE(link.first->send(1, kr::net::encodeMessage(bundle(1, 10))));
    REQUIRE(link.first->send(1, kr::net::encodeMessage(bundle(0, 0))));
    REQUIRE(link.first->send(1, kr::net::encodeMessage(bundle(0, 5))));
    REQUIRE(link.first->send(1, kr::net::encodeMessage(kr::net::Intent{.clientSeq = 1, .command = {}})));
    REQUIRE(link.first->send(1, std::vector<std::byte>{std::byte{0xFF}}));
    TurnInbox inbox;
    CHECK(inbox.receive(*link.second) == 3);
    CHECK(inbox.kept() == 2);
    const auto first = inbox.take(0);
    REQUIRE(first.has_value());
    CHECK(markOf(*first) == 0);
    const auto second = inbox.take(1);
    REQUIRE(second.has_value());
    CHECK(markOf(*second) == 10);
}
