#include <kr/sim/group_order_gate.hpp>

namespace kr::sim {

    bool acceptsGroupOrder(const GroupOrderContext& context, OrderSource source) noexcept {
        const bool mayLeaveFight = context.ranged || !context.inFight;
        switch (source) {
        case OrderSource::Player:
            return mayLeaveFight && !context.blockPlayerOrders;
        case OrderSource::Ai:
        case OrderSource::Script:
            return mayLeaveFight;
        case OrderSource::Mission:
            return true;
        }
        return false;
    }

    bool acceptsStorm(const GroupOrderContext& context) noexcept {
        return context.stormGroup && !context.inFight;
    }

}
