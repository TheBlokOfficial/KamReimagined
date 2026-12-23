#include <kr/ai/command_sink.hpp>

#include <catch2/catch_test_macros.hpp>

#include <variant>
#include <vector>

using namespace kr;

// A controller acts only through ordinary player commands of its hand; World::enqueue applies the host's
// commands whatever the hand, so the sink itself must refuse them.
TEST_CASE("CommandSink queues player commands as its hand and refuses the host's commands", "[ai]") {
    std::vector<sim::IssuedCommand> queued;
    ai::CommandSink sink(3, [&](const sim::IssuedCommand& issued) { queued.push_back(issued); });

    CHECK_FALSE(sink.issue(sim::HandLeft{.target = 1}));
    CHECK_FALSE(sink.issue(sim::HandAbsent{.target = 1}));
    CHECK(queued.empty());

    CHECK(sink.issue(sim::OrderGroupHalt{}));
    REQUIRE(queued.size() == 1);
    CHECK(queued[0].hand == 3);
    CHECK(std::holds_alternative<sim::OrderGroupHalt>(queued[0].command));
}
