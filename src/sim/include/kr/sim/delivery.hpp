#pragma once

#include <kr/sim/entity_id.hpp>
#include <kr/sim/house.hpp>

#include <cstdint>

namespace kr::sim {

    // One piece of `ware` on its way from `source` to `target` (economy-g1-logistics.md L21). The record owns
    // the reservations it stands for: one piece at the source (House::reservedOut or a store's reserved) and,
    // at a house target, one of its inTransitDemand. Only World::openDelivery and World::closeDelivery change
    // them, so they are released exactly once.
    struct Delivery {
        EntityId<House> source{};
        std::uint8_t ware = 0; // ware id, below kWareCount
        EntityId<House> target{};
        EntityId<Unit> carrier{}; // empty until a carrier takes it
        // The carrier took the piece off the source (L18): the source reservation is spent, not held.
        bool pickedUp = false;
        // A builder's demand instead of a house's (economy-g2-construction.md L3): never both set; a
        // picked-up piece has neither while its carrier picks a new target. The builder's BuildTask holds the
        // booking.
        EntityId<Unit> targetUnit{};

        friend bool operator==(const Delivery&, const Delivery&) = default;

        // Archive description (core/archive.hpp). The houses and the reservations are checked by World.
        template <class Ar, class Self> static void visit(Ar& ar, Self& self) {
            EntityId<House>::visit(ar, self.source);
            ar.value(self.ware);
            ar.check(self.ware < kWareCount);
            EntityId<House>::visit(ar, self.target);
            EntityId<Unit>::visit(ar, self.carrier);
            ar.value(self.pickedUp);
            ar.check(!self.pickedUp || !self.carrier.empty());
            EntityId<Unit>::visit(ar, self.targetUnit);
            ar.check(self.target.empty() || self.targetUnit.empty());
        }
    };

}
