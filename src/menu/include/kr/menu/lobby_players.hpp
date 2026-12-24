#pragma once

#include <kr/content/mp_colors.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace kr::menu {

    inline constexpr int kLobbySlots = 14;       // rows of the players panel
    inline constexpr int kLobbyPlayerSlots = 12; // rows 12 and 13 are the spectator seats
    inline constexpr int kLobbyTeams = 6;

    enum class LobbySlotKind : std::uint8_t { Open, Human, ClassicAi, AdvancedAi, Closed };

    // One row of the lobby players panel. A UI model, not simulation state: the network layer owns the real
    // room. An Open slot is an unused row; its other fields are ignored.
    struct LobbySlot {
        LobbySlotKind kind = LobbySlotKind::Open;
        std::string name;
        int flagSprite = 0;          // guiMain id of a human's language flag, 0 none
        std::uint32_t colorAbgr = 0; // one of kMpColors, 0 = unset (random)
        int team = 0;                // 0 none, 1..kLobbyTeams
        int location = 0;            // 1-based map location or saved hand; 0 random/unassigned, -1 spectate
        bool spectator = false;
        bool ready = false;
        bool hasMap = false;             // a ready player counts as ready only with the map
        std::uint32_t downloadDone = 0;  // bytes of the missing map received so far
        std::uint32_t downloadTotal = 0; // bytes of the missing map, 0 = the player has the map
        int pingMs = -1;                 // < 0 = none shown
        std::uint32_t playerId = 0;      // a human's stable id (his peer id; rows move), 0 none
        bool muted = false;              // the viewer muted this human: the flag is dimmed, his chat dropped
    };

    // What the viewer's Setup panel offers while they lack the chosen map: the "Download" button, the
    // progress bar of a running download, or neither when the room sends no maps.
    enum class MapDownloadView : std::uint8_t { Button, Bar, None };

    // The players panel as a view of this model. `slots` are in display order (host first, spectators
    // last): the panel never reorders them.
    struct LobbyPlayers {
        std::array<LobbySlot, kLobbySlots> slots;
        int hostRow = -1;           // -1 = no host row (no star)
        int myRow = 0;              // the viewer's own row
        int spectatorSlotsOpen = 0; // 0..2 open spectator seats, taken from row 13 up
        bool spectatorsAllowed = false;
        bool hostDoesSetup = false;
        bool randomizeTeamLocations = false;
        bool passwordSet = false;
        bool mapSelected = false;   // a map that allows teams is chosen: enables the team boxes
        bool colorsBlocked = false; // the chosen map fixes the colours: disables the colour boxes
        // The colours of kMpColors the chosen map's computer places have: no player can pick them.
        std::vector<std::uint32_t> takenColors;
        // The 1-based map location numbers and their labels, or in save mode the 1-based hand numbers
        // and their saved owners' names. The vectors have the same size; slot.location holds a number.
        std::vector<int> locationNumbers;
        std::vector<std::string> locationNames;
        // The name of the map the room has chosen, empty without one; it names a map the viewer lacks.
        std::string mapName;
        // The name of the viewer's own map for it, which differs from mapName for a downloaded copy; empty
        // when they have none.
        std::string heldMapName;
        MapDownloadView mapDownload = MapDownloadView::Button;
        std::string saveName;                  // the selected save's name, empty in map mode
        std::vector<std::string> offeredSaves; // names in host display order
        // The room's game speed step, 0..kLobbySpeedSteps (the multiplier is 1 + step / 10).
        int speedStep = 0;
        bool dynamicFog = true; // the room's fog of war: dynamic, else classic
    };

    // The lobby of a host alone: the host in row 0 (ready, ping 0), every other slot open.
    [[nodiscard]] LobbyPlayers offlineLobby(std::string hostName, int hostFlagSprite);

    // The 26 colours a multiplayer player can pick (ABGR), in the colour list's order after its random row.
    using content::kMpColorCount;
    using content::kMpColors;

    // The 1-based index of `colorAbgr` in kMpColors, 0 for an unset or unknown colour.
    [[nodiscard]] int mpColorIndex(std::uint32_t colorAbgr) noexcept;

    // Human slots marked as spectators.
    [[nodiscard]] int spectatorCount(const LobbyPlayers& players) noexcept;

    // First row below the spectator divide: kLobbySlots - max(2, spectators).
    [[nodiscard]] int divideRow(int spectatorCount) noexcept;
    // The top of row `row` in the panel (the rows from the divide on sit 5 px lower) and the divide's top.
    [[nodiscard]] int slotRowY(int row, int spectatorCount) noexcept;
    [[nodiscard]] int divideY(int spectatorCount) noexcept;
    // 346 without spectators, 397 with them.
    [[nodiscard]] int panelHeight(bool spectatorsAllowed) noexcept;

    // The enable rules of the controls of row `row` as the viewer sees them (`host`: the viewer is the host).
    // The slot-type box is enabled only for the host, on the first open row of the players and on the
    // boundary row of the spectator seats; a row with a human has none.
    [[nodiscard]] bool slotDropEnabled(const LobbyPlayers& players, bool host, int row) noexcept;
    [[nodiscard]] bool locationDropEnabled(const LobbyPlayers& players, bool host, int row) noexcept;
    [[nodiscard]] bool teamDropEnabled(const LobbyPlayers& players, bool host, int row) noexcept;
    [[nodiscard]] bool colorDropEnabled(const LobbyPlayers& players, bool host, int row) noexcept;

    // True when another used slot than `row` has colour `colorAbgr` (exact match).
    [[nodiscard]] bool colorUsedByOther(const LobbyPlayers& players, int row,
                                        std::uint32_t colorAbgr) noexcept;

    // What the viewer asked of the players panel with one control. `row` is the slot's row (unused by the
    // panel-level checkboxes and AllSlots); `value` depends on the kind.
    enum class PlayersEventKind : std::uint8_t {
        None,
        SlotType,      // value: 0 open, 1 closed, 2 classic AI, 3 advanced AI
        AllSlots,      // the "All" column of a slot box: value as SlotType, applied to every non-human row
        Location,      // value: 1-based map location or saved hand; 0 random/unassigned, -1 spectate
        Team,          // value: 0 none, 1..kLobbyTeams
        Color,         // value: 0 random, n = kMpColors[n - 1]
        HostDoesSetup, // value: 1 checked, 0 unchecked
        Randomize,     // value as HostDoesSetup
        Spectators,    // value as HostDoesSetup
        Kick,          // the player menu's choices; row is the target's row, value unused
        Ban,
        Promote,
        Mute, // toggles the mute of the row's human; handled by the lobby page, never sent on
    };

    // The items of the player menu, in order.
    enum class PlayerMenuAction : std::uint8_t { Kick, Ban, Promote, ToggleMute };

    // The player menu of row `row` for the viewer (`host`: he is the host): empty unless the row holds a
    // human other than the viewer; the host gets Kick, Ban, Promote and ToggleMute, a guest ToggleMute.
    [[nodiscard]] std::vector<PlayerMenuAction> playerMenuActions(const LobbyPlayers& players, bool host,
                                                                  int row);

    struct PlayersEvent {
        PlayersEventKind kind = PlayersEventKind::None;
        int row = 0;
        int value = 0;
    };

    // The loopback room: applies `event`, asked by the viewer (`host`: he is the host), to the model the way
    // the host of a room would. An event the controls would not allow the viewer (a disabled box, a colour
    // another slot holds, a location outside the map, spectators off while one is present) changes nothing.
    // Humans are never touched by a slot-type command; an open row of the players leaves no gap before it,
    // and changing a guest's location or team clears his ready state. An AI is added to the "All" column only
    // as far as the map has free locations, so without a map none. Returns whether the model changed.
    // Deterministic, no state outside `players`.
    bool applyPlayersEvent(LobbyPlayers& players, bool host, const PlayersEvent& event);

}
