#include <kr/ai/command_sink.hpp>

#include <catch2/catch_test_macros.hpp>

#include <variant>
#include <vector>

using namespace kr;

// ADR-0030: a controller acts only through ordinary player commands of its hand; World::enqueue applies a
// terrain edit whatever the hand, so the sink itself must refuse them.
TEST_CASE("CommandSink queues player commands as its hand and refuses terrain edits", "[ai]") {
    std::vector<sim::IssuedCommand> queued;
    ai::CommandSink sink(3, [&](const sim::IssuedCommand& issued) { queued.push_back(issued); });

    CHECK_FALSE(sink.issue(sim::SetVertexHeight{.x = 1, .y = 1, .height = 10}));
    CHECK_FALSE(sink.issue(sim::AdjustVertexHeight{.x = 1, .y = 1, .delta = 2}));
    CHECK_FALSE(sink.issue(sim::SetVertexKind{.x = 1, .y = 1, .kind = sim::TerrainKind::Grass}));
    CHECK(queued.empty());

    CHECK(sink.issue(sim::OrderGroupHalt{}));
    REQUIRE(queued.size() == 1);
    CHECK(queued[0].hand == 3);
    CHECK(std::holds_alternative<sim::OrderGroupHalt>(queued[0].command));
}
