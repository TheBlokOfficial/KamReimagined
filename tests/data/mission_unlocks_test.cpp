#include <kr/data/mission_unlocks.hpp>

#include <catch2/catch_test_macros.hpp>

#include <string>

using namespace kr::data;

namespace {

    MissionUnlocks sample() {
        HandUnlocks hand;
        hand.hand = 0;
        hand.start.fill(UnlockMode::Blocked);
        hand.start[kHouseScriptIdUnused] = UnlockMode::Default;
        hand.start[11] = UnlockMode::Granted;
        hand.start[3] = UnlockMode::Default;
        hand.rules = {{.when = 11, .type = 4, .mode = UnlockMode::Granted},
                      {.when = 4, .type = 5, .mode = UnlockMode::Default}};
        return MissionUnlocks{{hand}};
    }

    // A file where every id but the unused one is blocked, except `granted`, with `extra` at the top.
    std::string fileText(const std::string& granted, const std::string& blockedExtra = {},
                         const std::string& rules = {}, const std::string& extra = {}) {
        std::string blocked;
        for (int id = 0; id < kHouseScriptIdCount; ++id) {
            if (id != kHouseScriptIdUnused && id != 11) {
                blocked += (blocked.empty() ? "" : ",") + std::to_string(id);
            }
        }
        return "{" + extra + "\"version\":1,\"hands\":[{\"hand\":0,\"blocked\":[" + blockedExtra + blocked +
               "],\"default\":[],\"granted\":[" + granted + "],\"rules\":[" + rules + "]}]}";
    }

}

TEST_CASE("an unlock file written by writeMissionUnlocks reads back the same", "[data][unlocks]") {
    const MissionUnlocks unlocks = sample();
    const MissionUnlocksResult read = parseMissionUnlocks(writeMissionUnlocks(unlocks));
    REQUIRE(read.ok());
    CHECK(*read.unlocks == unlocks);
}

TEST_CASE("an unlock file with an unknown key, a repeated or a missing house id is refused",
          "[data][unlocks]") {
    REQUIRE(parseMissionUnlocks(fileText("11")).ok());

    CHECK_FALSE(parseMissionUnlocks(fileText("11", {}, {}, "\"extra\":1,")).ok());
    CHECK_FALSE(parseMissionUnlocks(fileText("11", "11,")).ok()); // 11 in two lists
    CHECK_FALSE(parseMissionUnlocks(fileText("")).ok());          // 11 in none
    CHECK_FALSE(
        parseMissionUnlocks(fileText("11", {}, "{\"when\":26,\"type\":4,\"mode\":\"granted\"}")).ok());
    CHECK_FALSE(
        parseMissionUnlocks(fileText("11", {}, "{\"when\":11,\"type\":4,\"mode\":\"blocked\"}")).ok());
}
