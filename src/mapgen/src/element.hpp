#pragma once

#include <kr/core/random.hpp>
#include <kr/mapgen/numbers.hpp>
#include <kr/sim/passability.hpp>

#include <cmath>
#include <cstdint>
#include <span>
#include <utility>

namespace kr::mapgen {

    // What an element of the generator reads besides the map itself.
    struct ElementInput {
        std::int32_t size = 0;                // map edge in tiles
        std::span<const sim::TilePos> starts; // one per player, in player order
        std::span<const std::uint8_t> teams;  // one per player, in player order; 0: no team
        const GeneratorNumbers& numbers;      // each element reads its own members
        core::RngKey random;                  // the element's own stream; salt is free for its parts
    };

    // Draws of one part of an element, told apart by `salt` and, where a part has several streams, by
    // `subject`. Doubles come from + - * / and sqrt alone, so they are the same on every machine.
    class Draws {
    public:
        template <typename Salt>
        Draws(const ElementInput& in, Salt salt, std::uint32_t subject = 0)
            : m_stream(keyOf(in, static_cast<std::uint16_t>(salt), subject)) {}

        double between(double low, double high) {
            return low + (high - low) * (m_stream.nextU32() * (1.0 / 4294967296.0));
        }

        // Mean 0, standard deviation 1.
        double normal() {
            double sum = -6.0;
            for (int i = 0; i < 12; ++i) {
                sum += between(0.0, 1.0);
            }
            return sum;
        }

        // A unit vector of any direction.
        std::pair<double, double> direction() {
            for (;;) {
                const double x = between(-1.0, 1.0);
                const double y = between(-1.0, 1.0);
                const double square = x * x + y * y;
                if (square <= 1.0 && square > 0.01) {
                    const double length = std::sqrt(square);
                    return {x / length, y / length};
                }
            }
        }

        // For draws that are not doubles.
        core::RandomStream& stream() noexcept { return m_stream; }

    private:
        static core::RngKey keyOf(const ElementInput& in, std::uint16_t salt, std::uint32_t subject) {
            core::RngKey key = in.random;
            key.salt = salt;
            key.subject = subject;
            return key;
        }

        core::RandomStream m_stream;
    };

}
