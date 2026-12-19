#include <kr/net/lan_client.hpp>

#include <algorithm>
#include <array>
#include <span>
#include <stdexcept>
#include <utility>

namespace kr::net {
    namespace {
        constexpr std::uint64_t kIntervalMs = 2000;
        constexpr std::uint64_t kDeadlineMs = 1000;
        constexpr std::uint64_t kMinGapMs = 250;
        constexpr int kMaxDatagramsPerUpdate = 8;
    }

    LanDetailsClient::LanDetailsClient(std::unique_ptr<BeaconSocket> socket) : m_socket(std::move(socket)) {
        if (m_socket) {
            try {
                std::random_device entropy;
                std::seed_seq seed{entropy(), entropy(), entropy(), entropy()};
                m_nonces.seed(seed);
            } catch (const std::runtime_error&) {
                // Without unpredictable nonces a reply could be forged, so the feature is off.
                m_socket.reset();
            }
        }
    }

    const std::optional<LanProbe>& LanDetailsClient::result() const noexcept {
        return m_result;
    }

    void LanDetailsClient::cancel() noexcept {
        m_pending.reset();
        m_result.reset();
    }

    void LanDetailsClient::update(std::uint64_t nowMs, const std::optional<LanTarget>& selected) {
        if (!m_socket || !selected || !selected->endpoint.unicast() || selected->gamePort == 0) {
            m_target.reset();
            cancel();
            if (m_socket) {
                // Late replies for a dropped selection must not wait in the socket.
                std::array<std::byte, kLanRequestBytes + 1> buffer{};
                BeaconEndpoint ignored;
                for (int i = 0; i < kMaxDatagramsPerUpdate && m_socket->receive(buffer, ignored) != 0; ++i) {
                }
            }
            return;
        }
        if (m_target != selected) {
            m_target = selected;
            cancel();
            m_dueMs = nowMs;
            if (m_lastSendMs) {
                m_dueMs = std::max(m_dueMs, *m_lastSendMs + kMinGapMs);
            }
        }
        // Read before judging the deadline so a reply that arrived in time is not lost to a late poll.
        drain(nowMs);
        if (m_pending && nowMs - m_sentMs > kDeadlineMs) {
            cancel();
        }
        if (m_socket && !m_pending && nowMs >= m_dueMs) {
            send(nowMs);
        }
    }

    void LanDetailsClient::drain(std::uint64_t nowMs) {
        std::array<std::byte, kLanRequestBytes + 1> buffer{};
        for (int i = 0; i < kMaxDatagramsPerUpdate; ++i) {
            BeaconEndpoint source;
            const int count = m_socket->receive(buffer, source);
            if (count == 0) {
                return;
            }
            if (count == -1) {
                m_socket.reset();
                cancel();
                return;
            }
            if (count < 0 || !m_pending || count > static_cast<int>(kMaxLanReplyBytes) ||
                nowMs - m_sentMs > kDeadlineMs || source != m_target->endpoint) {
                continue;
            }
            auto reply = decodeLanReply(std::span(buffer).first(static_cast<std::size_t>(count)));
            if (!reply || reply->request != *m_pending) {
                continue;
            }
            LanProbe probe{static_cast<std::uint32_t>(nowMs - m_sentMs), std::move(reply->details)};
            if (m_target->locked) {
                probe.details = {};
            }
            m_result = std::move(probe);
            m_pending.reset();
        }
    }

    void LanDetailsClient::send(std::uint64_t nowMs) {
        const LanRequest request{m_target->instanceId, m_target->gamePort, m_nonces()};
        m_lastSendMs = nowMs;
        m_dueMs = nowMs + kIntervalMs;
        // A fresh request replaces the previous answer only once it fails or is answered.
        if (m_socket->send(encodeLanRequest(request), m_target->endpoint)) {
            m_pending = request;
            m_sentMs = nowMs;
        } else {
            m_result.reset();
        }
    }
}
