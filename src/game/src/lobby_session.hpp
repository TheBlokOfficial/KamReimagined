#pragma once

#include <kr/content/map_catalog.hpp>
#include <kr/content/match_request.hpp>
#include <kr/host/lobby_maps.hpp>
#include <kr/host/lobby_room.hpp>
#include <kr/menu/lobby_chat.hpp>
#include <kr/menu/lobby_players.hpp>
#include <kr/menu/lobby_request.hpp>
#include <kr/net/loopback.hpp>
#include <kr/net/message.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace kr::game {

    // The menu's start location (0 = random, n = the map's 1-based location number) as the wire's (0-based
    // location, kRandomLocation = random), and back. None for the menu's -1 (spectate, which the wire has
    // not) and for numbers the wire cannot carry.
    [[nodiscard]] std::optional<std::uint8_t> wireLocation(int menuLocation) noexcept;
    [[nodiscard]] int menuLocation(std::uint8_t wireLocation) noexcept;

    // The wire's colour (0 = random, n = menu::kMpColors[n - 1]) as the menu's ABGR (0 = random); a colour
    // the list does not have is random.
    [[nodiscard]] std::uint32_t menuColor(std::uint8_t wireColor) noexcept;

    using host::findLobbyMap;
    using host::humanLocations;
    using host::lobbyMap;
    using host::lobbyMatchRequest;
    using host::MapHashLookup;
    using host::takenColors;

    // The room's state as the Players panel of `self` shows it: the rows in the room's order, the owner's row
    // as the host row, `self`'s row as the viewer's own. `map` is the state's map (null without one): its
    // human locations named by `locationFormat` ("%d" = the 1-based number), as the Setup panel names them.
    // A human holds the map when one is chosen and he downloads nothing. Spectator seats and the panel's
    // checkboxes are not in the room, so they stay off. The colours the map's computer places take are
    // derived from `map` and `importData`; without either none is marked, and the room still refuses them.
    [[nodiscard]] menu::LobbyPlayers lobbyPlayers(const net::LobbyState& state, net::PeerId self,
                                                  const content::MapEntry* map,
                                                  std::string_view locationFormat,
                                                  const content::ImportData* importData = nullptr);

    // A request of the lobby page as the messages that ask the room for it, given the room's last `state`
    // and the maps the keys name. Asks the wire has no kind for (computer slots, spectating, the panel's
    // checkboxes, a map not in `maps` or whose hash `mapHash` cannot give) give no message. SetOptions keeps
    // the state's fight bit.
    [[nodiscard]] std::vector<net::Message> wireRequests(const menu::LobbyRequest& request,
                                                         const net::LobbyState& state,
                                                         std::span<const content::MapEntry> maps,
                                                         const MapHashLookup& mapHash);

    // A chat line the room relayed, in the menu's terms.
    struct LobbyChat {
        int senderRow = 0;
        menu::ChatMode mode = menu::ChatMode::All;
        std::string text;
        int target = 0; // the whispered row; meaningful only for a whisper
    };

    // What the room answered, in arrival order: a new state for the page, a chat line, or the match to start.
    // The room sent its MatchStart, but this machine cannot build it: its copy of the map is gone, cannot be
    // read or differs from the one the room picked.
    struct LobbyStartRefused {};

    using LobbyEvent = std::variant<menu::LobbyPlayers, LobbyChat, content::MatchRequest, LobbyStartRefused>;

    // The lobby of a host on this machine: the room (host::LobbyRoom) and the local owner, who talks to it
    // over a loopback pair like any other peer, so the requests and answers go through the wire codec. The
    // owner joins at once. Not sim state; the room's Random locations and seed come from `entropy`.
    class LobbySession {
    public:
        // The room's end of the owner's loopback pair and the owner's peer id; another peer joining the room
        // takes another id.
        static constexpr net::PeerId kRoomPeer = 0;
        static constexpr net::PeerId kOwnerPeer = 1;

        // `maps` are the maps the owner can pick; they must outlive the session. `name` and `flag` are the
        // owner's row (flag = the guiMain sprite of their language flag). `keySource` supplies room secrets.
        // `importData` resolves the flag colours of the maps' computer places, which no player gets; it must
        // outlive the session, and without it no colour counts as taken.
        LobbySession(std::span<const content::MapEntry> maps, std::string locationFormat,
                     std::uint64_t entropy, std::string name, std::uint32_t flag,
                     host::RejoinKeySource keySource, const content::ImportData* importData = nullptr);
        LobbySession(const LobbySession&) = delete;
        LobbySession& operator=(const LobbySession&) = delete;

        // Sends `request` of the lobby page to the room; the answer comes with the next poll().
        void send(const menu::LobbyRequest& request);

        // Lets the room handle what arrived, then takes the owner's answers. A MatchStart ends the lobby: no
        // state and no further start follow it, but chat lines still do, since players keep talking during
        // the match.
        [[nodiscard]] std::vector<LobbyEvent> poll();

        // Opens the room again after its match ended (host::LobbyRoom::reopen with `entropy`) and takes the
        // owner's answer, so players() shows the reopened room. Chat lines that queued meanwhile are kept
        // for the next poll().
        void reopen(std::uint64_t entropy);

        // After the room reopened by itself (an aborted start): drops the owner's unread answers, the old
        // MatchStart among them, and takes the room's state as the owner's; chat lines among the answers are
        // kept for the next poll(). The old MatchStart ended the owner's reading of states, so the reopened
        // state may never reach the owner otherwise.
        void syncState();

        // The room's last state as the owner's Players panel shows it.
        [[nodiscard]] menu::LobbyPlayers players() const;

        // The room's end of the owner's pair, for a host::PeerRouter that reads it (PeerRouter::addLocal).
        [[nodiscard]] net::Transport& roomEnd() noexcept { return *m_link.first; }

        // From now on a host::PeerRouter reads the room's endpoints, the owner's included: poll() no longer
        // calls the room's own poll(), which would also drain the endpoints the router holds.
        void setRouted() noexcept { m_routed = true; }

        // The room, for another peer on this machine to be registered at.
        [[nodiscard]] host::LobbyRoom& room() noexcept { return m_room; }

    private:
        void sendToRoom(const net::Message& message);

        // Moves the chat lines of `events` into m_keptChat.
        void keepChat(std::vector<LobbyEvent> events);

        std::span<const content::MapEntry> m_maps;
        std::string m_locationFormat;
        const content::ImportData* m_importData;
        net::LoopbackPair m_link; // first: the room's end, second: the owner's
        host::LobbyRoom m_room;
        net::LobbyState m_state; // the last state the owner received
        bool m_routed = false;
        std::vector<LobbyChat>
            m_keptChat; // read while the state was being replaced, delivered by the next poll()
    };

}
