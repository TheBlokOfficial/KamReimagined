#pragma once

#include <kr/menu/lobby_chat.hpp>
#include <kr/menu/lobby_players.hpp>

#include <cstdint>
#include <string>

namespace kr::menu {

    // What the player asked of the room from the lobby page while the room lives outside the page (external
    // mode). The page applies nothing itself: the shell forwards the request to the room's host and the
    // answer comes back through LobbyPage::setPlayers. Every number has the menu's meaning (1-based
    // locations or saved hands with 0 = random/unassigned, colour index n = kMpColors[n - 1] with 0 = random,
    // rows of the players panel). The shell converts these values for transport.
    struct LobbyRequest {
        enum class Kind : std::uint8_t {
            Players,     // `players`: a control of the Players panel, as PlayersEvent says
            SetMap,      // host only; `text` = the chosen map's name, empty when the choice was cleared
            SetOptions,  // host only; `value` = game speed step 0..kLobbySpeedSteps, plus `dynamicFog`
            SetReady,    // guest; `value` 1 = ready, 0 = not ready (the opposite of the row's current state)
            Chat,        // `chatMode`, `value` = the whispered row (Whisper only), `text` = the post
            Start,       // host only: the Start button was clicked while enabled
            DownloadMap, // the viewer clicked "Download" for the chosen map he lacks; no wire message yet
            SetPassword, // host only; `text` = the room password, empty removes it
            SetSave      // owner only; `text` = the chosen save's offered name
        };

        Kind kind = Kind::Players;
        PlayersEvent players;
        std::string text;
        int value = 0;
        ChatMode chatMode = ChatMode::All;
        bool dynamicFog = true; // SetOptions only: dynamic fog of war, else classic
    };

}
