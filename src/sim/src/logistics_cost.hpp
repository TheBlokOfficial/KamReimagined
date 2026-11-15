#pragma once

#include "ware_slot.hpp"

#include <kr/core/random.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <tuple>
#include <vector>

// The costing of the assignment pass, economy-g1-logistics.md L9-L12, shared by the searches that rate a
// delivery outside the pass (L17, L19, L20). Costs are fixed-point x 100 of a tile; Remake's extras are in
// tiles, so they are scaled by 100 too.
namespace kr::sim::detail {

    // L7: a construction site's demand is High4, every other one Norm (G2 L1); a warrior's food is High2,
    // above both (ADR-0020 F3, KaM Remake diHigh2). Lower is more important.
    enum class DemandImportance : std::uint8_t { High2 = 0, High4 = 1, Norm = 2 };
    [[nodiscard]] inline DemandImportance demandImportance(const House& target) noexcept {
        return target.buildState != BuildState::Done ? DemandImportance::High4 : DemandImportance::Norm;
    }

    inline constexpr std::size_t kExactBids = 5;        // BIDS_TO_COMPARE
    inline constexpr std::int32_t kExactBelow = 4000;   // d < 40
    inline constexpr std::int32_t kStoreExtra = 100000; // +1000
    inline constexpr std::int32_t kWareInExtra = 2000;  // +20 per piece already in the target
    inline constexpr std::int32_t kNoiseRange = 10;     // Rnd(10)
    inline constexpr std::int32_t kTile = 100;
    inline constexpr std::int32_t kBarracksFullExtra = 1000000; // +10000 from a store into a full barracks
    inline constexpr std::uint16_t kBarracksFull = 50; // pieces of the ware a barracks may hold first

    // ADR-0020 F3 (WF §2): the extra of a food bid in tiles, Rnd(5 + 100 div count) for `count` pieces of the
    // ware at the offer, Rnd(155) for none, so a plentiful ware wins more often. One draw per key.
    [[nodiscard]] inline std::int32_t foodPreference(const core::RngKey& key, std::int32_t count) noexcept {
        return core::RandomStream(key).below(count > 0 ? 5 + 100 / count : 155);
    }

    // L12 without its noise, for a pair out of a house (`storeSource` when it is a store) into `target`: a
    // store at either end +1000 and each piece already in a house target +20. A barracks target is a warfare
    // demand, which takes neither, but +10000 from a store once it holds more than 50 of the ware.
    [[nodiscard]] inline std::int32_t pairExtra(const data::HouseTypeTable& types,
                                                std::span<const data::HouseEconomy> economy,
                                                const BuildWares& build, bool storeSource,
                                                const House& target, std::uint8_t ware) noexcept {
        if (isBarracks(types, target)) {
            return storeSource && target.stock[ware] > kBarracksFull ? kBarracksFullExtra : 0;
        }
        if (isStore(types, target)) {
            return kStoreExtra;
        }
        const std::size_t slot = inputSlot(economy, build, target, ware);
        return (storeSource ? kStoreExtra : 0) +
               (slot < data::kHouseWareSlots ? kWareInExtra * target.wareIn[slot] : 0);
    }

    struct FreeCarrier {
        EntityId<Unit> id;
        TilePos start; // L16: a carrier inside a house counts from the tile below its entrance
        AreaId area = kNoArea;
        bool taken = false;
    };

    // A valid offer-demand pair (L9) of one pass; its extras are drawn once, so the exact phase keeps
    // them.
    struct Pair {
        EntityId<House> source;
        EntityId<House> target{};
        EntityId<Unit> targetUnit{}; // a builder's demand instead (G2 L3), `to` its tile
        std::uint8_t ware = 0;
        TilePos from;
        TilePos to;
        AreaId area = kNoArea; // Walk area of the offer's door
        DemandImportance importance = DemandImportance::Norm;
        std::int32_t extra = 0;
    };

    struct Bid {
        DemandImportance importance = DemandImportance::Norm; // of the demand the bid names
        std::int64_t cost = 0;
        std::size_t pair = 0;
        std::size_t carrier = 0;
        std::uint32_t key0 = 0;
        std::uint32_t key1 = 0;
        std::uint32_t key2 = 0;
    };

    // L11: the route length x 0.9 below the threshold, else the fast distance; empty without a route.
    // `route` gives the route length x 100, called only below the threshold.
    template <class Route>
    [[nodiscard]] std::optional<std::int64_t> exactLength(TilePos from, TilePos to, Route&& route) {
        const std::int32_t fast = diagLength100(from, to);
        if (fast >= kExactBelow) {
            return fast;
        }
        const std::optional<std::int32_t> length = route();
        return length ? std::optional<std::int64_t>(std::int64_t{*length} * 9 / 10) : std::nullopt;
    }

    // L10: higher importance, then lower cost; ties by the offer's, the demand's, then the carrier's
    // slot (a delivery bid's key2 is the site's ware slot instead).
    [[nodiscard]] inline bool better(const Bid& a, const Bid& b) noexcept {
        return std::tuple(a.importance, a.cost, a.key0, a.key1, a.key2) <
               std::tuple(b.importance, b.cost, b.key0, b.key1, b.key2);
    }

    // L11: the fast cost of all bids, the exact one of the 5 best when there are more than one; a bid
    // whose exact cost has no route drops out.
    template <class Exact> std::optional<Bid> chooseBest(std::vector<Bid>& bids, Exact&& exact) {
        if (bids.size() <= 1) {
            return bids.empty() ? std::nullopt : std::optional<Bid>(bids.front());
        }
        const std::size_t count = std::min(kExactBids, bids.size());
        std::partial_sort(bids.begin(), bids.begin() + static_cast<std::ptrdiff_t>(count), bids.end(),
                          better);
        std::optional<Bid> best;
        for (std::size_t i = 0; i < count; ++i) {
            Bid bid = bids[i];
            const std::optional<std::int64_t> cost = exact(bid);
            if (!cost) {
                continue;
            }
            bid.cost = *cost;
            if (!best || better(bid, *best)) {
                best = bid;
            }
        }
        return best;
    }

}
