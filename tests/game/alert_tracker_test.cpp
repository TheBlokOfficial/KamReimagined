// The attack alerts' timing (sound recon a10-map.md section 2, in git history, Remake KM_Alerts.pas): merge
// within 12 tiles per kind, life 50 ticks after the last attack, polls on tick multiples of 10, a sound on
// the first poll out of view and every 20 polls after, a poll in view restarting the 20-poll wait.

#include <kr/game/alert_tracker.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <vector>

namespace {

    using kr::game::AlertTracker;
    using kr::game::AlertView;
    using kr::sim::AlertKind;

    constexpr AlertView kAway{.x0 = 500.0F, .y0 = 500.0F, .x1 = 520.0F, .y1 = 520.0F};
    constexpr AlertView kOnIt{.x0 = 0.0F, .y0 = 0.0F, .x1 = 40.0F, .y1 = 40.0F};
    constexpr kr::sim::TilePos kSpot{10, 10};

    // Runs tick by tick up to `to`, attacking kSpot on each tick in `attacks`; the ticks it sounded on.
    std::vector<std::uint32_t> run(AlertTracker& tracker, std::uint32_t from, std::uint32_t to,
                                   const AlertView& view, const std::vector<std::uint32_t>& attacks = {}) {
        std::vector<std::uint32_t> sounded;
        for (std::uint32_t tick = from; tick <= to; ++tick) {
            for (const std::uint32_t attack : attacks) {
                if (attack == tick) {
                    tracker.add(AlertKind::Citizens, kSpot, tick);
                }
            }
            std::vector<AlertKind> sounds;
            tracker.advance(tick, view, sounds);
            sounded.insert(sounded.end(), sounds.size(), tick);
        }
        return sounded;
    }

}

TEST_CASE("AlertTracker: a new alert out of view sounds at the next tick multiple of 10, then expires",
          "[game][alert]") {
    AlertTracker tracker;
    CHECK(run(tracker, 1, 62, kAway, {13}) == std::vector<std::uint32_t>{20});
    CHECK(tracker.size() == 1);
    CHECK(run(tracker, 63, 63, kAway).empty());
    CHECK(tracker.size() == 0); // 50 ticks after the attack at 13

    // An alert raised on a poll tick sounds in that tick; no cooldown after the last one.
    CHECK(run(tracker, 64, 80, kAway, {70}) == std::vector<std::uint32_t>{70});
}

TEST_CASE("AlertTracker: refreshed attacks repeat the alert every 200 ticks", "[game][alert]") {
    AlertTracker tracker;
    std::vector<std::uint32_t> attacks;
    for (std::uint32_t tick = 5; tick <= 440; tick += 40) {
        attacks.push_back(tick);
    }
    CHECK(run(tracker, 1, 480, kAway, attacks) == std::vector<std::uint32_t>{10, 210, 410});
}

TEST_CASE("AlertTracker: attacks merge per kind within 12 tiles", "[game][alert]") {
    AlertTracker tracker;
    tracker.add(AlertKind::Troops, {10, 10}, 1);
    tracker.add(AlertKind::Troops, {21, 14}, 1); // 11.7 tiles
    CHECK(tracker.size() == 1);
    tracker.add(AlertKind::Troops, {22, 10}, 1); // 12 tiles
    tracker.add(AlertKind::Town, {10, 10}, 1);
    CHECK(tracker.size() == 3);

    // A refresh keeps the merged alert alive: 50 ticks after the attack at 30.
    tracker.add(AlertKind::Troops, {12, 12}, 30);
    std::vector<AlertKind> sounds;
    tracker.advance(79, kAway, sounds);
    CHECK(tracker.size() == 1);
    tracker.advance(80, kAway, sounds);
    CHECK(tracker.size() == 0);
}

TEST_CASE("AlertTracker: looking at the alert restarts the 200-tick wait", "[game][alert]") {
    AlertTracker tracker;
    std::vector<std::uint32_t> attacks;
    for (std::uint32_t tick = 1; tick <= 320; tick += 40) {
        attacks.push_back(tick);
    }
    CHECK(run(tracker, 1, 95, kOnIt, attacks).empty());
    // The first poll out of view is at 100, the 20th at 290.
    CHECK(run(tracker, 96, 340, kAway, attacks) == std::vector<std::uint32_t>{290});
}

TEST_CASE("AlertTracker: onFrame takes only the local hand's attacks", "[game][alert]") {
    AlertTracker tracker;
    const std::vector<kr::sim::WorldEvent> events{
        kr::sim::HandAttacked{.owner = 1, .kind = AlertKind::Town, .tile = kSpot},
        kr::sim::HandAttacked{.owner = 0, .kind = AlertKind::Troops, .tile = kSpot}};
    const std::vector<std::uint32_t> ticks{4, 7};
    CHECK(tracker.onFrame(events, ticks, 0, 10, kAway) == std::vector<AlertKind>{AlertKind::Troops});
}
