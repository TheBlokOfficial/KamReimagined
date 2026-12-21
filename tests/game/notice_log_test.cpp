#include "notice_log.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <vector>

namespace {

    using kr::game::NoticeLog;

    constexpr kr::sim::EntityId<kr::sim::Group> kGroup{.slot = 4, .generation = 1};
    constexpr kr::sim::EntityId<kr::sim::House> kHouse{.slot = 5, .generation = 1};

}

TEST_CASE("NoticeLog restore discards outcome and vote rows before applying capacity", "[game][notices]") {
    std::vector<NoticeLog::Entry> loaded;
    for (std::int32_t i = 0; i < 70; ++i) {
        loaded.push_back({.group = kGroup, .house = {}, .tile = {.x = i, .y = 0}, .text = 1, .read = false});
    }
    const NoticeLog::Entry outcome{.group = {}, .house = {}, .tile = {.x = 2, .y = 0}, .text = 1024};
    const NoticeLog::Entry vote{.group = {}, .house = {}, .tile = {.x = 3, .y = 1}, .text = 796};
    loaded.push_back(outcome);
    loaded.push_back({.group = {}, .house = kHouse, .tile = {.x = 70, .y = 0}, .text = 2, .read = true});
    loaded.push_back(vote);
    NoticeLog log;
    log.restore(loaded, true);

    REQUIRE(log.entries().size() == NoticeLog::kCapacity);
    for (std::size_t row = 0; row < log.entries().size(); ++row) {
        CHECK(log.entries()[row].tile.x == 71 - static_cast<std::int32_t>(NoticeLog::kCapacity - row));
    }
    CHECK(log.entries().front().group == kGroup);
    CHECK_FALSE(log.entries().front().read);
    CHECK(log.entries().back().house == kHouse);
    CHECK(log.entries().back().read);
    CHECK(log.hasUnseen());

    log.restore({outcome, vote}, true);
    CHECK(log.entries().empty());
    CHECK_FALSE(log.hasUnseen());
}

TEST_CASE("Saving a log over a session that already holds notices replaces them", "[game][notices][save]") {
    NoticeLog log;
    log.add(kGroup, {.x = 3, .y = 4}, 11);
    log.add(kHouse, {.x = 5, .y = 6}, 22);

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
