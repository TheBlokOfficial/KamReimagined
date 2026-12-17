#include "notice_log.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <vector>

namespace {

    using kr::game::NoticeLog;

    constexpr kr::sim::EntityId<kr::sim::Group> kGroup{.slot = 4, .generation = 1};

}

TEST_CASE("NoticeLog outcome row names no entity and keeps its hand in tile.x", "[game][notices]") {
    NoticeLog log;
    log.addOutcome(3, 777);

    REQUIRE(log.entries().size() == 1);
    const NoticeLog::Entry& row = log.entries().front();
    CHECK(row.isOutcome());
    CHECK(row.tile.x == 3);
    CHECK(row.text == 777);
    CHECK_FALSE(row.read);
    CHECK(log.hasUnseen());
}

TEST_CASE("NoticeLog restore keeps the newest rows and accepts a forged outcome row", "[game][notices]") {
    std::vector<NoticeLog::Entry> loaded;
    for (std::int32_t i = 0; i < 70; ++i) {
        loaded.push_back({.group = kGroup, .house = {}, .tile = {.x = i, .y = 0}, .text = 1, .read = false});
    }
    NoticeLog log;
    log.restore(loaded, true);

    REQUIRE(log.entries().size() == NoticeLog::kCapacity);
    CHECK(log.entries().front().tile.x == 70 - static_cast<std::int32_t>(NoticeLog::kCapacity));
    CHECK(log.entries().back().tile.x == 69);
    CHECK(log.hasUnseen());

    // A hand-edited save may hold any hand number in an outcome row; it is stored as it came.
    log.restore({{.group = {}, .house = {}, .tile = {.x = 300, .y = -1}, .text = 5, .read = true}}, false);
    REQUIRE(log.entries().size() == 1);
    CHECK(log.entries().front().isOutcome());
    CHECK(log.entries().front().tile.x == 300);
    CHECK_FALSE(log.hasUnseen());
}

TEST_CASE("Saving a log over a session that already holds notices replaces them", "[game][notices][save]") {
    NoticeLog log;
    log.add(kGroup, {.x = 3, .y = 4}, 11);
    log.addOutcome(2, 22);

    // Save, load (the saved session stays as the save template), save again: the second save equals the
    // first.
    kr::content::SaveSession first;
    kr::game::storeNotices(log, first);
    kr::content::SaveSession second = first;
    kr::game::storeNotices(log, second);

    REQUIRE(first.notices.size() == 2);
    CHECK(second.notices == first.notices);
    CHECK(second.noticesUnseen == first.noticesUnseen);
}
