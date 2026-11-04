#pragma once

#include <kr/data/house_dat.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace kr::sim {

    // The slot of `ware` among a house type's input or output wares, or kHouseWareSlots without one.
    [[nodiscard]] inline std::size_t slotOf(const std::vector<std::uint8_t>& slots,
                                            std::uint8_t ware) noexcept {
        const auto slot = static_cast<std::size_t>(std::ranges::find(slots, ware) - slots.begin());
        return slot < slots.size() ? std::min(slot, data::kHouseWareSlots) : data::kHouseWareSlots;
    }

}
