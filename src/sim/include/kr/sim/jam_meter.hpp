#pragma once

#include <kr/data/movement_rules.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace kr::sim {

    // KaM Remake's JamMeter (ADR-0009 pkt 3, movement review I7): per tile, the recent pushes that make
    // getOutOfTheWay avoid crowded tiles. KaM Remake's terrain scan takes `decay` off the tile with index
    // `idx` in every tick t with t mod period == idx mod period, before the units of that tick
    // (terrain-pace.md §1-2). Here the decay is lazy: a tile keeps its value and the scan passes it had seen
    // at its last write, and a read subtracts the passes since then. max(0, J - decay * n) equals n clamped
    // subtractions, so every read gives the eager scan's value at no cost per tick.
    class JamMeter {
    public:
        JamMeter() = default;
        explicit JamMeter(std::size_t tileCount);

        [[nodiscard]] std::size_t size() const noexcept { return m_values.size(); }

        // The value of tile `index` in tick `tick`, after that tick's scan. A zero period never decays.
        // Precondition: index < size().
        [[nodiscard]] std::uint8_t valueAt(std::size_t index, std::uint32_t tick,
                                           const data::JamRules& rules) const noexcept;
        // Adds `amount` to the value in tick `tick` (after that tick's scan), clamped to rules.max.
        // Precondition: index < size().
        void add(std::size_t index, std::uint32_t tick, std::uint32_t amount,
                 const data::JamRules& rules) noexcept;

        // Archive description (core/archive.hpp), instantiated in jam_meter.cpp for SaveArchive,
        // LoadArchive, HashArchive and SchemaArchive. World checks the size against its terrain.
        template <class Ar, class Self> static void visit(Ar& ar, Self& self);

    private:
        std::vector<std::uint8_t> m_values;
        // Per tile, the scan passes seen at its last write modulo 2^16, low byte first, so the archive keeps
        // them as one byte array. The count wraps after 65536 periods, over 360 hours of play at 200 ticks
        // of 100 ms, and reads take the difference modulo 2^16, so no game sees a wrong value.
        std::vector<std::uint8_t> m_marks;
    };

}
