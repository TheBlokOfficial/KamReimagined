#include <kr/core/archive.hpp>
#include <kr/sim/jam_meter.hpp>
#include <kr/sim/terrain.hpp>

#include <algorithm>

namespace kr::sim {

    namespace {

        constexpr std::size_t kMaxTiles = std::size_t{Terrain::kMaxEdge} * std::size_t{Terrain::kMaxEdge};

        // Scan passes of tile `index`, phase r = index mod P, in ticks 1..t (terrain-pace.md §1): floor((t -
        // r) / P) - floor(-r / P), so a tile of phase 0 first decays in tick P, since tick 0 is never played.
        // t - r + P > 0, so floor((t - r) / P) = (t - r + P) / P - 1 in unsigned division.
        [[nodiscard]] std::uint16_t passesUntil(std::uint32_t tick, std::size_t index,
                                                std::uint16_t period) noexcept {
            const std::uint64_t phase = index % period;
            const std::uint64_t passes =
                (std::uint64_t{tick} + period - phase) / period - (phase == 0 ? 1 : 0);
            return static_cast<std::uint16_t>(passes);
        }

    }

    JamMeter::JamMeter(std::size_t tileCount) : m_values(tileCount, 0), m_marks(2 * tileCount, 0) {
    }

    std::uint8_t JamMeter::valueAt(std::size_t index, std::uint32_t tick,
                                   const data::JamRules& rules) const noexcept {
        const std::uint8_t value = m_values[index];
        if (value == 0 || rules.period == 0) {
            return value;
        }
        const auto mark = static_cast<std::uint16_t>(m_marks[2 * index] | (m_marks[2 * index + 1] << 8));
        const auto passes = static_cast<std::uint16_t>(passesUntil(tick, index, rules.period) - mark);
        const std::uint32_t decay = std::uint32_t{rules.decay} * passes;
        return decay >= value ? 0 : static_cast<std::uint8_t>(value - decay);
    }

    // The decay due so far is applied first, so the clamp sees the value the eager scan has by now.
    void JamMeter::add(std::size_t index, std::uint32_t tick, std::uint32_t amount,
                       const data::JamRules& rules) noexcept {
        const std::uint32_t value = std::min<std::uint32_t>(valueAt(index, tick, rules) + amount, rules.max);
        m_values[index] = static_cast<std::uint8_t>(value);
        const std::uint16_t mark = rules.period == 0 ? 0 : passesUntil(tick, index, rules.period);
        m_marks[2 * index] = static_cast<std::uint8_t>(mark & 0xFFU);
        m_marks[2 * index + 1] = static_cast<std::uint8_t>(mark >> 8);
    }

    template <class Ar, class Self> void JamMeter::visit(Ar& ar, Self& self) {
        ar.marker("jam");
        ar.bytes(self.m_values, kMaxTiles);
        ar.bytes(self.m_marks, 2 * kMaxTiles);
        ar.check(self.m_marks.size() == 2 * self.m_values.size());
    }

    template void JamMeter::visit<core::SaveArchive, const JamMeter>(core::SaveArchive&, const JamMeter&);
    template void JamMeter::visit<core::LoadArchive, JamMeter>(core::LoadArchive&, JamMeter&);
    template void JamMeter::visit<core::HashArchive, const JamMeter>(core::HashArchive&, const JamMeter&);
    template void JamMeter::visit<core::SchemaArchive, const JamMeter>(core::SchemaArchive&, const JamMeter&);

}
