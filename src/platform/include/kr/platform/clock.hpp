#pragma once

#include <chrono>
#include <cstdint>

namespace kr::platform {

    // Monotonic wall-clock time for presentation (frame pacing, FPS). Never feed it into simulation state:
    // the simulation advances only by ticks.
    class Clock {
    public:
        Clock() noexcept : m_start(std::chrono::steady_clock::now()) {}

        // Nanoseconds since the clock was created; never decreases.
        [[nodiscard]] std::int64_t nowNs() const noexcept {
            const auto elapsed = std::chrono::steady_clock::now() - m_start;
            return static_cast<std::int64_t>(
                std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count());
        }

    private:
        std::chrono::steady_clock::time_point m_start;
    };

}
