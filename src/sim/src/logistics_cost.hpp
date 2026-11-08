#pragma once

#include <kr/sim/world.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <tuple>
#include <vector>

// The costing of the assignment pass, economy-g1-logistics.md L9-L12, shared by the searches that rate a
// delivery outside the pass (L17, L19, L20). Costs are fixed-point x 100 of a tile; Remake's extras are in
// tiles, so they are scaled by 100 too.
namespace kr::sim::detail {

    // L7: a construction site's demand is High4, every other one Norm (G2 L1). Lower is more important.
    enum class DemandImportance : std::uint8_t { High4 = 0, Norm = 1 };
    [[nodiscard]] inline DemandImportance demandImportance(const House& target) noexcept {
        return target.buildState != BuildState::Done ? DemandImportance::High4 : DemandImportance::Norm;
    }

    inline constexpr std::size_t kExactBids = 5;        // BIDS_TO_COMPARE
    inline constexpr std::int32_t kExactBelow = 4000;   // d < 40
    inline constexpr std::int32_t kStoreExtra = 100000; // +1000
    inline constexpr std::int32_t kWareInExtra = 2000;  // +20 per piece already in the target
    inline constexpr std::int32_t kNoiseRange = 10;     // Rnd(10)
    inline constexpr std::int32_t kTile = 100;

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
    // slot.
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
