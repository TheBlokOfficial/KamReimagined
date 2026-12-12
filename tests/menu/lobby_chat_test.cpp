// The lobby chat model: post lines, line joining, cooldown and the sent-text history.

#include <kr/menu/lobby_chat.hpp>

#include <catch2/catch_test_macros.hpp>

using kr::menu::ChatLabels;
using kr::menu::ChatLog;
using kr::menu::ChatMode;
using kr::menu::ChatName;
using kr::menu::coloredName;
using kr::menu::colorTag;
using kr::menu::formatPost;

namespace {

    const ChatLabels kLabels{"All", "Team", "Spectators", "Whisper to %s"};

}

TEST_CASE("a colour tag is BBGGRR of the ABGR colour", "[menu][chat]") {
    CHECK(colorTag(0xFF0000FFU) == "[$0000FF]");
    CHECK(colorTag(0xFF112233U) == "[$112233]");
    CHECK(coloredName({"Ann", 0xFF0000FFU}) == "[$0000FF]Ann[]");
    CHECK(coloredName({"Ann", 0}) == "Ann");
}

TEST_CASE("post lines carry the mode prefix", "[menu][chat]") {
    const ChatName host{"Host", 0xFF0000FFU};
    const ChatName guest{"Bob", 0xFF00FF00U};
    CHECK(formatPost(ChatMode::All, host, {}, "hi", kLabels) == "[$0000FF]Host[] (All): hi");
    CHECK(formatPost(ChatMode::Team, {"Host", 0}, {}, "hi", kLabels) == "Host [$66FF66](Team)[]: hi");
    CHECK(formatPost(ChatMode::Spectators, {"Host", 0}, {}, "hi", kLabels) ==
          "Host [$66FF66](Spectators)[]: hi");
    CHECK(formatPost(ChatMode::Whisper, {"Host", 0}, guest, "hi", kLabels) ==
          "Host [$00B9FF](Whisper to [$00FF00]Bob[])[]: hi");
}

TEST_CASE("lines join with a break and a closed colour", "[menu][chat]") {
    ChatLog log;
    CHECK(log.text().empty());
    CHECK_FALSE(log.addLine("a"));
    CHECK_FALSE(log.addLine("[$0000FF]b"));
    CHECK_FALSE(log.addLine("c[]"));
    CHECK_FALSE(log.addLine("d"));
    CHECK(log.text() == "a[]|[$0000FF]b[]|c[]|d");
}

TEST_CASE("the log drops its oldest line beyond the cap", "[menu][chat]") {
    ChatLog log;
    for (std::size_t i = 0; i < ChatLog::kMaxLines; ++i) {
        CHECK_FALSE(log.addLine("x"));
    }
    CHECK(log.addLine("y"));
    CHECK(log.lineCount() == ChatLog::kMaxLines);
}

TEST_CASE("a post needs text and 500 ms since the last one", "[menu][chat]") {
    ChatLog log;
    CHECK_FALSE(log.post("  \t", 10000));
    CHECK(log.post("one", 10000));
    CHECK_FALSE(log.post("two", 10499));
    CHECK(log.post("two", 10500));
}

TEST_CASE("history goes older with Up and newer with Down and stops at both ends", "[menu][chat]") {
    ChatLog log;
    CHECK_FALSE(log.historyOlder().has_value());
    CHECK_FALSE(log.historyNewer().has_value());
    REQUIRE(log.post("one", 1000));
    REQUIRE(log.post("two", 2000));
    CHECK(log.historyOlder() == "two");
    CHECK(log.historyOlder() == "one");
    CHECK(log.historyOlder() == "one");
    CHECK(log.historyNewer() == "two");
    CHECK(log.historyNewer() == "two");
    REQUIRE(log.post("three", 3000));
    CHECK(log.historyOlder() == "three");
}
