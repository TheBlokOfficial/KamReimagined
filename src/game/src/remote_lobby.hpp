#pragma once

#include "join_flow.hpp"
#include "lobby_session.hpp"

#include <kr/content/map_catalog.hpp>
#include <kr/menu/lobby_players.hpp>
#include <kr/menu/lobby_request.hpp>
#include <kr/net/message.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace kr::game {

    // The lobby of a guest: the room lives on another machine and this peer talks to it over the link its
    // JoinFlow opened, with the same requests and events as LobbySession. Not sim state.
    class RemoteLobby {
    public:
        // `maps` and `mapHash` give the guest's own maps and their content hashes; `maps` must outlive the
        // lobby. `link` is a JoinFlow's JoinedLink; its first state is shown by the first poll().
        RemoteLobby(JoinedLink link, std::span<const content::MapEntry> maps, std::string locationFormat,
                    MapHashLookup mapHash);

        // Sends `request` of the lobby page to the host; the answer comes with a later poll().
        void send(const menu::LobbyRequest& request);

        // Takes what the host sent: a new state for the page, chat lines. A state older than the one shown
        // is dropped. When the chosen map is missing here or its content hash differs from the host's and the
        // state does not yet show this peer as lacking it, the host is told (MapMissing), so this peer cannot
        // ready. A MatchStart is ignored. After the
        // link ended, nothing more arrives and left() is set.
        [[nodiscard]] std::vector<LobbyEvent> poll();

        // The last state as this guest's Players panel shows it.
        [[nodiscard]] menu::LobbyPlayers players() const;

        // Why the host link ended (the host kicked or banned this peer, or went away); empty while it is up.
        [[nodiscard]] const std::optional<JoinFailure>& left() const noexcept { return m_left; }

        // Closes the link; the guest leaves the room.
        void leave();

    private:
        void handle(const net::Received& received, std::vector<LobbyEvent>& events);
        void reportMissingMap();

        std::span<const content::MapEntry> m_maps;
        std::string m_locationFormat;
        MapHashLookup m_mapHash;
        JoinedLink m_link;
        net::LobbyState m_state; // the last state received
        bool m_showFirst = true;
        std::optional<JoinFailure> m_left;
    };

}
