#include <kr/audio/playlist.hpp>

#include <algorithm>
#include <numeric>
#include <utility>

namespace kr::audio {

    Playlist::Playlist(std::size_t count) : m_order(count) {
        std::iota(m_order.begin(), m_order.end(), std::size_t{0});
    }

    std::size_t Playlist::track() const noexcept {
        return active() ? m_order[static_cast<std::size_t>(m_slot)] : m_order.size();
    }

    void Playlist::start() noexcept {
        m_slot = m_order.empty() ? -1 : 0;
    }

    void Playlist::next() noexcept {
        if (m_order.empty()) {
            return;
        }
        m_slot = active() ? (m_slot + 1) % static_cast<std::ptrdiff_t>(m_order.size()) : 0;
    }

    void Playlist::previous() noexcept {
        if (m_order.empty()) {
            return;
        }
        const auto size = static_cast<std::ptrdiff_t>(m_order.size());
        m_slot = active() ? (m_slot + size - 1) % size : 0;
    }

    void Playlist::shuffle(std::uint32_t seed) {
        const std::size_t playing = track();
        // Fisher-Yates over slots 1.. with a small local generator: presentation only, never the sim's RNG.
        std::uint32_t state = seed | 1U;
        for (std::size_t i = m_order.size(); i > 2; --i) {
            state = state * 1664525U + 1013904223U;
            const std::size_t j = 1 + (state >> 8) % (i - 1);
            std::swap(m_order[j], m_order[i - 1]);
        }
        m_shuffled = true;
        if (active()) {
            m_slot = std::find(m_order.begin(), m_order.end(), playing) - m_order.begin();
        }
    }

    void Playlist::unshuffle() {
        const std::size_t playing = track();
        std::iota(m_order.begin(), m_order.end(), std::size_t{0});
        m_shuffled = false;
        if (active()) {
            m_slot = static_cast<std::ptrdiff_t>(playing);
        }
    }

}
