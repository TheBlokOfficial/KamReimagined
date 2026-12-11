#include <kr/menu/lobby_players.hpp>

#include <catch2/catch_test_macros.hpp>

using namespace kr::menu;

TEST_CASE("The lobby rows sit at Remake's heights around the spectator divide", "[menu][lobby]") {
    CHECK(slotRowY(0, 0) == 68);
    CHECK(slotRowY(11, 0) == 321);
    CHECK(divideY(0) == 344);
    CHECK(slotRowY(12, 0) == 349);
    // Three spectators move the divide up to row 11.
    CHECK(divideY(3) == 321);
    CHECK(slotRowY(10, 3) == 298);
    CHECK(slotRowY(11, 3) == 326);
    CHECK(panelHeight(false) == 346);
    CHECK(panelHeight(true) == 397);
}

TEST_CASE("The multiplayer colour list has Remake's 26 colours", "[menu][lobby]") {
    CHECK(kMpColors.size() == 26);
    CHECK(kMpColors.front() == 0xFF0000EBU);
    CHECK(kMpColors.back() == 0xFF1B1B1BU);
    CHECK(mpColorIndex(0xFF0000EBU) == 1);
    CHECK(mpColorIndex(0xFF1B1B1BU) == 26);
    CHECK(mpColorIndex(0) == 0);
    CHECK(mpColorIndex(0xFF123456U) == 0);
}

TEST_CASE("A host alone sees himself in row 0 and one open slot box", "[menu][lobby]") {
    const LobbyPlayers lobby = offlineLobby("Host", 7);
    REQUIRE(lobby.hostRow == 0);
    CHECK(lobby.slots[0].kind == LobbySlotKind::Human);
    CHECK(lobby.slots[0].name == "Host");
    CHECK(lobby.slots[0].ready);
    for (int row = 1; row < kLobbySlots; ++row) {
        CHECK(lobby.slots[static_cast<std::size_t>(row)].kind == LobbySlotKind::Open);
    }

    CHECK_FALSE(slotDropEnabled(lobby, true, 0));
    CHECK(slotDropEnabled(lobby, true, 1));
    CHECK_FALSE(slotDropEnabled(lobby, true, 2));
    CHECK_FALSE(slotDropEnabled(lobby, true, 12));
    CHECK(slotDropEnabled(lobby, true, 13)); // the boundary seat: closed, none open
    CHECK(locationDropEnabled(lobby, true, 0));
    CHECK_FALSE(teamDropEnabled(lobby, true, 0)); // no map selected
    CHECK(colorDropEnabled(lobby, true, 0));
    CHECK_FALSE(locationDropEnabled(lobby, true, 1));
    CHECK_FALSE(colorDropEnabled(lobby, true, 1));
}

TEST_CASE("A guest edits only his own unlocked row and never the slot types", "[menu][lobby]") {
    LobbyPlayers lobby = offlineLobby("Host", 0);
    lobby.slots[1].kind = LobbySlotKind::Human;
    lobby.slots[1].name = "Guest";
    lobby.myRow = 1;
    lobby.mapSelected = true;

    CHECK(locationDropEnabled(lobby, false, 1));
    CHECK(teamDropEnabled(lobby, false, 1));
    CHECK(colorDropEnabled(lobby, false, 1));
    CHECK_FALSE(locationDropEnabled(lobby, false, 0));
    CHECK_FALSE(slotDropEnabled(lobby, false, 2));

    lobby.slots[1].ready = true;
    CHECK_FALSE(locationDropEnabled(lobby, false, 1));
    CHECK_FALSE(colorDropEnabled(lobby, false, 1));

    lobby.slots[1].ready = false;
    lobby.hostDoesSetup = true;
    CHECK_FALSE(locationDropEnabled(lobby, false, 1));
    CHECK(colorDropEnabled(lobby, false, 1)); // the colour stays his own while he is not ready
}

TEST_CASE("The host edits an AI row, and a spectator seat boundary follows the open seats", "[menu][lobby]") {
    LobbyPlayers lobby = offlineLobby("Host", 0);
    lobby.slots[1].kind = LobbySlotKind::ClassicAi;
    lobby.slots[1].name = "AI";
    CHECK(slotDropEnabled(lobby, true, 1));
    CHECK(locationDropEnabled(lobby, true, 1));
    CHECK(colorDropEnabled(lobby, true, 1));
    CHECK(slotDropEnabled(lobby, true, 2)); // first unused row now

    lobby.spectatorSlotsOpen = 1;
    CHECK(slotDropEnabled(lobby, true, 13)); // the last open seat can close
    CHECK(slotDropEnabled(lobby, true, 12)); // the first closed seat can open
    lobby.spectatorSlotsOpen = 2;
    CHECK_FALSE(slotDropEnabled(lobby, true, 13));
    CHECK(slotDropEnabled(lobby, true, 12));
}
