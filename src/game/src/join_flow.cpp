#include "join_flow.hpp"

#include <algorithm>
#include <iterator>
#include <utility>
#include <variant>

namespace kr::game {

    namespace {

        JoinError refusalError(const net::JoinRefused& refused) {
            switch (refused.reason) {
            case net::JoinRefusedReason::WrongVersion:
                return {.kind = JoinFailure::WrongBuild, .remoteVersion = 0, .hostLabel = refused.hostLabel};
            case net::JoinRefusedReason::DataFiles:
                return {.kind = JoinFailure::DataFiles};
            case net::JoinRefusedReason::RoomFull:
                return {.kind = JoinFailure::RoomFull};
            case net::JoinRefusedReason::NameTaken:
                return {.kind = JoinFailure::NameTaken};
            }
            return {.kind = JoinFailure::ServerStopped};
        }

        JoinError disconnectError(const net::Received& received) {
            switch (received.reason) {
            case net::DisconnectReason::WrongVersion:
                return {.kind = JoinFailure::WrongProtocol, .remoteVersion = received.remoteVersion};
            case net::DisconnectReason::GameInProgress:
                return {.kind = JoinFailure::GameInProgress};
            case net::DisconnectReason::Kicked:
                return {.kind = JoinFailure::Kicked};
            case net::DisconnectReason::Banned:
                return {.kind = JoinFailure::Banned};
            case net::DisconnectReason::Closed:
            case net::DisconnectReason::TimedOut:
                break;
            }
            return {.kind = JoinFailure::ServerStopped};
        }

    }

    JoinFlow::JoinFlow(std::unique_ptr<net::Transport> transport, net::PeerId host, net::LobbyJoin join,
                       std::uint64_t nowMs)
        : m_transport(std::move(transport)), m_host(host), m_join(std::move(join)), m_startMs(nowMs) {
    }

    void JoinFlow::fail(JoinError error) {
        m_state = JoinState::Failed;
        m_error = std::move(error);
        m_transport->disconnect(
            m_host, net::packDisconnectData(net::DisconnectReason::Closed, net::kProtocolVersion));
    }

    void JoinFlow::poll(std::uint64_t nowMs) {
        if (m_state != JoinState::Connecting && m_state != JoinState::AwaitingPassword) {
            return;
        }
        std::vector<net::Received> entries = m_transport->poll();
        for (std::size_t i = 0; i < entries.size(); ++i) {
            if (handle(entries[i])) {
                if (m_state == JoinState::Joined) {
                    m_link->backlog.assign(std::make_move_iterator(entries.begin() + i + 1),
                                           std::make_move_iterator(entries.end()));
                }
                return;
            }
        }
        if (m_state == JoinState::Connecting && nowMs - m_startMs > kJoinTimeoutMs) {
            fail({.kind = JoinFailure::TimedOut});
        }
    }

    bool JoinFlow::handle(const net::Received& received) {
        if (m_state != JoinState::Connecting && m_state != JoinState::AwaitingPassword) {
            return true;
        }
        if (received.kind == net::ReceivedKind::Connected) {
            m_transport->send(m_host, net::encodeMessage(m_join));
            return false;
        }
        if (received.kind == net::ReceivedKind::Disconnected) {
            // A refusal arrives before the close that follows it, and ends the flow first.
            m_state = JoinState::Failed;
            m_error = disconnectError(received);
            return true;
        }
        const std::optional<net::Message> message = net::decodeMessage(received.bytes);
        if (!message) {
            return false;
        }
        if (std::holds_alternative<net::PasswordRequired>(*message)) {
            m_state = JoinState::AwaitingPassword;
        } else if (const auto* refused = std::get_if<net::JoinRefused>(&*message)) {
            fail(refusalError(*refused));
            return true;
        } else if (const auto* accepted = std::get_if<net::JoinAccepted>(&*message)) {
            m_accepted = *accepted;
        } else if (const auto* state = std::get_if<net::LobbyStateMsg>(&*message)) {
            // A state that does not seat this peer is not the answer to its join.
            const bool seated =
                m_accepted && std::ranges::any_of(state->state.slots, [&](const auto& slot) {
                    return slot.kind == net::LobbySlotKind::Human && slot.peer == m_accepted->peer;
                });
            if (seated) {
                m_state = JoinState::Joined;
                m_link = JoinedLink{.transport = std::move(m_transport),
                                    .host = m_host,
                                    .self = m_accepted->peer,
                                    .rejoinKey = m_accepted->rejoinKey,
                                    .state = state->state,
                                    .backlog = {}};
                return true;
            }
        }
        return false;
    }

    void JoinFlow::submitPassword(std::string password, std::uint64_t nowMs) {
        if (m_state != JoinState::AwaitingPassword) {
            return;
        }
        m_join.password = std::move(password);
        m_state = JoinState::Connecting;
        m_startMs = nowMs;
        m_transport->send(m_host, net::encodeMessage(m_join));
    }

    void JoinFlow::cancel() {
        if (m_state != JoinState::Connecting && m_state != JoinState::AwaitingPassword) {
            return;
        }
        m_state = JoinState::Cancelled;
        m_transport->disconnect(
            m_host, net::packDisconnectData(net::DisconnectReason::Closed, net::kProtocolVersion));
    }

    std::optional<JoinedLink> JoinFlow::takeLink() {
        return std::exchange(m_link, std::nullopt);
    }

}
