#pragma once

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
        int location = 0;            // 0 random, -1 spectate, n = map location n
        bool spectator = false;
        bool ready = false;
        bool hasMap = false; // a ready player counts as ready only with the map
        int pingMs = -1;     // < 0 = none shown
    };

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
        bool mapSelected = false;               // a map that allows teams is chosen: enables the team boxes
        std::vector<std::string> locationNames; // map locations 1..n, empty without a map
    };

    // The lobby of a host alone: the host in row 0 (ready, ping 0), every other slot open.
    [[nodiscard]] LobbyPlayers offlineLobby(std::string hostName, int hostFlagSprite);

    // The 26 colours a multiplayer player can pick (ABGR), in the colour list's order after its random row.
    inline constexpr std::size_t kMpColorCount = 26;
    extern const std::array<std::uint32_t, kMpColorCount> kMpColors;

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

}
