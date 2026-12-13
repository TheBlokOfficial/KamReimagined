#include "dev_guest.hpp"

#include <string>
#include <utility>
#include <variant>

namespace kr::game {

    namespace {

        constexpr const char* kGuestName = "Guest";
        constexpr const char* kEchoPrefix = "Echo: ";

        std::optional<std::size_t> rowOfPeer(const net::LobbyState& state, net::PeerId peer) {
            for (std::size_t row = 0; row < state.slots.size(); ++row) {
                const net::LobbySlotState& slot = state.slots[row];
                if (slot.kind == net::LobbySlotKind::Human && slot.peer == peer) {
                    return row;
                }
            }
            return std::nullopt;
        }

    }

    DevGuest::DevGuest(host::LobbyRoom& room, net::PeerId roomPeer)
        : m_link(net::makeLoopbackPair(roomPeer, kGuestPeer)), m_roomPeer(roomPeer) {
        static_cast<void>(room.addPeer(*m_link.first, kGuestPeer));
        send(net::LobbyJoin{.name = kGuestName, .flag = 0});
    }

    void DevGuest::send(const net::Message& message) {
        static_cast<void>(m_link.second->send(m_roomPeer, net::encodeMessage(message)));
    }

    void DevGuest::step(const net::LobbyState& roomState) {
        if (m_gone) {
            return;
        }
        if (rowOfPeer(roomState, kGuestPeer)) {
            m_seated = true;
        } else if (m_seated) {
            m_gone = true;
            return;
        }
        for (const net::Received& received : m_link.second->poll()) {
            const std::optional<net::Message> message = net::decodeMessage(received.bytes);
            if (!message) {
                continue;
            }
            if (const auto* state = std::get_if<net::LobbyStateMsg>(&*message)) {
                if (state->state.version >= m_state.version) {
                    m_state = state->state;
                    m_row = rowOfPeer(m_state, kGuestPeer);
                }
            } else if (const auto* line = std::get_if<net::LobbyChatLine>(&*message)) {
                // Only lines of other peers are echoed: the echo comes back as a line of the guest's own row.
                if (m_row && line->senderRow != *m_row && line->mode == net::LobbyChatMode::All) {
                    send(net::LobbyChatPost{
                        .mode = net::LobbyChatMode::All, .target = 0, .text = kEchoPrefix + line->text});
                }
            }
        }
        // A new map or option takes the ready back (a new state version), so it is asked again per version.
        if (m_row && !m_state.mapKey.empty() && !m_state.slots[*m_row].ready &&
            m_readyAskedAt != m_state.version) {
            m_readyAskedAt = m_state.version;
            send(
                net::LobbyRequest{.kind = net::LobbyRequestKind::SetReady, .row = 0, .value = 1, .text = {}});
        }
    }

}
