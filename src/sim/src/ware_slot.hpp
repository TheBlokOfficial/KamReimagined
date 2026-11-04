#pragma once

#include <kr/data/house_dat.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/work_plans.hpp>
#include <kr/sim/house.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace kr::sim {

    // The slot of `ware` among a house type's input or output wares, or kHouseWareSlots without one.
    [[nodiscard]] inline std::size_t slotOf(const std::vector<std::uint8_t>& slots,
                                            std::uint8_t ware) noexcept {
        const auto slot = static_cast<std::size_t>(std::ranges::find(slots, ware) - slots.begin());
        return slot < slots.size() ? std::min(slot, data::kHouseWareSlots) : data::kHouseWareSlots;
    }

    // The input (or output) slot of `ware` in houses of `type`; kHouseWareSlots when none holds it.
    [[nodiscard]] inline std::size_t wareSlot(std::span<const data::HouseEconomy> economy, std::uint8_t type,
                                              bool input, std::uint8_t ware) noexcept {
        if (type >= economy.size()) {
            return data::kHouseWareSlots;
        }
        return slotOf(input ? economy[type].inputs : economy[type].outputs, ware);
    }

    // A store's stock is its offer and its demand is any ware (L4, L6).
    [[nodiscard]] inline bool isStore(const data::HouseTypeTable& types, const House& house) noexcept {
        return types.types[house.type].accepts == data::HouseAccepts::Any;
    }

}
