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

    bool BeaconAnnouncer::tick(std::uint64_t nowMs, const BeaconSnapshot& snapshot) {
        if (!m_sender) {
            return false;
        }
        if (m_lastAttemptMs && nowMs - *m_lastAttemptMs < kIntervalMs) {
            return true;
        }
        m_lastAttemptMs = nowMs;
        const auto bytes = encodeBeacon(m_instanceId, snapshot);
        return !bytes.empty() && m_sender->broadcast(bytes);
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
            std::string address;
            const int count = m_receiver->receive(buffer, address);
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
                if (record(nowMs, std::move(address), std::move(*packet))) {
                    changed = true;
                }
            }
        }
        return changed;
    }

    bool BeaconListener::record(std::uint64_t nowMs, std::string address, BeaconPacket packet) {
        std::size_t fromAddress = 0;
        for (auto& entry : m_entries) {
            if (entry.address != address) {
                continue;
            }
            if (entry.instanceId == packet.instanceId) {
                entry.lastHeardMs = nowMs;
                if (entry.snapshot == packet.snapshot) {
                    return false;
                }
                entry.snapshot = std::move(packet.snapshot);
                return true;
            }
            ++fromAddress;
        }
        if (fromAddress >= kMaxPerAddress || m_entries.size() >= kMaxEntries) {
            return false;
        }
        m_entries.push_back({std::move(address), packet.instanceId, std::move(packet.snapshot), nowMs});
        return true;
    }

    void BeaconListener::refresh() noexcept {
        m_entries.clear();
    }

    std::span<const BeaconEntry> BeaconListener::entries() const noexcept {
        return m_entries;
    }
}
