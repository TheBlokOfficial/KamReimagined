#include <kr/sim/world.hpp>

#include <algorithm>
#include <cstdint>
#include <limits>

// The marketplace trades wares at the market ratios (economy-g5-market-panel.md M5-M9): the player picks
// the ware traded away (From) and the ware bought (To) and how many trades to run; each trade takes
// RatioFrom pieces of From from the market's stock and puts RatioTo pieces of To into its Out.

namespace kr::sim {

    House* World::marketOf(std::uint8_t hand, EntityId<House> id) noexcept {
        House* house = m_houses.isAlive(id) ? m_houses.get(id) : nullptr;
        // A world without the ratio table (the default) has no market.
        if (house == nullptr || house->owner != hand || house->buildState != BuildState::Done ||
            !m_houseTypes.types[house->type].market || m_marketRatios.wareKeys.empty()) {
            return nullptr;
        }
        return house;
    }

    const data::MarketRatio* World::marketRatio(std::uint8_t from, std::uint8_t to) const noexcept {
        if (from >= kWareCount || to >= kWareCount || from == to) {
            return nullptr;
        }
        const data::MarketRatio& ratio = m_marketRatios.ratio(from, to);
        return ratio.from == 0 || ratio.to == 0 ? nullptr : &ratio;
    }

    void World::exchangeMarket(EntityId<House> id, House& house) {
        const data::MarketRatio* ratio = marketRatio(house.marketFrom, house.marketTo);
        if (ratio == nullptr) {
            return;
        }
        // Stock pieces open deliveries took are not the market's to trade (L21). M9 counts Out of From too;
        // it joins here with the Out offers (slices 2b and 4).
        const auto available =
            static_cast<std::uint32_t>(house.stock[house.marketFrom] - house.reserved[house.marketFrom]);
        std::uint32_t trades = std::min<std::uint32_t>(available / ratio->from, house.marketAmount);
        // Out is a u16 count: trades that would overflow it wait for Out to empty.
        trades = std::min<std::uint32_t>(
            trades,
            (std::numeric_limits<std::uint16_t>::max() - house.marketOut[house.marketTo]) / ratio->to);
        if (trades == 0) {
            return;
        }
        house.stock[house.marketFrom] =
            static_cast<std::uint16_t>(house.stock[house.marketFrom] - trades * ratio->from);
        house.marketAmount = static_cast<std::uint16_t>(house.marketAmount - trades);
        house.marketOut[house.marketTo] =
            static_cast<std::uint16_t>(house.marketOut[house.marketTo] + trades * ratio->to);
        m_events.emplace_back(MarketTraded{.house = id});
    }

    void World::apply(std::uint8_t hand, const SetMarketWares& command) {
        House* house = marketOf(hand, command.house);
        // M6: the wares stay while trades are left; From and To never hold the same ware.
        if (house == nullptr || house->marketAmount > 0 ||
            (command.ware >= kWareCount && command.ware != kNoWare) || command.side > MarketSide::To) {
            return;
        }
        std::uint8_t& side = command.side == MarketSide::From ? house->marketFrom : house->marketTo;
        std::uint8_t& other = command.side == MarketSide::From ? house->marketTo : house->marketFrom;
        if (command.ware != kNoWare && other == command.ware) {
            other = kNoWare;
        }
        side = command.ware;
    }

    void World::apply(std::uint8_t hand, const SetMarketAmount& command) {
        House* house = marketOf(hand, command.house);
        // M7: only a pair of two different wares with ratios takes an amount.
        if (house == nullptr || marketRatio(house->marketFrom, house->marketTo) == nullptr) {
            return;
        }
        house->marketAmount = static_cast<std::uint16_t>(
            std::clamp(house->marketAmount + command.delta, 0, static_cast<int>(kMaxMarketAmount)));
        // M9: the exchange runs on every amount command, a 0 delta included.
        exchangeMarket(command.house, *house);
    }

}
