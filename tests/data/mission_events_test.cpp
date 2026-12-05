#include <kr/data/mission_events.hpp>

#include <catch2/catch_test_macros.hpp>

#include <optional>
#include <string>

using namespace kr;

TEST_CASE("an events file round trips through the writer and the reader", "[data][events]") {
    data::MissionEvents events;
    events.events.push_back(
        {data::makeTimeCondition(data::EventOp::AtLeast, 100), {data::MessageAction{0, 1}, data::MessageAction{3, 12}}});
    events.events.push_back({data::makeTimeCondition(data::EventOp::Equal, 0), {data::MessageAction{15, 65535}}});
    events.events.push_back(
        {data::makeTimeCondition(data::EventOp::Equal, 600),
         {data::WalkAction{{57, 88}, {58, 89}, data::UnitDirection::W},
          data::WalkAction{{0, 65535}, {1, 2}, std::nullopt}, data::AttackHouseAction{{40, 38}, {31, 85}}}});

    const data::MissionEventsResult read = data::parseMissionEvents(data::writeMissionEvents(events));
    INFO(read.error);
    REQUIRE(read.ok());
    CHECK(*read.events == events);
}

TEST_CASE("an events file the reader does not know is refused", "[data][events]") {
    const std::string good =
        R"({"version":1,"events":[{"when":{"time":{"op":">=","ticks":10}},"do":[{"message":{"hand":0,"text":0}}]}]})";
    REQUIRE(data::parseMissionEvents(good).ok());

    auto refused = [](std::string text, const std::string& from, const std::string& to) {
        text.replace(text.find(from), from.size(), to);
        return !data::parseMissionEvents(text).ok();
    };
    CHECK(refused(good, R"("version":1)", R"("version":2)"));
    CHECK(refused(good, R"("version":1,)", R"("version":1,"extra":0,)"));
    CHECK(refused(good, R"(">=")", R"("~")"));
    CHECK(refused(good, R"("message")", R"("teleport")"));
    CHECK(refused(good, R"("hand":0)", R"("hand":16)"));
    CHECK(refused(good, R"("do":[{"message":{"hand":0,"text":0}}])", R"("do":[])"));

    const std::string walk = R"({"version":1,"events":[{"when":{"time":{"op":">=","ticks":10}},)"
                             R"("do":[{"walk":{"group":[1,2],"to":[3,4],"facing":"S"}}]}]})";
    REQUIRE(data::parseMissionEvents(walk).ok());
    CHECK(refused(walk, R"("to":[3,4])", R"("to":[3])"));
    CHECK(refused(walk, R"("to":[3,4])", R"("to":[3,-4])"));
    CHECK(refused(walk, R"("S")", R"("down")"));
    CHECK(refused(walk, R"("facing")", R"("house")"));
    CHECK(refused(walk, R"({"walk")", R"({"message":{"hand":0,"text":0},"walk")"));
}
