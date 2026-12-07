#include <kr/data/mission_events.hpp>

#include <catch2/catch_test_macros.hpp>

#include <optional>
#include <string>

using namespace kr;

TEST_CASE("an events file round trips through the writer and the reader", "[data][events]") {
    data::MissionEvents events;
    events.events.push_back({data::makeTimeCondition(data::EventOp::AtLeast, 100),
                             {data::MessageAction{0, 1}, data::MessageAction{3, 12}},
                             std::nullopt});
    events.events.push_back(
        {data::makeTimeCondition(data::EventOp::Equal, 0), {data::MessageAction{15, 65535}}, std::nullopt});
    events.events.push_back(
        {data::makeTimeCondition(data::EventOp::Equal, 600),
         {data::WalkAction{{57, 88}, {58, 89}, data::UnitDirection::W},
          data::WalkAction{{0, 65535}, {1, 2}, std::nullopt}, data::AttackHouseAction{{40, 38}, {31, 85}}},
         std::nullopt});

    events.events.push_back({{},
                             {data::HaltAction{{54, 70}}, data::AttackUnitAction{{54, 70}}},
                             data::EventAttacked{.hand = 4, .by = 0}});

    const data::MissionEventsResult read = data::parseMissionEvents(data::writeMissionEvents(events));
    INFO(read.error);
    REQUIRE(read.ok());
    CHECK(*read.events == events);
}

TEST_CASE("an attacked event without a when reads, and a malformed one is refused", "[data][events]") {
    const std::string good =
        R"({"version":1,"events":[{"on":{"attacked":{"hand":4,"by":0}},)"
        R"("do":[{"halt":{"group":[1,2]}},{"attackUnit":{"group":[1,2],"target":"attacker"}}]}]})";
    const data::MissionEventsResult read = data::parseMissionEvents(good);
    INFO(read.error);
    REQUIRE(read.ok());
    const data::MissionEvent& event = read.events->events[0];
    CHECK(event.when.empty());
    CHECK(event.on == data::EventAttacked{.hand = 4, .by = 0});

    auto refused = [&](const std::string& from, const std::string& to) {
        std::string text = good;
        text.replace(text.find(from), from.size(), to);
        return !data::parseMissionEvents(text).ok();
    };
    CHECK(refused(R"("on":{"attacked":{"hand":4,"by":0}},)", ""));                    // attackUnit without on
    CHECK(refused(R"("attacker")", R"("victim")"));                                   // unknown target
    CHECK(refused(R"(,"target":"attacker")", ""));                                    // target missing
    CHECK(refused(R"({"attacked")", R"({"damaged")"));                                // unknown kind
    CHECK(refused(R"("by":0)", R"("by":16)"));                                        // hand above 15
    CHECK(refused(R"("by":0)", R"("by":4)"));                                         // same hand
    CHECK(refused(R"({"attacked")", R"({"attacked":{"hand":1,"by":0},"attacked2")")); // two keys
    CHECK(refused(R"({"halt":{"group":[1,2]}})", R"({"halt":{"group":[1,2],"to":[3,4]}})"));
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

TEST_CASE("a condition tree round trips and a malformed one is refused", "[data][events]") {
    const std::string tree =
        R"({"version":1,"events":[{"when":{"all":[)"
        R"({"count":{"hand":3,"houses":["store"],"units":["any_warrior"],"op":">=","n":2}},)"
        R"({"any":[{"count":{"hand":4,"units":["any_serf"],"op":"==","n":0}},)"
        R"({"outcome":{"hand":1,"is":"lost"}}]}]},)"
        R"("do":[{"message":{"hand":0,"text":0}}]}]})";
    const data::MissionEventsResult read = data::parseMissionEvents(tree);
    INFO(read.error);
    REQUIRE(read.ok());
    const std::vector<data::EventCondition>& when = read.events->events[0].when;
    REQUIRE(when.size() == 5);
    CHECK(when[0].kind == data::EventConditionKind::All);
    CHECK(when[0].size == 5);
    CHECK(when[2].kind == data::EventConditionKind::Any);
    CHECK(when[2].size == 3);
    CHECK(when[4].kind == data::EventConditionKind::Outcome);
    CHECK_FALSE(when[4].won);
    const data::MissionEventsResult back = data::parseMissionEvents(data::writeMissionEvents(*read.events));
    REQUIRE(back.ok());
    CHECK(*back.events == *read.events);

    auto refused = [&](const std::string& from, const std::string& to) {
        std::string text = tree;
        text.replace(text.find(from), from.size(), to);
        return !data::parseMissionEvents(text).ok();
    };
    CHECK(refused(R"({"any":[{"count":{"hand":4,"units":["any_serf"],"op":"==","n":0}},)"
                  R"({"outcome":{"hand":1,"is":"lost"}}]})",
                  R"({"any":[]})"));
    CHECK(refused(R"({"all":[)", R"({"all":[],"any":[],"x":[)"));
    CHECK(refused(R"("is":"lost")", R"("is":"drawn")"));
    CHECK(refused(R"("hand":1,"is")", R"("hand":16,"is")"));
    CHECK(refused(R"(">=")", R"("~")"));
    CHECK(refused(R"("houses":["store"],"units":["any_warrior"],)", ""));
    CHECK(
        refused(R"("outcome":{"hand":1,"is":"lost"})",
                R"("outcome":{"hand":1,"is":"lost"},"count":{"hand":1,"houses":["store"],"op":"==","n":0})"));

    std::string deep = R"({"time":{"op":">=","ticks":1}})";
    for (int i = 0; i < 256; ++i) {
        deep = R"({"all":[)" + deep + "]}";
    }
    CHECK_FALSE(data::parseMissionEvents(R"({"version":1,"events":[{"when":)" + deep +
                                         R"(,"do":[{"message":{"hand":0,"text":0}}]}]})")
                    .ok());
}

TEST_CASE("the events file limits are enforced", "[data][events]") {
    const std::string time = R"({"time":{"op":">=","ticks":1}})";
    const std::string message = R"({"message":{"hand":0,"text":0}})";
    const auto repeat = [](const std::string& item, int count) {
        std::string list;
        for (int i = 0; i < count; ++i) {
            list += (i == 0 ? "" : ",") + item;
        }
        return list;
    };
    const auto events = [&](const std::string& when, const std::string& actions) {
        return R"({"when":)" + when + R"(,"do":[)" + actions + "]}";
    };
    const auto file = [](const std::string& list) { return R"({"version":1,"events":[)" + list + "]}"; };

    const std::string one = events(time, message);
    CHECK(data::parseMissionEvents(file(repeat(one, 255))).ok());
    CHECK_FALSE(data::parseMissionEvents(file(repeat(one, 256))).ok());

    CHECK(data::parseMissionEvents(file(events(time, repeat(message, 16)))).ok());
    CHECK_FALSE(data::parseMissionEvents(file(events(time, repeat(message, 17)))).ok());

    // One `all` node plus 254 leaves is 255 nodes; one more leaf is 256.
    const auto flat = [&](int leaves) { return R"({"all":[)" + repeat(time, leaves) + "]}"; };
    CHECK(data::parseMissionEvents(file(events(flat(254), message))).ok());
    CHECK_FALSE(data::parseMissionEvents(file(events(flat(255), message))).ok());

    const auto walk = [&](const std::string& to) {
        return file(events(time, R"({"walk":{"group":[1,2],"to":)" + to + "}}"));
    };
    CHECK(data::parseMissionEvents(walk("[65535,0]")).ok());
    CHECK_FALSE(data::parseMissionEvents(walk("[65536,0]")).ok());
    CHECK_FALSE(data::parseMissionEvents(walk("[0,-1]")).ok());
    CHECK_FALSE(data::parseMissionEvents(file(events(time, R"({"message":{"hand":16,"text":0}})"))).ok());
}
