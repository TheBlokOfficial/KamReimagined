#include "match_saver.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <vector>

TEST_CASE("MatchSaver offers saves and the last save name only with a template", "[game][save]") {
    const kr::data::GameplaySettings gameplay;
    kr::core::Logger log(kr::core::LogLevel::Info, {});
    kr::content::SaveFile saveTemplate;
    saveTemplate.session.lastSaveName = "My game";
    kr::content::SaveFile diagnosticBase;
    diagnosticBase.session.lastSaveName = "Other";

    const kr::game::MatchSaver saved(saveTemplate, {}, "saves", "saves_mp", gameplay, log);
    CHECK(saved.canSave());
    CHECK(saved.lastSaveName() == "My game");

    const kr::game::MatchSaver diagnosed(std::nullopt, diagnosticBase, "saves", "saves_mp", gameplay, log);
    CHECK_FALSE(diagnosed.canSave());
    CHECK(diagnosed.lastSaveName().empty());
}

TEST_CASE("fillNetMatch records the start's map, speed, hash and human hands", "[game][save]") {
    kr::net::MatchStart start;
    start.mapKey = "Valley";
    start.mapHash = 0x1234'5678U;
    start.speedTenths = 15;
    start.slots = {
        {.kind = kr::net::LobbySlotKind::Human,
         .location = 2,
         .team = 1,
         .color = 3,
         .peer = 7,
         .hand = 2,
         .name = "Ann"},
        {.kind = kr::net::LobbySlotKind::Closed, .location = 1, .hand = 1},
        {.kind = kr::net::LobbySlotKind::Open},
        {.kind = kr::net::LobbySlotKind::Human,
         .location = 4,
         .team = 2,
         .color = 5,
         .peer = 9,
         .hand = 4,
         .name = "Bob"},
    };

    kr::content::SaveNetMatch match;
    // The row of a saved hand nobody took at a resume stays first.
    match.hands.push_back({.hand = 6, .name = "Cid"});
    std::vector<std::uint8_t> asked;
    kr::game::fillNetMatch(match, start, 0xABCD'EF01'2345'6789ULL, [&](std::uint8_t hand) {
        asked.push_back(hand);
        return hand == 4;
    });

    CHECK(match.mapKey == "Valley");
    CHECK(match.mapHash == 0x1234'5678U);
    CHECK(match.speedTenths == 15);
    CHECK(match.stateHash == 0xABCD'EF01'2345'6789ULL);
    CHECK(asked == std::vector<std::uint8_t>{2, 4});
    const std::vector<kr::content::SaveNetHand> expected{
        {.hand = 6, .name = "Cid"},
        {.hand = 2, .location = 2, .team = 1, .color = 3, .name = "Ann", .inMatch = false},
        {.hand = 4, .location = 4, .team = 2, .color = 5, .name = "Bob", .inMatch = true},
    };
    CHECK(match.hands == expected);
}
