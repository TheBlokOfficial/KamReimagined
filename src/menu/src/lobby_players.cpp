#include <kr/menu/lobby_players.hpp>

#include <algorithm>
#include <utility>

namespace kr::menu {

    namespace {

        constexpr int kTopOffset = 68;
        constexpr int kRowStep = 23;
        constexpr int kDivideGap = 5;
        constexpr int kMinSpectatorRows = 2;

        bool isAi(const LobbySlot& slot) noexcept {
            return slot.kind == LobbySlotKind::ClassicAi || slot.kind == LobbySlotKind::AdvancedAi;
        }

        bool validRow(int row) noexcept {
            return row >= 0 && row < kLobbySlots;
        }

        // The viewer may edit the row itself: it is his own and not locked by the host's setup or by his
        // ready state, or the host edits an AI.
        bool canEdit(const LobbyPlayers& players, bool host, int row) noexcept {
            const LobbySlot& slot = players.slots[static_cast<std::size_t>(row)];
            const bool mine = row == players.myRow;
            return (mine && (host || !players.hostDoesSetup) && (host || !slot.ready)) ||
                   (host && isAi(slot));
        }

        bool canEditLocation(const LobbyPlayers& players, bool host, int row) noexcept {
            const LobbySlot& slot = players.slots[static_cast<std::size_t>(row)];
            const bool hostCanEdit = host && players.hostDoesSetup && slot.kind != LobbySlotKind::Closed;
            return canEdit(players, host, row) || hostCanEdit;
        }

    }

    // The values are the colours of the original's multiplayer list.
    const std::array<std::uint32_t, kMpColorCount> kMpColors = {
        0xFF0000EBU, 0xFF076CF8U, 0xFF00B5FFU, 0xFF07FFFFU, 0xFF0EC5A2U, 0xFF88FF88U, 0xFF07FF07U,
        0xFF00A100U, 0xFF134B00U, 0xFF7A9E00U, 0xFFFACE64U, 0xFFFB886DU, 0xFFCC6600U, 0xFF581F00U,
        0xFFCB3972U, 0xFF720468U, 0xFFDE8FFBU, 0xFFFF07FFU, 0xFF4A00A8U, 0xFF00005EU, 0xFF666690U,
        0xFF103C52U, 0xFF519EC9U, 0xFFFFFFFFU, 0xFF838383U, 0xFF1B1B1BU};

    LobbyPlayers offlineLobby(std::string hostName, int hostFlagSprite) {
        LobbyPlayers players;
        LobbySlot& host = players.slots[0];
        host.kind = LobbySlotKind::Human;
        host.name = std::move(hostName);
        host.flagSprite = hostFlagSprite;
        host.ready = true;
        host.hasMap = true;
        host.pingMs = 0;
        players.hostRow = 0;
        players.myRow = 0;
        return players;
    }

    int mpColorIndex(std::uint32_t colorAbgr) noexcept {
        const auto it = std::find(kMpColors.begin(), kMpColors.end(), colorAbgr);
        return colorAbgr != 0 && it != kMpColors.end() ? static_cast<int>(it - kMpColors.begin()) + 1 : 0;
    }

    int spectatorCount(const LobbyPlayers& players) noexcept {
        return static_cast<int>(
            std::count_if(players.slots.begin(), players.slots.end(), [](const LobbySlot& slot) {
                return slot.kind == LobbySlotKind::Human && slot.spectator;
            }));
    }

    int divideRow(int spectators) noexcept {
        return kLobbySlots - std::max(kMinSpectatorRows, spectators);
    }

    int slotRowY(int row, int spectators) noexcept {
        return kTopOffset + row * kRowStep + (row >= divideRow(spectators) ? kDivideGap : 0);
    }

    int divideY(int spectators) noexcept {
        return kTopOffset + divideRow(spectators) * kRowStep;
    }

    int panelHeight(bool spectatorsAllowed) noexcept {
        return kTopOffset + kRowStep * (spectatorsAllowed ? kLobbySlots : kLobbyPlayerSlots) +
               (spectatorsAllowed ? kDivideGap : 0) + 2;
    }

    bool slotDropEnabled(const LobbyPlayers& players, bool host, int row) noexcept {
        if (!host || !validRow(row)) {
            return false;
        }
        const LobbySlot& slot = players.slots[static_cast<std::size_t>(row)];
        if (slot.kind == LobbySlotKind::Human) {
            return false;
        }
        if (slot.kind != LobbySlotKind::Open) {
            return true;
        }
        if (row >= kLobbyPlayerSlots) {
            // Only the seat on the boundary between the open and the closed seats can change.
            const int open = players.spectatorSlotsOpen;
            return kLobbySlots - 1 - row < open ? kLobbySlots - row == open : kLobbySlots - 1 - row == open;
        }
        // Only the first unused row can change, so the list of players has no gaps.
        for (int i = 0; i < row; ++i) {
            if (players.slots[static_cast<std::size_t>(i)].kind == LobbySlotKind::Open) {
                return false;
            }
        }
        return true;
    }

    bool locationDropEnabled(const LobbyPlayers& players, bool host, int row) noexcept {
        return validRow(row) && players.slots[static_cast<std::size_t>(row)].kind != LobbySlotKind::Open &&
               canEditLocation(players, host, row);
    }

    bool teamDropEnabled(const LobbyPlayers& players, bool host, int row) noexcept {
        return validRow(row) && !players.slots[static_cast<std::size_t>(row)].spectator &&
               players.mapSelected && locationDropEnabled(players, host, row);
    }

    bool colorDropEnabled(const LobbyPlayers& players, bool host, int row) noexcept {
        if (!validRow(row) || players.slots[static_cast<std::size_t>(row)].kind == LobbySlotKind::Open) {
            return false;
        }
        const LobbySlot& slot = players.slots[static_cast<std::size_t>(row)];
        return canEdit(players, host, row) || (row == players.myRow && !slot.ready);
    }

    bool colorUsedByOther(const LobbyPlayers& players, int row, std::uint32_t colorAbgr) noexcept {
        for (int i = 0; i < kLobbySlots; ++i) {
            const LobbySlot& slot = players.slots[static_cast<std::size_t>(i)];
            if (i != row && slot.kind != LobbySlotKind::Open && slot.kind != LobbySlotKind::Closed &&
                slot.colorAbgr == colorAbgr) {
                return true;
            }
        }
        return false;
    }

}
