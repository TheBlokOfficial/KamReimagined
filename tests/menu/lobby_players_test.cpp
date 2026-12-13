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

namespace {

    PlayersEvent event(PlayersEventKind kind, int row, int value) {
        return {kind, row, value};
    }

    int countKind(const LobbyPlayers& lobby, LobbySlotKind kind) {
        int count = 0;
        for (const LobbySlot& slot : lobby.slots) {
            count += slot.kind == kind ? 1 : 0;
        }
        return count;
    }

}

TEST_CASE("A slot-type command fills the first open row only and leaves no gap when a row opens again",
          "[menu][lobby]") {
    LobbyPlayers lobby = offlineLobby("Host", 7);
    CHECK_FALSE(applyPlayersEvent(lobby, true, event(PlayersEventKind::SlotType, 2, 2)));
    REQUIRE(applyPlayersEvent(lobby, true, event(PlayersEventKind::SlotType, 1, 2)));
    REQUIRE(applyPlayersEvent(lobby, true, event(PlayersEventKind::SlotType, 2, 1)));
    REQUIRE(applyPlayersEvent(lobby, true, event(PlayersEventKind::SlotType, 3, 3)));
    CHECK(lobby.slots[1].kind == LobbySlotKind::ClassicAi);
    CHECK(lobby.slots[3].kind == LobbySlotKind::AdvancedAi);

    // Opening the first AI moves the rows below it up, so the open row ends up behind them.
    REQUIRE(applyPlayersEvent(lobby, true, event(PlayersEventKind::SlotType, 1, 0)));
    CHECK(lobby.slots[1].kind == LobbySlotKind::Closed);
    CHECK(lobby.slots[2].kind == LobbySlotKind::AdvancedAi);
    CHECK(lobby.slots[3].kind == LobbySlotKind::Open);
    CHECK(lobby.slots[0].kind == LobbySlotKind::Human);
}

TEST_CASE("A guest cannot change the slots, and a human row is never overwritten", "[menu][lobby]") {
    LobbyPlayers lobby = offlineLobby("Host", 7);
    CHECK_FALSE(applyPlayersEvent(lobby, false, event(PlayersEventKind::SlotType, 1, 2)));
    CHECK_FALSE(applyPlayersEvent(lobby, false, event(PlayersEventKind::AllSlots, 0, 1)));
    CHECK_FALSE(applyPlayersEvent(lobby, false, event(PlayersEventKind::Spectators, 0, 1)));
    CHECK_FALSE(applyPlayersEvent(lobby, true, event(PlayersEventKind::SlotType, 0, 1)));
    CHECK(lobby.slots[0].kind == LobbySlotKind::Human);
}

TEST_CASE("The All column opens bottom-up, closes every non-human row and adds no AI without a map",
          "[menu][lobby]") {
    LobbyPlayers lobby = offlineLobby("Host", 7);
    REQUIRE(applyPlayersEvent(lobby, true, event(PlayersEventKind::AllSlots, 1, 1)));
    CHECK(countKind(lobby, LobbySlotKind::Closed) == kLobbyPlayerSlots - 1);
    CHECK(lobby.slots[0].kind == LobbySlotKind::Human);
    CHECK(lobby.spectatorSlotsOpen == 0);

    CHECK_FALSE(applyPlayersEvent(lobby, true, event(PlayersEventKind::AllSlots, 1, 2)));
    CHECK(countKind(lobby, LobbySlotKind::ClassicAi) == 0);

    lobby.locationNames = {"A", "B", "C"};
    lobby.locationNumbers = {1, 2, 3};
    REQUIRE(applyPlayersEvent(lobby, true, event(PlayersEventKind::AllSlots, 1, 3)));
    CHECK(countKind(lobby, LobbySlotKind::AdvancedAi) == 2); // three locations, one taken by the host

    REQUIRE(applyPlayersEvent(lobby, true, event(PlayersEventKind::AllSlots, 1, 0)));
    CHECK(countKind(lobby, LobbySlotKind::Open) == kLobbySlots - 1); // the spectator seats are open rows too
    CHECK(lobby.slots[1].kind == LobbySlotKind::Open);
    CHECK(lobby.spectatorSlotsOpen == 2);
}

TEST_CASE("Own colour, location and team follow the enable rules and a taken colour is refused",
          "[menu][lobby]") {
    LobbyPlayers lobby = offlineLobby("Host", 7);
    // The host is ready, and may still change his colour.
    REQUIRE(applyPlayersEvent(lobby, true, event(PlayersEventKind::Color, 0, 3)));
    CHECK(lobby.slots[0].colorAbgr == kMpColors[2]);

    REQUIRE(applyPlayersEvent(lobby, true, event(PlayersEventKind::SlotType, 1, 2)));
    lobby.slots[1].colorAbgr = kMpColors[4];
    CHECK_FALSE(applyPlayersEvent(lobby, true, event(PlayersEventKind::Color, 0, 5)));
    CHECK(lobby.slots[0].colorAbgr == kMpColors[2]);

    // No map: only "Random" and no team.
    CHECK_FALSE(applyPlayersEvent(lobby, true, event(PlayersEventKind::Location, 0, 1)));
    CHECK_FALSE(applyPlayersEvent(lobby, true, event(PlayersEventKind::Team, 0, 2)));
    // A map whose locations 1 and 3 are computer-only: a human can take 2 and 4, whatever their position.
    lobby.locationNames = {"A", "B"};
    lobby.locationNumbers = {2, 4};
    lobby.mapSelected = true;
    CHECK_FALSE(applyPlayersEvent(lobby, true, event(PlayersEventKind::Location, 0, 1)));
    CHECK_FALSE(applyPlayersEvent(lobby, true, event(PlayersEventKind::Location, 0, 3)));
    CHECK_FALSE(applyPlayersEvent(lobby, true, event(PlayersEventKind::Location, 0, 5)));
    REQUIRE(applyPlayersEvent(lobby, true, event(PlayersEventKind::Location, 0, 4)));
    REQUIRE(applyPlayersEvent(lobby, true, event(PlayersEventKind::Team, 0, 2)));
    CHECK(lobby.slots[0].location == 4);
    CHECK(lobby.slots[0].team == 2);
    CHECK(lobby.slots[0].ready); // the host and the AIs stay ready
}

TEST_CASE("Spectators cannot be switched off while one is present", "[menu][lobby]") {
    LobbyPlayers lobby = offlineLobby("Host", 7);
    REQUIRE(applyPlayersEvent(lobby, true, event(PlayersEventKind::Spectators, 0, 1)));
    CHECK(lobby.spectatorsAllowed);
    lobby.slots[0].spectator = true;
    CHECK_FALSE(applyPlayersEvent(lobby, true, event(PlayersEventKind::Spectators, 0, 0)));
    CHECK(lobby.spectatorsAllowed);
    lobby.slots[0].spectator = false;
    REQUIRE(applyPlayersEvent(lobby, true, event(PlayersEventKind::Spectators, 0, 0)));
    CHECK_FALSE(lobby.spectatorsAllowed);
}

TEST_CASE("The player menu is for another human only: the host gets four items, a guest the mute",
          "[menu][lobby]") {
    LobbyPlayers lobby = offlineLobby("Host", 7);
    lobby.slots[1].kind = LobbySlotKind::Human;
    lobby.slots[2].kind = LobbySlotKind::ClassicAi;
    lobby.slots[3].kind = LobbySlotKind::Closed;
    using Action = PlayerMenuAction;
    CHECK(playerMenuActions(lobby, true, 1) ==
          std::vector<Action>{Action::Kick, Action::Ban, Action::Promote, Action::ToggleMute});
    CHECK(playerMenuActions(lobby, false, 1) == std::vector<Action>{Action::ToggleMute});
    CHECK(playerMenuActions(lobby, true, 0).empty()); // the viewer himself
    CHECK(playerMenuActions(lobby, true, 2).empty()); // an AI
    CHECK(playerMenuActions(lobby, true, 3).empty()); // a closed row
    CHECK(playerMenuActions(lobby, true, 4).empty()); // an open row
    CHECK(playerMenuActions(lobby, true, kLobbySlots).empty());
}
