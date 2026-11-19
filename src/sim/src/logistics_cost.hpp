#pragma once

#include "build_progress.hpp"
#include "ware_slot.hpp"

#include <kr/core/random.hpp>
#include <kr/data/ware_distribution.hpp>
#include <kr/sim/rng_domain.hpp>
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
        // KaM Remake reads a finished house's inputs here, which a site never has.
        const std::size_t slot = inputSlot(economy, build, target, ware);
        return (storeSource ? kStoreExtra : 0) +
               (slot < data::kHouseWareSlots && target.buildState == BuildState::Done
                    ? kWareInExtra * target.wareIn[slot]
                    : 0);
    }

    // KaM Remake's bid into a construction site has no noise: stone +0.1 tile, so timber wins at equal
    // distance, and -4 x the share of the build wares delivered (lying on the site or built in), so a nearly
    // finished site comes first. The share term is truncated toward zero.
    [[nodiscard]] inline std::int32_t siteExtra(std::span<const data::HouseEconomy> economy,
                                                const BuildWares& build, const House& site,
                                                std::uint8_t ware) noexcept {
        const data::HouseBuildCost cost =
            site.type < economy.size() ? economy[site.type].cost : data::HouseBuildCost{};
        const std::int32_t total = std::int32_t{cost.wood} + cost.stone;
        std::int32_t delivered = 0;
        if (site.buildState == BuildState::Wood || site.buildState == BuildState::Stone) {
            // A band's ware is taken at its first hit, so the pieces built in round the progress up.
            const std::int32_t builtIn = (site.progress + kProgressPerWare - 1) / kProgressPerWare;
            delivered = (site.buildState == BuildState::Wood ? site.wareIn[0] : 0) + site.wareIn[1] + builtIn;
        }
        const std::int32_t share = total > 0 ? 4 * kTile * delivered / total : 0;
        return (build.stone == ware ? kTile / 10 : 0) - share;
    }

    // A logistics salt (rng_domain.hpp) is laid out as: bits 0-3 the LogisticsSalt, bits 4-7 the caller's
    // LogisticsSalt + 1 of a distribution draw (0 otherwise), bits 8-15 the ware + 1 of a pass key (0
    // otherwise). Every key a draw uses is therefore distinct from every other in use.
    static_assert(static_cast<std::uint16_t>(LogisticsSalt::Distribution) < 0x10);

    // The salt of a pass key (Pass, PassBuilder): a pair's subject names no ware, so two wares between the
    // same houses in one tick would otherwise draw the same noise.
    [[nodiscard]] inline std::uint16_t passSalt(LogisticsSalt purpose, std::uint8_t ware) noexcept {
        return static_cast<std::uint16_t>(static_cast<std::uint32_t>(purpose) |
                                          ((std::uint32_t{ware} + 1) << 8));
    }

    // economy-g5-market-panel.md R5, R8: Rnd(16 - 3 x distr) tiles for the demand of a house, finished or a
    // site, whose distribution value for the ware is below 5. Drawn under a salt of its own per caller salt,
    // so the Rnd(10) of `key` keeps its numbers and the pass, BetterTarget and NewTarget draw apart; distr 5
    // draws nothing (KaM Remake's Rnd(1) is always 0).
    [[nodiscard]] inline std::int32_t distributionNoise(std::uint8_t distr, core::RngKey key) noexcept {
        if (distr >= data::kMaxDistribution) {
            return 0;
        }
        key.salt = static_cast<std::uint16_t>(static_cast<std::uint32_t>(LogisticsSalt::Distribution) |
                                              (((key.salt & 0x0Fu) + 1) << 4) | (key.salt & 0xFF00u));
        return core::RandomStream(key).below(16 - 3 * std::int32_t{distr}) * kTile;
    }

    // L12's noise for a finished house, drawn from `key`; a site takes siteExtra instead. Both add the noise
    // of the distribution value `distr` of the ware and the house's final type (R5, R7).
    [[nodiscard]] inline std::int32_t noiseOrSiteExtra(std::span<const data::HouseEconomy> economy,
                                                       const BuildWares& build, const House& target,
                                                       std::uint8_t ware, const core::RngKey& key,
                                                       std::uint8_t distr = data::kMaxDistribution) noexcept {
        return (target.buildState == BuildState::Done ? core::RandomStream(key).below(kNoiseRange) * kTile
                                                      : siteExtra(economy, build, target, ware)) +
               distributionNoise(distr, key);
    }

    // R6, case A of KaM Remake's bid: a finished house that takes orders, or the iron smithy, holding at most
    // 1 of the ware, with an offer of at most 2 pieces (little to share around). Its bid ignores the distance
    // from the offer to the demand, in the fast and the exact phase alike.
    [[nodiscard]] inline bool sharesScarceOffer(const data::HouseTypeTable& types,
                                                std::span<const data::HouseEconomy> economy,
                                                const BuildWares& build,
                                                std::optional<std::size_t> ironSmithy, const House& target,
                                                std::uint8_t ware, std::int32_t offered) noexcept {
        if (target.buildState != BuildState::Done || offered > 2 ||
            (!types.types[target.type].orders && target.type != ironSmithy)) {
            return false;
        }
        const std::size_t slot = inputSlot(economy, build, target, ware);
        return slot >= data::kHouseWareSlots || target.wareIn[slot] <= 1;
    }

    // R6: the base that replaces case A's distance, 5 + (5 - distr) x 4 tiles; its Rnd(16 - 3 x distr) is
    // distributionNoise.
    [[nodiscard]] inline std::int32_t sharedShareBase(std::uint8_t distr) noexcept {
        return (5 + (data::kMaxDistribution - std::int32_t{distr}) * 4) * kTile;
    }

    // R6: the one case A house that takes no orders, found by key since its id follows the data file.
    [[nodiscard]] inline std::optional<std::size_t> ironSmithyType(const data::HouseTypeTable& types) {
        std::optional<std::size_t> found;
        for (std::size_t type = 0; type < types.types.size(); ++type) {
            if (types.types[type].key == "iron_smithy") {
                found = type;
            }
        }
        return found;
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
        bool noDistance = false; // R6 case A: `extra` holds the whole offer-to-demand cost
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
    // slot (a delivery bid's key2 is the site's ware slot << 8 | the ware instead, so no tie is left to the
    // sort).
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
