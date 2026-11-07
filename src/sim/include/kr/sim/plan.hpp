#pragma once

#include <kr/sim/command.hpp>
#include <kr/sim/direction.hpp>
#include <kr/sim/entity_id.hpp>
#include <kr/sim/plan_kind.hpp>

#include <cstdint>

namespace kr::sim {

    struct Unit;

    // A house plan of `hand` (ADR-0018 point 3, economy-g2-construction.md P1): no lock, no cost and no
    // ware request until a builder starts it. (x, y) is the position a House of `type` will have.
    struct HousePlan {
        std::uint8_t hand = 0;
        std::uint8_t type = 0; // house type id
        std::int32_t x = 0;
        std::int32_t y = 0;
        EntityId<Unit> builder{}; // empty while Open; written only by World's builder link (assignBuilder)

        friend bool operator==(const HousePlan&, const HousePlan&) = default;

        // Archive description (core/archive.hpp). Hand, type, footprint and builder are checked by World.
        template <class Ar, class Self> static void visit(Ar& ar, Self& self) {
            ar.value(self.hand);
            ar.value(self.type);
            ar.value(self.x);
            ar.value(self.y);
            EntityId<Unit>::visit(ar, self.builder);
        }
    };

    // A road, corn or wine plan of `hand` on `tile` (P2).
    struct FieldPlan {
        std::uint8_t hand = 0;
        PlanKind kind = PlanKind::Road; // never House
        TilePos tile;
        EntityId<Unit> builder{};

        friend bool operator==(const FieldPlan&, const FieldPlan&) = default;

        // Archive description (core/archive.hpp). Hand, tile and builder are checked by World.
        template <class Ar, class Self> static void visit(Ar& ar, Self& self) {
            ar.value(self.hand);
            ar.value(self.kind);
            ar.check(self.kind == PlanKind::Road || self.kind == PlanKind::Corn ||
                     self.kind == PlanKind::Wine);
            ar.value(self.tile.x);
            ar.value(self.tile.y);
            EntityId<Unit>::visit(ar, self.builder);
        }
    };

    // A plan lying on a tile: a field plan on its tile, a house plan on each of its footprint tiles.
    struct PlanOnTile {
        PlanKind kind = PlanKind::Road;
        std::uint8_t hand = kNoHand;

        friend bool operator==(const PlanOnTile&, const PlanOnTile&) = default;
    };

}
