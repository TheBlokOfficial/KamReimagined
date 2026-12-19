#pragma once

#include <kr/net/beacon_socket.hpp>
#include <kr/net/lan_details.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <random>

namespace kr::net {
    // The selected server row, copied from its BeaconEntry. A change of any field is a new selection.
    struct LanTarget {
        BeaconEndpoint endpoint;
        std::uint32_t instanceId{};
        std::uint16_t gamePort{};
        bool locked{};
        std::uint64_t firstHeardMs{};

        bool operator==(const LanTarget&) const = default;
    };

    // A completed measurement. details is empty for a locked target.
    struct LanProbe {
        std::uint32_t pingMs{};
        LanDetails details;

        bool operator==(const LanProbe&) const = default;
    };

    // Queries only the selected server. Sends on selection and then every 2000 ms with one request
    // outstanding, a 1000 ms deadline and at least 250 ms between any two requests. Replies must
    // match the endpoint, instance, game port and the nonce of the outstanding request.
    // Transient state, independent of simulation state.
    class LanDetailsClient {
    public:
        // A null socket or unavailable system entropy leaves the result empty.
        explicit LanDetailsClient(std::unique_ptr<BeaconSocket> socket);

        // Supply monotonic milliseconds and the selected row, or nullopt for none. Any change of
        // target, a timeout or a socket failure clears the result. Reads at most 8 datagrams.
        void update(std::uint64_t nowMs, const std::optional<LanTarget>& selected);

        // Latest answer for the current target. Ping is the request-to-reply time in milliseconds.
        [[nodiscard]] const std::optional<LanProbe>& result() const noexcept;

    private:
        void cancel() noexcept;
        void drain(std::uint64_t nowMs);
        void send(std::uint64_t nowMs);

        std::unique_ptr<BeaconSocket> m_socket;
        std::mt19937_64 m_nonces;
        std::optional<LanTarget> m_target;
        std::optional<LanRequest> m_pending;
        std::uint64_t m_sentMs{};
        std::uint64_t m_dueMs{};
        std::optional<std::uint64_t> m_lastSendMs;
        std::optional<LanProbe> m_result;
    };
}
