#include "../support/fake_transport.hpp"

#include <kr/host/host.hpp>
#include <kr/host/return_vote.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <numeric>
#include <optional>
#include <vector>

namespace {

    using kr::host::Host;
    using kr::host::kReturnVoteWindowMs;
    using kr::host::ReturnVote;
    using kr::host::TurnScheduler;
    using kr::net::VoteOutcome;
    using kr::testing::FakeTransport;
    namespace net = kr::net;

    std::vector<std::uint8_t> hands(std::uint8_t count) {
        std::vector<std::uint8_t> result(count);
        std::iota(result.begin(), result.end(), std::uint8_t{0});
        return result;
    }

}

TEST_CASE("a return vote needs more than half of the electorate", "[host][vote]") {
    const std::uint8_t expected[] = {1, 2, 2, 3, 3, 4, 4, 5};
    for (std::uint8_t total = 1; total <= 8; ++total) {
        ReturnVote vote;
        const auto electorate = hands(total);
        std::optional<net::VoteState> last;
        std::uint8_t casts = 0;
        for (const std::uint8_t hand : electorate) {
            ++casts;
            last = vote.cast(hand, electorate, 0);
            REQUIRE(last.has_value());
            if (last->outcome == VoteOutcome::Passed) {
                break;
            }
            CHECK(last->needMore == expected[total - 1] - casts);
        }
        CHECK(casts == expected[total - 1]);
        CHECK(last->outcome == VoteOutcome::Passed);
        CHECK(last->needMore == 0);
        CHECK_FALSE(vote.open());
    }
}

TEST_CASE("a vote from outside the electorate or a second one is ignored", "[host][vote]") {
    ReturnVote vote;
    const auto electorate = hands(4);
    CHECK_FALSE(vote.cast(9, electorate, 0).has_value());
    REQUIRE(vote.cast(1, electorate, 0).has_value());
    CHECK_FALSE(vote.cast(1, electorate, 5000).has_value());
    // The ignored repeat did not move the deadline.
    CHECK(vote.update(kReturnVoteWindowMs).has_value());
}

TEST_CASE("a return vote expires 60 s after the latest yes and clears its votes", "[host][vote]") {
    ReturnVote vote;
    const auto electorate = hands(4);
    REQUIRE(vote.cast(0, electorate, 1000).has_value());
    REQUIRE(vote.cast(1, electorate, 20000).has_value());
    CHECK_FALSE(vote.update(20000 + kReturnVoteWindowMs - 1).has_value());
    const auto failed = vote.update(20000 + kReturnVoteWindowMs);
    REQUIRE(failed.has_value());
    CHECK(failed->outcome == VoteOutcome::Failed);
    CHECK_FALSE(vote.open());
    // The cleared votes count anew: one yes of four does not pass.
    const auto again = vote.cast(0, electorate, 90000);
    REQUIRE(again.has_value());
    CHECK(again->outcome == VoteOutcome::Open);
    CHECK(again->needMore == 2);
}

TEST_CASE("a recount passes a vote without moving its deadline", "[host][vote]") {
    ReturnVote vote;
    auto electorate = hands(4);
    REQUIRE(vote.cast(0, electorate, 1000).has_value());
    REQUIRE(vote.cast(1, electorate, 2000)->outcome == VoteOutcome::Open);
    // One of the others dropped: three voters, two yes.
    electorate.pop_back();
    const auto passed = vote.recount(electorate);
    REQUIRE(passed.has_value());
    CHECK(passed->outcome == VoteOutcome::Passed);
    CHECK(passed->hand == kr::sim::kNoHand);
    CHECK_FALSE(vote.open());

    // A recount that does not pass sends nothing and keeps the old deadline.
    REQUIRE(vote.cast(0, hands(4), 5000).has_value());
    CHECK_FALSE(vote.recount(hands(4)).has_value());
    CHECK(vote.update(5000 + kReturnVoteWindowMs).has_value());
}

TEST_CASE("the yes of a hand that went away stops counting until it is back", "[host][vote]") {
    ReturnVote vote;
    const auto all = hands(3);
    REQUIRE(vote.cast(2, all, 0)->outcome == VoteOutcome::Open);
    const std::vector<std::uint8_t> withoutVoter{0, 1};
    CHECK_FALSE(vote.recount(withoutVoter).has_value());
    // Of two, two are needed and the away voter's yes is not one of them.
    const auto second = vote.cast(0, withoutVoter, 100);
    REQUIRE(second.has_value());
    CHECK(second->outcome == VoteOutcome::Open);
    CHECK(second->needMore == 1);
}

TEST_CASE("the host takes the electorate from its Connected slots", "[host][vote]") {
    FakeTransport wire;
    Host host(TurnScheduler(2, 0));
    host.addPeer(wire, 1, 0);
    host.addPeer(wire, 2, 1, true);
    host.addPeer(wire, 3, 2, true);
    host.addPeer(wire, 4, 3, true);
    host.addPeer(wire, 5, kr::sim::kNoHand);

    CHECK_FALSE(host.castReturnVote(5, 0)); // an observer
    CHECK_FALSE(host.castReturnVote(99, 0));
    REQUIRE(host.castReturnVote(1, 0));
    CHECK_FALSE(host.castReturnVote(1, 10));
    REQUIRE(host.castReturnVote(2, 1000));
    auto states = host.takeVoteStates();
    REQUIRE(states.size() == 2);
    CHECK(states[0].hand == 0);
    CHECK(states[0].needMore == 2);
    CHECK(states[1].hand == 1);
    CHECK(states[1].needMore == 1);
    CHECK(states[1].outcome == VoteOutcome::Open);

    // Hand 3 is held for return: three voters, two yes.
    REQUIRE(host.markAway(4));
    states = host.takeVoteStates();
    REQUIRE(states.size() == 1);
    CHECK(states[0].outcome == VoteOutcome::Passed);
    CHECK(states[0].hand == kr::sim::kNoHand);
    CHECK_FALSE(host.castReturnVote(4, 2000)); // an Away peer does not vote
}

TEST_CASE("a host alone passes on its own vote and a vote expires through update", "[host][vote]") {
    FakeTransport wire;
    Host solo(TurnScheduler(2, 0));
    solo.addPeer(wire, 1, 0);
    REQUIRE(solo.castReturnVote(1, 0));
    CHECK(solo.takeVoteStates().front().outcome == VoteOutcome::Passed);

    Host host(TurnScheduler(2, 0));
    host.addPeer(wire, 1, 0);
    host.addPeer(wire, 2, 1, true);
    host.addPeer(wire, 3, 2, true);
    REQUIRE(host.castReturnVote(1, 0));
    static_cast<void>(host.takeVoteStates());
    host.updateReturnVote(kReturnVoteWindowMs - 1);
    CHECK(host.takeVoteStates().empty());
    host.updateReturnVote(kReturnVoteWindowMs);
    const auto states = host.takeVoteStates();
    REQUIRE(states.size() == 1);
    CHECK(states[0].outcome == VoteOutcome::Failed);
}
