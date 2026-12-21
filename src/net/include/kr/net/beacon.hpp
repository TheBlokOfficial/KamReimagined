#pragma once

#include <kr/net/beacon_codec.hpp>
#include <kr/net/beacon_socket.hpp>
#include <kr/net/lan_details.hpp>

#include <cstdint>
#include <functional>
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

        // Current public details for a details reply. Called once per accepted request, so it reads the
        // live lobby. Return an empty value while the room is locked: only the ping is then answered.
        using DetailsSource = std::function<LanDetails()>;

        // Supply monotonic milliseconds. Sends immediately, then at most once every 2000 ms,
        // always from the current snapshot. False if disabled or this attempt failed (including
        // invalid metadata). Failures on an open socket are retried at the usual interval.
        // On every call, after the first successful broadcast, answers details requests that name
        // this instance and snapshot.gamePort: at most 8 datagrams are read, and at most 32
        // replies are sent per second, each to the request's source and smaller than the request.
        // Without a source the requests are ignored.
        bool tick(std::uint64_t nowMs, const BeaconSnapshot& snapshot, const DetailsSource& details = {});

        // True when the last broadcast attempt failed because the snapshot cannot be encoded, not because
        // the socket refused the datagram; tells the two causes of a false tick() apart.
        [[nodiscard]] bool snapshotRejected() const noexcept { return m_snapshotRejected; }

    private:
        bool m_snapshotRejected = false;
        void answer(std::uint64_t nowMs, std::uint16_t gamePort, const DetailsSource& details);

        std::unique_ptr<BeaconSocket> m_sender;
        std::uint32_t m_instanceId{};
        std::optional<std::uint64_t> m_lastAttemptMs;
        bool m_broadcastOnce{};
        std::uint64_t m_windowStartMs{};
        int m_windowReplies{};
    };

    // One compatible server, identified by numeric UDP source address and instanceId.
    // lastHeardMs and firstHeardMs use the listener's clock; firstHeardMs changes when the row
    // is created again after expiry or refresh. Join at address and snapshot.gamePort. Details
    // queries go to address and sourcePort, the latest UDP source port of its beacon.
    struct BeaconEntry {
        std::string address;
        std::uint32_t instanceId{};
        BeaconSnapshot snapshot;
        std::uint64_t lastHeardMs{};
        std::uint16_t sourcePort{};
        std::uint64_t firstHeardMs{};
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
        bool record(std::uint64_t nowMs, BeaconEndpoint source, BeaconPacket packet);

        std::unique_ptr<BeaconSocket> m_receiver;
        std::vector<BeaconEntry> m_entries;
    };
}
