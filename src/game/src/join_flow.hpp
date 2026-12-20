#pragma once

#include <kr/net/message.hpp>
#include <kr/net/transport.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace kr::game {

    // How long the host may stay silent after the connect and after each password sent, in milliseconds.
    inline constexpr std::uint64_t kJoinTimeoutMs = 8000;

    // Where a join stands. Connecting covers the wait for the connect and for the host's answer to the
    // LobbyJoin; AwaitingPassword is the Password window being open.
    enum class JoinState : std::uint8_t { Connecting, AwaitingPassword, Joined, Failed, Cancelled };

    // Why a join failed or a joined peer was thrown out; the shell turns each into the player's text.
    enum class JoinFailure : std::uint8_t {
        WrongProtocol, // the host speaks another protocol version (`remoteVersion`)
        WrongBuild,    // the host's build label differs (`hostLabel`)
        DataFiles,
        RoomFull,
        NameTaken,
        GameInProgress,
        TimedOut, // no answer within kJoinTimeoutMs
        Kicked,
        Banned,
        ServerStopped, // the link closed or timed out without a reason above
    };

    struct JoinError {
        JoinFailure kind = JoinFailure::ServerStopped;
        std::uint8_t remoteVersion = 0; // WrongProtocol only
        std::string hostLabel{};        // WrongBuild only
    };

    // What a joined peer hands to its lobby: the link, the ids on it, and what arrived behind the first
    // state.
    struct JoinedLink {
        std::unique_ptr<net::Transport> transport;
        net::PeerId host = 0;
        net::PeerId self = 0;        // the id the host seats this peer under, from JoinAccepted
        std::uint64_t rejoinKey = 0; // kept in memory for the lifetime of the joined room
        net::LobbyState state;
        std::vector<net::Received> backlog; // entries that followed the first state in the same poll
    };

    // The joiner's side of a join, from the connect to the first lobby state. Not sim state and no clock of
    // its own: every call that can time out takes `nowMs`, a monotonic millisecond reading.
    //
    // The LobbyJoin goes out once the transport reports the host Connected; a PasswordRequired answer opens
    // the password prompt (the timeout stops counting) and submitPassword() sends the join again with it
    // (the timeout counts anew). The join succeeds on the first lobby state that seats the peer the host
    // named in JoinAccepted.
    class JoinFlow {
    public:
        // `transport` is already connecting to `host`; `join` is what the LobbyJoin carries (name, flag,
        // build label, fingerprint). The timeout counts from `nowMs`.
        JoinFlow(std::unique_ptr<net::Transport> transport, net::PeerId host, net::LobbyJoin join,
                 std::uint64_t nowMs);

        // Reads what arrived and applies the timeout. Does nothing after Joined, Failed or Cancelled.
        void poll(std::uint64_t nowMs);

        // Sends the join again with `password`; only in AwaitingPassword. Returns to Connecting.
        void submitPassword(std::string password, std::uint64_t nowMs);

        // Abandons the join and closes the link; only in Connecting and AwaitingPassword.
        void cancel();

        [[nodiscard]] JoinState state() const noexcept { return m_state; }

        // Set exactly when the state is Failed.
        [[nodiscard]] const std::optional<JoinError>& error() const noexcept { return m_error; }

        // The link of a joined flow, once; empty before Joined and after the first call.
        [[nodiscard]] std::optional<JoinedLink> takeLink();

    private:
        void fail(JoinError error);
        // True when the join ended (Joined or Failed) and the entries after `received` are not for it.
        bool handle(const net::Received& received);

        std::unique_ptr<net::Transport> m_transport;
        net::PeerId m_host;
        net::LobbyJoin m_join;
        JoinState m_state = JoinState::Connecting;
        std::uint64_t m_startMs;
        std::optional<net::JoinAccepted> m_accepted;
        std::optional<JoinError> m_error;
        std::optional<JoinedLink> m_link;
    };

}
