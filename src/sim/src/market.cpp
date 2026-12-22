#include "ware_slot.hpp"

#include <kr/sim/world.hpp>

#include <algorithm>
#include <cstdint>
#include <limits>

// The marketplace trades wares at the market ratios (economy-g5-market-panel.md M5-M9): the player picks
// the ware traded away (From) and the ware bought (To) and how many trades to run; each trade takes
// RatioFrom pieces of From from the market's stock and puts RatioTo pieces of To into its Out.

namespace kr::sim {

    namespace {

        // M11: a cancelled trade offers its whole From stock (hauled to a store, not refunded in place);
        // pieces open deliveries took stay for them. Out is a u16 count, so what would overflow it stays In.
        void moveInToOut(House& house) noexcept {
            const std::uint8_t from = house.marketFrom;
            const auto free = static_cast<std::uint32_t>(house.stock[from] - house.reserved[from]);
            const std::uint32_t room = std::numeric_limits<std::uint16_t>::max() - house.marketOut[from];
            const std::uint32_t moved = std::min(free, room);
            house.stock[from] = static_cast<std::uint16_t>(house.stock[from] - moved);
            house.marketOut[from] = static_cast<std::uint16_t>(house.marketOut[from] + moved);
        }

        // M11: a trade whose From already waits in Out (left from a cancel) takes back what it still needs
        // In; the demand already counts Out as held, so only the offer drops.
        void moveOutToIn(House& house, std::uint8_t ratioFrom) noexcept {
            const std::uint8_t from = house.marketFrom;
            const std::int32_t outFree = std::int32_t{house.marketOut[from]} - house.marketOutReserved[from];
            const std::int32_t needed = std::int32_t{house.marketAmount} * ratioFrom - house.stock[from];
            const std::int32_t moved = std::max(std::min(outFree, needed), 0);
            house.marketOut[from] = static_cast<std::uint16_t>(house.marketOut[from] - moved);
            house.stock[from] = static_cast<std::uint16_t>(house.stock[from] + moved);
        }

    }

    House* World::marketOf(std::uint8_t hand, EntityId<House> id) noexcept {
        House* house = m_houses.isAlive(id) ? m_houses.get(id) : nullptr;
        return house != nullptr && ownMarket(hand, *house) ? house : nullptr;
    }

    bool World::ownMarket(std::uint8_t hand, const House& house) const noexcept {
        // A world without the ratio table (the default) has no market.
        return house.owner == hand && house.buildState == BuildState::Done &&
               m_houseTypes.types[house.type].market && !m_marketRatios.wareKeys.empty();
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
        // M9 counts In and Out of From; pieces open deliveries took are not the market's to trade (L21).
        const auto inFree =
            static_cast<std::uint32_t>(house.stock[house.marketFrom] - house.reserved[house.marketFrom]);
        const auto outFree = static_cast<std::uint32_t>(house.marketOut[house.marketFrom] -
                                                        house.marketOutReserved[house.marketFrom]);
        std::uint32_t trades = std::min<std::uint32_t>((inFree + outFree) / ratio->from, house.marketAmount);
        // Out is a u16 count: trades that would overflow it wait for Out to empty.
        trades = std::min<std::uint32_t>(
            trades,
            (std::numeric_limits<std::uint16_t>::max() - house.marketOut[house.marketTo]) / ratio->to);
        if (trades == 0) {
            return;
        }
        // In goes first, then Out of From, so the Out offers stay as long as In can pay.
        const std::uint32_t spent = trades * ratio->from;
        const std::uint32_t fromIn = std::min(spent, inFree);
        house.stock[house.marketFrom] = static_cast<std::uint16_t>(house.stock[house.marketFrom] - fromIn);
        house.marketOut[house.marketFrom] =
            static_cast<std::uint16_t>(house.marketOut[house.marketFrom] - (spent - fromIn));
        house.marketAmount = static_cast<std::uint16_t>(house.marketAmount - trades);
        house.marketOut[house.marketTo] =
            static_cast<std::uint16_t>(house.marketOut[house.marketTo] + trades * ratio->to);
        m_events.emplace_back(MarketTraded{.house = id});
        markLogisticsDirty();
    }

    std::uint16_t World::marketDemand(const House& house, std::uint8_t ware) const noexcept {
        const data::MarketRatio* ratio = marketRatio(house.marketFrom, house.marketTo);
        if (ratio == nullptr || ware != house.marketFrom || house.marketAmount == 0) {
            return 0;
        }
        // Live, so lowering the amount drops the demand no delivery has taken at once.
        const std::int32_t required = std::int32_t{house.marketAmount} * ratio->from - house.stock[ware] -
                                      house.marketOut[ware] - house.marketInFlight;
        const std::int32_t room = std::int32_t{kMaxMarketInFlight} - house.marketInFlight;
        return static_cast<std::uint16_t>(std::max(std::min(required, room), 0));
    }

    std::uint16_t& World::sourceReservation(House& source, std::uint8_t ware, bool release) noexcept {
        switch (deliveryKind(m_houseTypes, source)) {
        case DeliveryKind::Store:
        case DeliveryKind::Barracks:
            return source.reserved[ware];
        case DeliveryKind::Market: {
            const bool in = release ? source.reserved[ware] > 0
                                    : source.marketOut[ware] == source.marketOutReserved[ware];
            return in ? source.reserved[ware] : source.marketOutReserved[ware];
        }
        case DeliveryKind::Slots:
            break;
        }
        // D5: a ware the type does not make is a TakeOut input piece.
        const std::size_t out = wareSlot(m_houseEconomy, source.type, false, ware);
        return out < data::kHouseWareSlots
                   ? source.reservedOut[out]
                   : source.reservedIn[wareSlot(m_houseEconomy, source.type, true, ware)];
    }

    bool World::setMarketTrade(EntityId<House> id, std::uint8_t from, std::uint8_t to, std::uint16_t amount) {
        const House* found = m_houses.isAlive(id) ? m_houses.get(id) : nullptr;
        House* house = found == nullptr ? nullptr : marketOf(found->owner, id);
        const auto valid = [](std::uint8_t ware) { return ware < kWareCount || ware == kNoWare; };
        if (house == nullptr || !valid(from) || !valid(to) || (from == to && from != kNoWare) ||
            tradeLocked(house->owner, from) || tradeLocked(house->owner, to) || amount > kMaxMarketAmount ||
            (amount > 0 && marketRatio(from, to) == nullptr)) {
            return false;
        }
        house->marketFrom = from;
        house->marketTo = to;
        house->marketAmount = amount;
        markLogisticsDirty();
        return true;
    }

    bool World::addMarketWares(EntityId<House> id, std::uint8_t ware, std::uint16_t count, bool out) {
        const House* found = m_houses.isAlive(id) ? m_houses.get(id) : nullptr;
        House* house = found == nullptr ? nullptr : marketOf(found->owner, id);
        if (house == nullptr || ware >= kWareCount ||
            (!out && (ware != house->marketFrom || house->marketAmount == 0))) {
            return false;
        }
        std::uint16_t& held = out ? house->marketOut[ware] : house->stock[ware];
        held = static_cast<std::uint16_t>(
            std::min<std::uint32_t>(held + count, std::numeric_limits<std::uint16_t>::max()));
        markLogisticsDirty();
        return true;
    }

    bool World::changeHouse(std::uint8_t hand, House& house, const SetMarketWares& command) const noexcept {
        // The wares stay while trades are left; From and To never hold the same ware.
        if (!ownMarket(hand, house) || house.marketAmount > 0 || tradeLocked(hand, command.ware) ||
            (command.ware >= kWareCount && command.ware != kNoWare) || command.side > MarketSide::To) {
            return false;
        }
        std::uint8_t& side = command.side == MarketSide::From ? house.marketFrom : house.marketTo;
        std::uint8_t& other = command.side == MarketSide::From ? house.marketTo : house.marketFrom;
        if (command.ware != kNoWare && other == command.ware) {
            other = kNoWare;
        }
        side = command.ware;
        return true;
    }

    void World::apply(std::uint8_t hand, const SetMarketWares& command) {
        if (applyHouseCommand(hand, command)) {
            markLogisticsDirty();
        }
    }

    void World::apply(std::uint8_t hand, const SetMarketAmount& command) {
        House* house = marketOf(hand, command.house);
        // M7: only a pair of two different wares with ratios takes an amount.
        if (house == nullptr || marketRatio(house->marketFrom, house->marketTo) == nullptr) {
            return;
        }
        house->marketAmount = static_cast<std::uint16_t>(
            std::clamp(house->marketAmount + command.delta, 0, static_cast<int>(kMaxMarketAmount)));
        if (house->marketAmount > 0) {
            moveOutToIn(*house, marketRatio(house->marketFrom, house->marketTo)->from);
        }
        // M9: the exchange runs on every amount command, a 0 delta included.
        exchangeMarket(command.house, *house);
        if (house->marketAmount == 0) {
            moveInToOut(*house);
        }
        markLogisticsDirty();
    }

}
