#include <kr/asset_import/campaign_script.hpp>
#include <kr/asset_import/event_script.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

using namespace kr;

TEST_CASE("a statement off the shared frame is refused with its line", "[asset_import][events]") {
    const asset_import::CampaignScript script =
        asset_import::readCampaignScript("procedure OnTick();\nbegin\n  Actions.Mystery(1);\nend;");
    CHECK_FALSE(script.ok());
    CHECK(script.error.starts_with("script line 3:"));
}

TEST_CASE("a difficulty case without a Normal branch is dropped, one with it is refused",
          "[asset_import][events]") {
    const asset_import::CampaignScript dropped =
        asset_import::readCampaignScript("procedure OnMissionStart();\nbegin\n  case "
                                         "States.MissionDifficulty() of\n    mdEasy1: Actions.Mystery(1);\n"
                                         "  end;\nend;");
    CHECK(dropped.ok());

    const asset_import::CampaignScript refused =
        asset_import::readCampaignScript("procedure OnMissionStart();\nbegin\n  case "
                                         "States.MissionDifficulty() of\n    mdNormal: Actions.Mystery(1);\n"
                                         "  end;\nend;");
    CHECK_FALSE(refused.ok());
}

TEST_CASE("a timed message becomes one event", "[asset_import][events]") {
    const asset_import::EventImportResult result = asset_import::importMissionEvents(
        asset_import::readCampaignScript("procedure OnTick();\nbegin\n  if States.GameTime = 10 then\n    "
                                         "Actions.ShowMsg(0, '<$0>');\nend;"));
    INFO(result.error);
    REQUIRE(result.ok());
    REQUIRE(result.events->events.size() == 1);
    CHECK(result.events->events[0].when[0].value == 10);
}

TEST_CASE("the 34 campaign scripts read and TSK04 has its one message", "[asset_import][events]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    auto read = [&](const std::string& campaign, const std::string& mission) {
        std::ifstream file(std::filesystem::path(kamDir) / "Campaigns" / campaign / mission /
                               (mission + ".script"),
                           std::ios::binary);
        REQUIRE(file);
        const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        asset_import::CampaignScript script = asset_import::readCampaignScript(text);
        INFO(mission << ": " << script.error);
        REQUIRE(script.ok());
        const asset_import::EventImportResult events = asset_import::importMissionEvents(script);
        INFO(mission << ": " << events.error);
        REQUIRE(events.ok());
        return *events.events;
    };
    for (int n = 1; n <= 20; ++n) {
        const std::string name = std::string("TSK") + (n < 10 ? "0" : "") + std::to_string(n);
        const data::MissionEvents events = read("The Shattered Kingdom", name);
        if (name == "TSK04") {
            REQUIRE(events.events.size() == 1);
            CHECK(events.events[0].when[0].value == 10);
            REQUIRE(events.events[0].actions.size() == 1);
            CHECK(std::get<data::MessageAction>(events.events[0].actions[0]) == data::MessageAction{0, 0});
        }
    }
    for (int n = 1; n <= 14; ++n) {
        read("The Peasants Rebellion", std::string("TPR") + (n < 10 ? "0" : "") + std::to_string(n));
    }
}

TEST_CASE("group walks and house attacks name groups by tile or through an array variable",
          "[asset_import][events]") {
    const asset_import::EventImportResult result =
        asset_import::importMissionEvents(asset_import::readCampaignScript(
            "procedure OnMissionStart();\nbegin\n  iGroup[1] := States.GroupAt(34, 95);\nend;\n"
            "procedure OnTick();\nbegin\n  if States.GameTime = 5 then\n  begin\n"
            "    Actions.GroupOrderWalk(iGroup[1], 58, 89, 2);\n"
            "    Actions.GroupOrderAttackHouse(States.GroupAt(41, 39), States.HouseAt(32, 86));\n  "
            "end;\nend;"));
    INFO(result.error);
    REQUIRE(result.ok());
    REQUIRE(result.events->events.size() == 1);
    const auto& actions = result.events->events[0].actions;
    REQUIRE(actions.size() == 2);
    CHECK(std::get<data::WalkAction>(actions[0]) ==
          data::WalkAction{{33, 94}, {57, 88}, data::UnitDirection::E});
    CHECK(std::get<data::AttackHouseAction>(actions[1]) == data::AttackHouseAction{{40, 38}, {31, 85}});
}

TEST_CASE("a group order of an unknown group is refused with its line", "[asset_import][events]") {
    const asset_import::EventImportResult result = asset_import::importMissionEvents(
        asset_import::readCampaignScript("procedure OnTick();\nbegin\n  if States.GameTime = 5 then\n    "
                                         "Actions.GroupOrderWalk(iGroup[1], 58, 89, "
                                         "2);\nend;"));
    CHECK_FALSE(result.ok());
    CHECK(result.error.starts_with("script line 4:"));
}

TEST_CASE("TSK02's attack on the storehouse is imported and its file reads back", "[asset_import][events]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    std::ifstream file(std::filesystem::path(kamDir) / "Campaigns" / "The Shattered Kingdom" / "TSK02" /
                           "TSK02.script",
                       std::ios::binary);
    REQUIRE(file);
    const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    const asset_import::EventImportResult result =
        asset_import::importMissionEvents(asset_import::readCampaignScript(text));
    INFO(result.error);
    REQUIRE(result.ok());
    REQUIRE(result.events->events.size() == 2);
    const data::MissionEvent& attack = result.events->events[1];
    CHECK(attack.when[0].value == 4500);
    REQUIRE(attack.actions.size() == 2);
    CHECK(std::get<data::AttackHouseAction>(attack.actions[0]) ==
          data::AttackHouseAction{{40, 38}, {31, 85}});
    CHECK(std::get<data::AttackHouseAction>(attack.actions[1]) ==
          data::AttackHouseAction{{52, 37}, {31, 85}});
    const data::MissionEventsResult back = data::parseMissionEvents(data::writeMissionEvents(*result.events));
    INFO(back.error);
    REQUIRE(back.ok());
    CHECK(*back.events == *result.events);
}
namespace {
    const char* const kArmiesDeadScript =
        "var bMessageShowed: Boolean;\n"
        "procedure OnUnitAfterDied(aUnitType, aOwner, aX, aY: Integer);\n"
        "begin\n"
        "\tif not bMessageShowed then\n"
        "\t\tif ((States.StatArmyCount(3) = 0) and (States.StatArmyCount(4) = 0)) then\n"
        "\t\tbegin\n"
        "\t\t\tActions.ShowMsg(0, '<$0>');\n"
        "\t\t\tbMessageShowed := true;\n"
        "\t\tend;\n"
        "end;\n";

    asset_import::EventImportResult importScript(std::string text) {
        return asset_import::importMissionEvents(asset_import::readCampaignScript(text));
    }
}

namespace {
    const char* const kFirstAttackScript =
        "var iGroup: array [0..3] of Integer;\n"
        "var bUnitsAttacked: Boolean;\n"
        "procedure OnMissionStart;\n"
        "begin\n"
        "\tiGroup[0] := States.GroupAt(55,71);\n"
        "\tiGroup[1] := States.GroupAt(51,62);\n"
        "\tiGroup[2] := States.GroupAt(58,63);\n"
        "\tiGroup[3] := States.GroupAt(46,73);\n"
        "end;\n"
        "procedure OnUnitAttacked(aUnitID, aAttackerID: Integer);\n"
        "var g: Byte;\n"
        "begin\n"
        "\tif not bUnitsAttacked then\n"
        "\t\tif ((States.UnitOwner(aUnitID) = 4) and (States.UnitOwner(aAttackerID) = 0)) then\n"
        "\t\tbegin\n"
        "\t\t\tfor g := 0 to Length(iGroup) -1 do\n"
        "\t\t\tbegin\n"
        "\t\t\t\tActions.GroupOrderHalt(iGroup[g]);\n"
        "\t\t\t\tActions.GroupOrderAttackUnit(iGroup[g], aAttackerID);\n"
        "\t\t\tend;\n"
        "\t\t\tbUnitsAttacked := true;\n"
        "\t\tend;\n"
        "end;\n";
}

TEST_CASE("the armies-dead message of TSK01 imports as all(count 3 == 0, count 4 == 0)",
          "[asset_import][events]") {
    const asset_import::EventImportResult result = importScript(kArmiesDeadScript);
    INFO(result.error);
    REQUIRE(result.ok());
    REQUIRE(result.events->events.size() == 1);
    const data::MissionEvent& event = result.events->events[0];
    REQUIRE(event.when.size() == 3);
    CHECK(event.when[0].kind == data::EventConditionKind::All);
    CHECK(event.when[0].size == 3);
    for (std::size_t i = 1; i <= 2; ++i) {
        CHECK(event.when[i].kind == data::EventConditionKind::Count);
        CHECK(event.when[i].hand == i + 2);
        CHECK(event.when[i].op == data::EventOp::Equal);
        CHECK(event.when[i].value == 0);
        CHECK(event.when[i].units == std::vector<std::string>{"any_warrior"});
    }
    REQUIRE(event.actions.size() == 1);
    CHECK(std::get<data::MessageAction>(event.actions[0]) == data::MessageAction{0, 0});
}

TEST_CASE("an armies-dead message off the known shape is refused with its line", "[asset_import][events]") {
    auto refusedWith = [](const std::string& from, const std::string& to) {
        std::string text = kArmiesDeadScript;
        text.replace(text.find(from), from.size(), to);
        const asset_import::EventImportResult result = importScript(text);
        return !result.ok() && result.error.starts_with("script line ");
    };
    CHECK(refusedWith(") and (", ") or ("));
    CHECK(refusedWith("StatArmyCount(4) = 0", "StatArmyCount(4) > 0"));
    CHECK(refusedWith("bMessageShowed := true;", "bOther := true;"));
    CHECK(refusedWith("\t\tend;\nend;", "\t\t\tActions.ShowMsg(1, '<$1>');\n\t\tend;\nend;"));
}

TEST_CASE("TSK01's armies-dead message is imported from the real script", "[asset_import][events]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    std::ifstream file(std::filesystem::path(kamDir) / "Campaigns" / "The Shattered Kingdom" / "TSK01" /
                           "TSK01.script",
                       std::ios::binary);
    REQUIRE(file);
    const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    const asset_import::EventImportResult result = importScript(text);
    INFO(result.error);
    REQUIRE(result.ok());
    REQUIRE(result.events->events.size() == 2);
    CHECK(result.events->events[0] == importScript(kArmiesDeadScript).events->events[0]);
    CHECK(result.events->events[1] == *importScript(kFirstAttackScript).events->events.begin());
    const data::MissionEventsResult back = data::parseMissionEvents(data::writeMissionEvents(*result.events));
    REQUIRE(back.ok());
    CHECK(*back.events == *result.events);
}

TEST_CASE("the first-attack response of TSK01 halts and attacks with the four start groups",
          "[asset_import][events]") {
    const asset_import::EventImportResult result = importScript(kFirstAttackScript);
    INFO(result.error);
    REQUIRE(result.ok());
    REQUIRE(result.events->events.size() == 1);
    const data::MissionEvent& event = result.events->events[0];
    CHECK(event.when.empty());
    REQUIRE(event.on.has_value());
    CHECK(*event.on == data::EventAttacked{4, 0});
    const std::vector<data::EventTile> tiles{{54, 70}, {50, 61}, {57, 62}, {45, 72}};
    REQUIRE(event.actions.size() == 8);
    for (std::size_t g = 0; g < tiles.size(); ++g) {
        CHECK(std::get<data::HaltAction>(event.actions[2 * g]) == data::HaltAction{tiles[g]});
        CHECK(std::get<data::AttackUnitAction>(event.actions[2 * g + 1]) == data::AttackUnitAction{tiles[g]});
    }
    const data::MissionEventsResult back = data::parseMissionEvents(data::writeMissionEvents(*result.events));
    INFO(back.error);
    REQUIRE(back.ok());
    CHECK(*back.events == *result.events);
}

TEST_CASE("a first-attack response off the known shape is refused with its line", "[asset_import][events]") {
    auto refusedWith = [](const std::string& from, const std::string& to) {
        std::string text = kFirstAttackScript;
        text.replace(text.find(from), from.size(), to);
        const asset_import::EventImportResult result = importScript(text);
        return !result.ok() && result.error.starts_with("script line ");
    };
    CHECK(refusedWith("bUnitsAttacked := true;", "bOther := true;"));
    CHECK(refusedWith(") and (", ") or ("));
    CHECK(refusedWith("UnitOwner(aUnitID) = 4", "UnitOwner(aUnitID) <> 4"));
    CHECK(refusedWith("UnitOwner(aUnitID) = 4", "UnitOwner(aUnitID) = 16"));
    CHECK(refusedWith("iGroup[3] := States.GroupAt(46,73)", "iGroup[4] := States.GroupAt(46,73)"));
    CHECK(refusedWith("GroupOrderAttackUnit(iGroup[g], aAttackerID)",
                      "GroupOrderAttackUnit(iGroup[g], aUnitID)"));
    CHECK(refusedWith("\t\t\tbUnitsAttacked := true;",
                      "\t\t\tbUnitsAttacked := true;\n\t\t\tbUnitsAttacked := true;"));
}