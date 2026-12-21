#include <kr/net/beacon.hpp>
#include <kr/net/message.hpp>

#include <array>
#include <random>
#include <stdexcept>
#include <utility>

namespace kr::net {
    namespace {
        constexpr std::uint64_t kIntervalMs = 2000;
        constexpr std::uint64_t kExpiryMs = 6000;
        constexpr std::size_t kMaxEntries = 256;
        constexpr std::size_t kMaxPerAddress = 8;
        constexpr int kMaxDatagramsPerPoll = 64;
        constexpr int kMaxRequestsPerTick = 8;
        constexpr int kMaxRepliesPerSecond = 32;
    }

    BeaconAnnouncer::BeaconAnnouncer(std::unique_ptr<BeaconSocket> sender) : m_sender(std::move(sender)) {
        if (m_sender) {
            try {
                m_instanceId = std::random_device{}();
            } catch (const std::runtime_error&) {
                // Discovery is optional. A failed entropy source must not prevent hosting.
                m_sender.reset();
            }
        }
    }

    std::optional<std::uint32_t> BeaconAnnouncer::instanceId() const noexcept {
        return m_sender ? std::optional{m_instanceId} : std::nullopt;
    }

    bool BeaconAnnouncer::tick(std::uint64_t nowMs, const BeaconSnapshot& snapshot,
                               const DetailsSource& details) {
        if (!m_sender) {
            return false;
        }
        bool ok = true;
        if (!m_lastAttemptMs || nowMs - *m_lastAttemptMs >= kIntervalMs) {
            m_lastAttemptMs = nowMs;
            const auto bytes = encodeBeacon(m_instanceId, snapshot);
            m_snapshotRejected = bytes.empty();
            ok = !m_snapshotRejected && m_sender->broadcast(bytes);
            m_broadcastOnce |= ok;
        }
        // The first broadcast binds the ephemeral port that the requests are sent to.
        if (m_broadcastOnce && details) {
            answer(nowMs, snapshot.gamePort, details);
        }
        return ok;
    }

    void BeaconAnnouncer::answer(std::uint64_t nowMs, std::uint16_t gamePort, const DetailsSource& details) {
        std::array<std::byte, kLanRequestBytes + 1> buffer{};
        for (int i = 0; i < kMaxRequestsPerTick; ++i) {
            BeaconEndpoint source;
            const int count = m_sender->receive(buffer, source);
            if (count == 0 || count == -1) {
                return;
            }
            if (count != static_cast<int>(kLanRequestBytes) || !source.unicast()) {
                continue;
            }
            const auto request = decodeLanRequest(std::span(buffer).first(kLanRequestBytes));
            if (!request || request->instanceId != m_instanceId || request->gamePort != gamePort) {
                continue;
            }
            if (nowMs - m_windowStartMs >= 1000 || m_windowReplies == 0) {
                m_windowStartMs = nowMs;
                m_windowReplies = 0;
            }
            if (m_windowReplies >= kMaxRepliesPerSecond) {
                continue;
            }
            ++m_windowReplies;
            auto reply = encodeLanReply(*request, details());
            if (reply.empty()) {
                // A source that cannot be encoded still deserves its ping.
                reply = encodeLanReply(*request, {});
            }
            m_sender->send(reply, source);
        }
    }

    BeaconListener::BeaconListener(std::unique_ptr<BeaconSocket> receiver) : m_receiver(std::move(receiver)) {
    }

    bool BeaconListener::listening() const noexcept {
        return m_receiver != nullptr;
    }

    bool BeaconListener::poll(std::uint64_t nowMs, std::optional<std::uint32_t> ownInstanceId) {
        // Reclaim expired slots before enforcing either cap on this batch.
        bool changed = std::erase_if(m_entries, [&](const BeaconEntry& entry) {
                           return nowMs - entry.lastHeardMs >= kExpiryMs || entry.instanceId == ownInstanceId;
                       }) != 0;
        std::array<std::byte, kMaxBeaconBytes + 1> buffer{};
        for (int i = 0; m_receiver && i < kMaxDatagramsPerPoll; ++i) {
            BeaconEndpoint source;
            const int count = m_receiver->receive(buffer, source);
            if (count == 0) {
                break;
            }
            if (count == -2) {
                continue;
            }
            if (count < 0) {
                m_receiver.reset();
                break;
            }
            if (static_cast<std::size_t>(count) > kMaxBeaconBytes) {
                continue;
            }
            auto packet = decodeBeacon(std::span(buffer).first(static_cast<std::size_t>(count)));
            if (packet && packet->protocolVersion == kProtocolVersion &&
                packet->instanceId != ownInstanceId) {
                if (record(nowMs, std::move(source), std::move(*packet))) {
                    changed = true;
                }
            }
        }
        return changed;
    }

    bool BeaconListener::record(std::uint64_t nowMs, BeaconEndpoint source, BeaconPacket packet) {
        std::size_t fromAddress = 0;
        for (auto& entry : m_entries) {
            if (entry.address != source.address) {
                continue;
            }
            if (entry.instanceId == packet.instanceId) {
                entry.lastHeardMs = nowMs;
                const bool moved = entry.sourcePort != source.port;
                entry.sourcePort = source.port;
                if (entry.snapshot == packet.snapshot) {
                    return moved;
                }
                entry.snapshot = std::move(packet.snapshot);
                return true;
            }
            ++fromAddress;
        }
        if (fromAddress >= kMaxPerAddress || m_entries.size() >= kMaxEntries) {
            return false;
        }
        m_entries.push_back({std::move(source.address), packet.instanceId, std::move(packet.snapshot), nowMs,
                             source.port, nowMs});
        return true;
    }

    void BeaconListener::refresh() noexcept {
        m_entries.clear();
    }

    std::span<const BeaconEntry> BeaconListener::entries() const noexcept {
        return m_entries;
    }
}
