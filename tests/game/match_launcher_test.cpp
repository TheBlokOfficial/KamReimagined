#include "match_gizmo.hpp"
#include "match_launcher.hpp"

#include <kr/sim/terrain.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <optional>

using namespace kr::game;
namespace content = kr::content;

namespace {

    std::uint64_t drawn() {
        return 777;
    }

    content::MatchRequest requestOf(int humans) {
        content::MatchRequest request;
        for (int i = 0; i < humans; ++i) {
            request.slots.push_back({.kind = content::SlotKind::Human});
        }
        return request;
    }

}

TEST_CASE("The match seed comes from --seed, the request or a draw", "[game][match-launcher]") {
    content::MatchRequest request = requestOf(1);
    request.seed = 5;
    const auto seed = [&](bool fromLobby, bool saved, std::optional<std::uint64_t> cli) {
        return resolveStart(request, true, fromLobby, saved, cli, std::nullopt, drawn).request.seed;
    };
    CHECK(seed(false, false, 9) == 9);
    CHECK(seed(false, false, std::nullopt) == 5);
    // A lobby match keeps the room's seed, which every peer shares.
    CHECK(seed(true, false, 9) == 5);
    request.seed = 0;
    CHECK(seed(false, false, std::nullopt) == 777);
    CHECK(seed(true, false, std::nullopt) == 777);
    CHECK(seed(false, true, std::nullopt) == 0);
    CHECK(seed(true, true, 9) == 0);
}

TEST_CASE("A hand chosen in the request wins over --hand", "[game][match-launcher]") {
    content::MatchRequest request = requestOf(1);
    CHECK(resolveStart(request, true, false, false, std::nullopt, 3, drawn).request.hand == 3);
    CHECK_FALSE(resolveStart(request, true, false, false, std::nullopt, std::nullopt, drawn).request.hand);
    request.hand = 1;
    CHECK(resolveStart(request, true, false, false, std::nullopt, 3, drawn).request.hand == 1);
}

TEST_CASE("Restart asks for the request without its seed and --hand", "[game][match-launcher]") {
    content::MatchRequest request = requestOf(1);
    request.seed = 5;
    const StartChoices choices = resolveStart(request, true, true, false, std::nullopt, 3, drawn);
    REQUIRE(choices.restart);
    CHECK(choices.restart->seed == 0);
    CHECK_FALSE(choices.restart->hand);
    CHECK(choices.restart->slots.size() == 1);

    CHECK_FALSE(resolveStart(request, false, false, false, std::nullopt, std::nullopt, drawn).restart);
    CHECK_FALSE(resolveStart(request, true, true, true, std::nullopt, std::nullopt, drawn).restart);
    CHECK_FALSE(resolveStart(requestOf(2), true, true, false, std::nullopt, std::nullopt, drawn).restart);
}

TEST_CASE("The terrain editor needs a match no other machine is in", "[game][match-launcher]") {
    CHECK(terrainEditorAllowed(true, false, 0, 1));
    CHECK(terrainEditorAllowed(true, false, 1, 1));       // a fresh solo lobby
    CHECK_FALSE(terrainEditorAllowed(true, false, 2, 1)); // a lobby with a guest
    CHECK_FALSE(terrainEditorAllowed(true, false, 1, 4)); // a resumed multiplayer save
    CHECK_FALSE(terrainEditorAllowed(true, true, 1, 1));
    CHECK_FALSE(terrainEditorAllowed(false, false, 0, 1));
}

TEST_CASE("Debug layers need a developer build and a match no other machine is in",
          "[game][match-launcher]") {
    CHECK(gizmoAllowed(true, false, false, 0));
    CHECK(gizmoAllowed(true, false, false, 1)); // a fresh solo lobby
    CHECK_FALSE(gizmoAllowed(false, false, false, 0));
    CHECK_FALSE(gizmoAllowed(true, true, false, 0)); // a player build
    CHECK_FALSE(gizmoAllowed(true, false, true, 0)); // a guest
    CHECK_FALSE(gizmoAllowed(true, false, false, 2));
}

TEST_CASE("The debug layers tint no minimap tile of a multiplayer match", "[game][match-launcher]") {
    kr::sim::Terrain terrain(4, 4);
    terrain.setTileLock(1, 1, kr::sim::TileLock::House);
    kr::gizmo::Registry registry = kr::gizmo::makeStandardRegistry();
    registry.setEnabled("tiles.locks", true);
    const kr::gizmo::Source source{&terrain};

    const MinimapTint solo = gizmoMinimapTint(&registry, source, false);
    REQUIRE(solo);
    CHECK(solo({1, 1}).a != 0);
    CHECK_FALSE(gizmoMinimapTint(&registry, source, true));
}

TEST_CASE("A save template records how the match was started", "[game][match-launcher]") {
    TemplateInput input{.fingerprint = 11,
                        .mapName = "name",
                        .mapPath = "Maps/name/name.map",
                        .mode = content::MissionMode::Fight,
                        .localHand = 2,
                        .playerColors = {},
                        .look = {},
                        .seed = 42};
    input.playerColors[2] = {1, 2, 3};
    input.look.kindSnapshot = {7};

    const content::SaveFile save = makeSaveTemplate(input);
    CHECK(save.header.rulesFingerprint == 11);
    CHECK(save.header.mapName == "name");
    CHECK(save.header.mapPath == "Maps/name/name.map");
    CHECK(save.header.mode == content::MissionMode::Fight);
    CHECK(save.header.localHand == 2);
    CHECK(save.session.playerColors == input.playerColors);
    CHECK(save.session.look.kindSnapshot == input.look.kindSnapshot);
    CHECK(save.session.seed == 42);
    CHECK(save.session.localHand == 2);
    CHECK(save.session.mode == content::MissionMode::Fight);
    CHECK(save.session.campaignId.empty());
    CHECK(save.session.netMatch == content::SaveNetMatch{});

    // Without these a campaign save records no win, and a resumed save cannot seat a player on an untaken
    // hand.
    input.campaign = kr::menu::CampaignRef{.id = "tsk", .mission = 3};
    input.absentHands = {{.hand = 1, .name = "gone"}};
    const content::SaveFile resumed = makeSaveTemplate(input);
    CHECK(resumed.session.campaignId == "tsk");
    CHECK(resumed.session.campaignMission == 3);
    CHECK(resumed.session.netMatch.hands == input.absentHands);
}
