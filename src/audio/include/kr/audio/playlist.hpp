#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace kr::audio {

    // The order of the music tracks (ADR-0028, Remake's TKMMusicLib): slots 0..count-1 point at tracks, name
    // order by default. Slot 0 is the menu track and never moves; shuffling permutes the others and keeps
    // the playing track. Pure order logic, so it is tested without a device.
    class Playlist {
    public:
        explicit Playlist(std::size_t count);

        [[nodiscard]] std::size_t count() const noexcept { return m_order.size(); }
        // The track at the current slot, or none (count() as a value) before start and after stop.
        [[nodiscard]] bool active() const noexcept { return m_slot >= 0; }
        [[nodiscard]] std::size_t track() const noexcept;

        // Slot 0, the menu track.
        void start() noexcept;
        void stop() noexcept { m_slot = -1; }
        // Wrap around at both ends. Without tracks or while stopped, next starts at slot 0.
        void next() noexcept;
        void previous() noexcept;

        // Permutes slots 1..count-1 from `seed`; the playing track keeps playing, at its new slot.
        void shuffle(std::uint32_t seed);
        void unshuffle();
        [[nodiscard]] bool shuffled() const noexcept { return m_shuffled; }

    private:
        std::vector<std::size_t> m_order; // slot -> track
        std::ptrdiff_t m_slot = -1;
        bool m_shuffled = false;
    };

}
