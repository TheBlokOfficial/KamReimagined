#pragma once

#include <kr/net/beacon_codec.hpp>
#include <kr/net/beacon_socket.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace kr::net {
    // Loop-driven LAN advertisements. Owns the sending socket for one hosted game or server.
    // All discovery state is transient and independent of simulation state.
    class BeaconAnnouncer {
    public:
        // A null socket or unavailable system entropy disables advertising.
        explicit BeaconAnnouncer(std::unique_ptr<BeaconSocket> sender);

        // Random id for this lifetime, absent when disabled. Pass it to the local listener.
        [[nodiscard]] std::optional<std::uint32_t> instanceId() const noexcept;

        // Supply monotonic milliseconds. Sends immediately, then at most once every 2000 ms,
        // always from the current snapshot. False if disabled or this attempt failed (including
        // invalid metadata). Failures on an open socket are retried at the usual interval.
        bool tick(std::uint64_t nowMs, const BeaconSnapshot& snapshot);

    private:
        std::unique_ptr<BeaconSocket> m_sender;
        std::uint32_t m_instanceId{};
        std::optional<std::uint64_t> m_lastAttemptMs;
    };

    // One compatible server, identified by numeric UDP source address and instanceId.
    // lastHeardMs uses the listener's clock. Join at address and snapshot.gamePort.
    struct BeaconEntry {
        std::string address;
        std::uint32_t instanceId{};
        BeaconSnapshot snapshot;
        std::uint64_t lastHeardMs{};
    };

    // Owns the receiving socket and transient list for one visit to the server list page.
    class BeaconListener {
    public:
        // A null socket leaves the list empty.
        explicit BeaconListener(std::unique_ptr<BeaconSocket> receiver);

        // False on setup failure or after a fatal receive error.
        [[nodiscard]] bool listening() const noexcept;

        // Supply monotonic milliseconds and the optional id to hide on all adapters. Expires
        // rows after 6000 ms of silence even if reception failed. Reads at most 64 datagrams,
        // keeping at most 8 rows per address and 256 total. Returns true if the displayed
        // list may have changed (an updated timestamp alone does not count).
        bool poll(std::uint64_t nowMs, std::optional<std::uint32_t> ownInstanceId = std::nullopt);

        // Clears all rows without reopening the socket.
        void refresh() noexcept;

        // Borrowed in arrival order until the next poll, refresh or destruction.
        [[nodiscard]] std::span<const BeaconEntry> entries() const noexcept;

    private:
        bool record(std::uint64_t nowMs, std::string address, BeaconPacket packet);

        std::unique_ptr<BeaconSocket> m_receiver;
        std::vector<BeaconEntry> m_entries;
    };
}
