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

    namespace {

        constexpr int kSlotOpen = 0;
        constexpr int kSlotClosed = 1;
        constexpr int kSlotClassicAi = 2;
        constexpr int kSlotAdvancedAi = 3;

        // Moves the open row `row` of the players behind the others, so that no open row precedes a used one;
        // the viewer's and the host's row indices follow the slots that moved up.
        void closeGap(LobbyPlayers& players, int row) {
            const auto first = players.slots.begin() + row;
            std::rotate(first, first + 1, players.slots.begin() + kLobbyPlayerSlots);
            const auto follow = [row](int& index) {
                if (index == row) {
                    index = kLobbyPlayerSlots - 1;
                } else if (index > row && index < kLobbyPlayerSlots) {
                    --index;
                }
            };
            follow(players.myRow);
            follow(players.hostRow);
        }

        LobbySlot aiSlot(LobbySlotKind kind) {
            LobbySlot slot;
            slot.kind = kind;
            slot.ready = true;
            slot.hasMap = true;
            return slot;
        }

        // Sets the unused or AI row `row` of the players to slot type `value`.
        void setPlayerRowType(LobbyPlayers& players, int row, int value) {
            LobbySlot& slot = players.slots[static_cast<std::size_t>(row)];
            switch (value) {
            case kSlotOpen:
                slot = LobbySlot{};
                closeGap(players, row);
                break;
            case kSlotClosed:
                slot = LobbySlot{};
                slot.kind = LobbySlotKind::Closed;
                break;
            case kSlotClassicAi:
                slot = aiSlot(LobbySlotKind::ClassicAi);
                break;
            default:
                slot = aiSlot(LobbySlotKind::AdvancedAi);
                break;
            }
        }

        // A change of a guest's location or team takes back his ready state; the host and the AIs stay ready.
        void unready(LobbyPlayers& players, int row) {
            LobbySlot& slot = players.slots[static_cast<std::size_t>(row)];
            if (slot.kind == LobbySlotKind::Human && row != players.hostRow) {
                slot.ready = false;
            }
        }

        bool applySlotType(LobbyPlayers& players, bool host, int row, int value) {
            if (value < kSlotOpen || value > kSlotAdvancedAi || !slotDropEnabled(players, host, row)) {
                return false;
            }
            const LobbySlot& slot = players.slots[static_cast<std::size_t>(row)];
            if (row >= kLobbyPlayerSlots) {
                // The seats are open from the last row up: the new count of open ones puts the boundary here.
                if (value > kSlotClosed || slot.kind != LobbySlotKind::Open) {
                    return false;
                }
                const int open = value == kSlotOpen ? kLobbySlots - row : kLobbySlots - 1 - row;
                const bool changed = open != players.spectatorSlotsOpen;
                players.spectatorSlotsOpen = open;
                return changed;
            }
            const LobbySlotKind target = value == kSlotOpen        ? LobbySlotKind::Open
                                         : value == kSlotClosed    ? LobbySlotKind::Closed
                                         : value == kSlotClassicAi ? LobbySlotKind::ClassicAi
                                                                   : LobbySlotKind::AdvancedAi;
            if (slot.kind == target) {
                return false;
            }
            setPlayerRowType(players, row, value);
            return true;
        }

        bool applyAllSlots(LobbyPlayers& players, bool host, int value) {
            if (!host || value < kSlotOpen || value > kSlotAdvancedAi) {
                return false;
            }
            bool changed = false;
            if (value == kSlotOpen) {
                // Bottom-up: a row that opens drops behind the rows below it.
                for (int row = kLobbyPlayerSlots - 1; row >= 0; --row) {
                    const LobbySlotKind kind = players.slots[static_cast<std::size_t>(row)].kind;
                    if (kind != LobbySlotKind::Human && kind != LobbySlotKind::Open) {
                        setPlayerRowType(players, row, kSlotOpen);
                        changed = true;
                    }
                }
                changed = changed || players.spectatorSlotsOpen != 2;
                players.spectatorSlotsOpen = 2;
                return changed;
            }
            if (value == kSlotClosed) {
                for (int row = 0; row < kLobbyPlayerSlots; ++row) {
                    const LobbySlotKind kind = players.slots[static_cast<std::size_t>(row)].kind;
                    if (kind != LobbySlotKind::Human && kind != LobbySlotKind::Closed) {
                        setPlayerRowType(players, row, kSlotClosed);
                        changed = true;
                    }
                }
                changed = changed || players.spectatorSlotsOpen != 0;
                players.spectatorSlotsOpen = 0;
                return changed;
            }
            // An AI needs a free map location: the map's locations less the humans and the AIs of this type.
            const LobbySlotKind target =
                value == kSlotClassicAi ? LobbySlotKind::ClassicAi : LobbySlotKind::AdvancedAi;
            int available = static_cast<int>(players.locationNames.size());
            for (const LobbySlot& slot : players.slots) {
                available -= slot.kind == LobbySlotKind::Human || slot.kind == target ? 1 : 0;
            }
            for (int row = 0; row < kLobbyPlayerSlots && available > 0; ++row) {
                const LobbySlotKind kind = players.slots[static_cast<std::size_t>(row)].kind;
                if (kind != LobbySlotKind::Human && kind != target) {
                    setPlayerRowType(players, row, value);
                    --available;
                    changed = true;
                }
            }
            return changed;
        }

        bool applyLocation(LobbyPlayers& players, bool host, int row, int value) {
            if (!locationDropEnabled(players, host, row)) {
                return false;
            }
            LobbySlot& slot = players.slots[static_cast<std::size_t>(row)];
            const bool spectate =
                value == -1 && players.spectatorsAllowed && slot.kind == LobbySlotKind::Human;
            const bool known = value == 0 || std::ranges::find(players.locationNumbers, value) !=
                                                 players.locationNumbers.end();
            if (!spectate && !known) {
                return false;
            }
            if (slot.location == value) {
                return false;
            }
            slot.location = value;
            slot.spectator = spectate;
            if (spectate) {
                slot.team = 0;
            }
            unready(players, row);
            return true;
        }

        bool applyTeam(LobbyPlayers& players, bool host, int row, int value) {
            if (value < 0 || value > kLobbyTeams || !teamDropEnabled(players, host, row)) {
                return false;
            }
            LobbySlot& slot = players.slots[static_cast<std::size_t>(row)];
            if (slot.team == value) {
                return false;
            }
            slot.team = value;
            unready(players, row);
            return true;
        }

        bool applyColor(LobbyPlayers& players, bool host, int row, int value) {
            if (value < 0 || value > static_cast<int>(kMpColorCount) ||
                !colorDropEnabled(players, host, row)) {
                return false;
            }
            const std::uint32_t color = value == 0 ? 0 : kMpColors[static_cast<std::size_t>(value) - 1];
            LobbySlot& slot = players.slots[static_cast<std::size_t>(row)];
            if (slot.colorAbgr == color || (color != 0 && colorUsedByOther(players, row, color))) {
                return false;
            }
            slot.colorAbgr = color;
            return true;
        }

        bool setFlag(bool& flag, bool host, int value) {
            if (!host || flag == (value != 0)) {
                return false;
            }
            flag = value != 0;
            return true;
        }

    }

    bool applyPlayersEvent(LobbyPlayers& players, bool host, const PlayersEvent& event) {
        const bool rowGiven = validRow(event.row);
        switch (event.kind) {
        case PlayersEventKind::None:
            return false;
        case PlayersEventKind::SlotType:
            return rowGiven && applySlotType(players, host, event.row, event.value);
        case PlayersEventKind::AllSlots:
            return applyAllSlots(players, host, event.value);
        case PlayersEventKind::Location:
            return rowGiven && applyLocation(players, host, event.row, event.value);
        case PlayersEventKind::Team:
            return rowGiven && applyTeam(players, host, event.row, event.value);
        case PlayersEventKind::Color:
            return rowGiven && applyColor(players, host, event.row, event.value);
        case PlayersEventKind::HostDoesSetup:
            return setFlag(players.hostDoesSetup, host, event.value);
        case PlayersEventKind::Randomize:
            return setFlag(players.randomizeTeamLocations, host, event.value);
        case PlayersEventKind::Spectators:
            // The box cannot be unchecked while a spectator is present.
            return !(event.value == 0 && spectatorCount(players) > 0) &&
                   setFlag(players.spectatorsAllowed, host, event.value);
        case PlayersEventKind::Kick:
        case PlayersEventKind::Ban:
        case PlayersEventKind::Promote:
        case PlayersEventKind::Mute:
            return false; // the loopback lobby has no second human
        }
        return false;
    }

    std::vector<PlayerMenuAction> playerMenuActions(const LobbyPlayers& players, bool host, int row) {
        if (!validRow(row) || row == players.myRow ||
            players.slots[static_cast<std::size_t>(row)].kind != LobbySlotKind::Human) {
            return {};
        }
        if (host) {
            return {PlayerMenuAction::Kick, PlayerMenuAction::Ban, PlayerMenuAction::Promote,
                    PlayerMenuAction::ToggleMute};
        }
        return {PlayerMenuAction::ToggleMute};
    }

}
