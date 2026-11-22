#pragma once

#include <kr/data/house_dat.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/ware_types.hpp>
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

    // The input slot of `ware` in `house`, kHouseWareSlots for none. The build state wins over the type
    // (economy-g2-construction.md L2): a Fenced site has no slot, a Wood or Stone site wood in slot 0 and
    // stone in slot 1 whatever its type.
    [[nodiscard]] inline std::size_t inputSlot(std::span<const data::HouseEconomy> economy,
                                               const BuildWares& build, const House& house,
                                               std::uint8_t ware) noexcept {
        if (house.buildState == BuildState::Done) {
            return wareSlot(economy, house.type, true, ware);
        }
        if (house.buildState == BuildState::Fenced) {
            return data::kHouseWareSlots;
        }
        return build.wood == ware ? 0 : build.stone == ware ? 1 : data::kHouseWareSlots;
    }

    // How a house takes and gives wares (ADR-0023): a store any ware into the stock it offers (L4, L6), a
    // barracks arms wares uncapped, offered as World::stockPairAllowed lets it, a market by its trade
    // (economy-g5-market-panel.md M8), the rest and every site by input slot. No type is market and accepts.
    enum class DeliveryKind : std::uint8_t { Slots, Store, Barracks, Market };

    [[nodiscard]] inline DeliveryKind deliveryKind(const data::HouseTypeTable& types,
                                                   const House& house) noexcept {
        const data::HouseTypeDefinition& type = types.types[house.type];
        return house.buildState != BuildState::Done       ? DeliveryKind::Slots
               : type.accepts == data::HouseAccepts::Any  ? DeliveryKind::Store
               : type.accepts == data::HouseAccepts::Arms ? DeliveryKind::Barracks
               : type.market                              ? DeliveryKind::Market
                                                          : DeliveryKind::Slots;
    }

    // Whether some delivery mode pairs these kinds, for load validation: an evacuation (D5) stays valid until
    // its serf sees the source leave TakeOut, so neither mode nor keep-in may count. Hence store to store
    // too; World::stockPairAllowed is the rule for pairing.
    [[nodiscard]] constexpr bool pairPossible(DeliveryKind source, DeliveryKind target) noexcept {
        switch (source) {
        case DeliveryKind::Barracks:
            return target != DeliveryKind::Slots;
        case DeliveryKind::Slots:
        case DeliveryKind::Store:
        case DeliveryKind::Market:
            return true;
        }
        return false;
    }

    // Single-kind tests for the callers not on deliveryKind yet; ADR-0023 slices 4-6 remove them.
    [[nodiscard]] inline bool isStore(const data::HouseTypeTable& types, const House& house) noexcept {
        return deliveryKind(types, house) == DeliveryKind::Store;
    }
    [[nodiscard]] inline bool isBarracks(const data::HouseTypeTable& types, const House& house) noexcept {
        return deliveryKind(types, house) == DeliveryKind::Barracks;
    }
    [[nodiscard]] inline bool isStockTarget(const data::HouseTypeTable& types, const House& house) noexcept {
        return isStore(types, house) || isBarracks(types, house);
    }
    [[nodiscard]] inline bool isMarket(const data::HouseTypeTable& types, const House& house) noexcept {
        return deliveryKind(types, house) == DeliveryKind::Market;
    }

    // A complete house that refuses each of its input wares on its own (the armor workshop, D8): a refused
    // input gets no new delivery while its queued demand stays (Remake KM_Houses.pas:1001-1004).
    [[nodiscard]] inline bool refusesInputs(const data::HouseTypeTable& types, const House& house) noexcept {
        return house.buildState == BuildState::Done && types.types[house.type].inputToggle;
    }

    // A target whose demand is kept per input slot (openDemand, inTransitDemand): a house or a site.
    [[nodiscard]] inline bool usesDemandSlot(const data::HouseTypeTable& types, const House& house) noexcept {
        return deliveryKind(types, house) == DeliveryKind::Slots;
    }

    // A ware of the `arms` group, what a barracks accepts.
    [[nodiscard]] inline bool isArmsWare(const data::WareTable& wares, std::uint8_t ware) noexcept {
        return ware < wares.types.size() && wares.types[ware].group == data::WareGroup::Arms;
    }

    [[nodiscard]] inline bool isFoodWare(const data::WareTable& wares, std::uint8_t ware) noexcept {
        return ware < wares.types.size() && wares.types[ware].group == data::WareGroup::Food;
    }

}
