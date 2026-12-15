#include "remote_lobby.hpp"

#include <algorithm>
#include <utility>
#include <variant>

namespace kr::game {

    namespace {

        // MapMissing wants the size of the missing map; the guest cannot know it and no download exists yet,
        // so any positive value marks the map as lacking.
        constexpr std::uint32_t kUnknownMapSize = 1;

    }

    RemoteLobby::RemoteLobby(JoinedLink link, std::span<const content::MapEntry> maps,
                             std::string locationFormat, MapHashLookup mapHash)
        : m_maps(maps), m_locationFormat(std::move(locationFormat)), m_mapHash(std::move(mapHash)),
          m_link(std::move(link)), m_state(m_link.state) {
    }

    void RemoteLobby::send(const menu::LobbyRequest& request) {
        if (m_left) {
            return;
        }
        for (const net::Message& message : wireRequests(request, m_state, m_maps, m_mapHash)) {
            static_cast<void>(m_link.transport->send(m_link.host, net::encodeMessage(message)));
        }
    }

    void RemoteLobby::leave() {
        if (!m_left) {
            m_left = JoinFailure::ServerStopped;
            m_link.transport->disconnect(
                m_link.host, net::packDisconnectData(net::DisconnectReason::Closed, net::kProtocolVersion));
        }
    }

    menu::LobbyPlayers RemoteLobby::players() const {
        return lobbyPlayers(m_state, m_link.self, findLobbyMap(m_maps, m_state.mapKey), m_locationFormat);
    }

    std::vector<LobbyEvent> RemoteLobby::poll() {
        std::vector<LobbyEvent> events;
        if (m_left) {
            return events;
        }
        if (m_showFirst) {
            m_showFirst = false;
            events.emplace_back(players());
            reportMissingMap();
        }
        for (net::Received& received : std::exchange(m_link.backlog, {})) {
            handle(received, events);
        }
        for (const net::Received& received : m_link.transport->poll()) {
            handle(received, events);
        }
        return events;
    }

    void RemoteLobby::handle(const net::Received& received, std::vector<LobbyEvent>& events) {
        if (m_left) {
            return;
        }
        if (received.kind == net::ReceivedKind::Disconnected) {
            switch (received.reason) {
            case net::DisconnectReason::Kicked:
                m_left = JoinFailure::Kicked;
                break;
            case net::DisconnectReason::Banned:
                m_left = JoinFailure::Banned;
                break;
            default:
                m_left = JoinFailure::ServerStopped;
                break;
            }
            return;
        }
        if (received.kind != net::ReceivedKind::Data) {
            return;
        }
        const std::optional<net::Message> message = net::decodeMessage(received.bytes);
        if (!message) {
            return;
        }
        if (const auto* state = std::get_if<net::LobbyStateMsg>(&*message)) {
            if (state->state.version < m_state.version) {
                return;
            }
            m_state = state->state;
            events.emplace_back(players());
            reportMissingMap();
        } else if (const auto* line = std::get_if<net::LobbyChatLine>(&*message)) {
            events.emplace_back(LobbyChat{.senderRow = line->senderRow,
                                          .mode = static_cast<menu::ChatMode>(line->mode),
                                          .text = line->text});
        }
    }

    void RemoteLobby::reportMissingMap() {
        if (m_state.mapKey.empty()) {
            return;
        }
        const auto own = std::ranges::find_if(m_state.slots, [&](const net::LobbySlotState& slot) {
            return slot.kind == net::LobbySlotKind::Human && slot.peer == m_link.self;
        });
        if (own == m_state.slots.end() || own->mapBytesTotal != 0) {
            return;
        }
        const content::MapEntry* map = findLobbyMap(m_maps, m_state.mapKey);
        const std::optional<std::uint32_t> hash = map != nullptr ? m_mapHash(*map) : std::nullopt;
        if (hash && *hash == m_state.mapHash) {
            return;
        }
        static_cast<void>(m_link.transport->send(
            m_link.host,
            net::encodeMessage(net::LobbyRequest{
                .kind = net::LobbyRequestKind::MapMissing, .row = 0, .value = kUnknownMapSize, .text = {}})));
    }

}
