#pragma once

#include <kr/data/movement_rules.hpp>
#include <kr/sim/direction.hpp>
#include <kr/sim/entity_id.hpp>

#include <cstdint>
#include <vector>

namespace kr::sim {

    struct Unit;

    // Who gives a group order (ADR-0009 pkt 7). Player and Ai come from the hand's controller.
    enum class OrderSource : std::uint8_t { Player, Ai, Script, Mission };
    // The group's order (KaM Remake fOrder); attacks join with the fight ADR.
    enum class GroupOrder : std::uint8_t { None, WalkTo };
    // What the current or last order came from (KaM Remake fOrderWalkKind); Halt is the Stop button.
    enum class GroupOrderKind : std::uint8_t { None, Player, Ai, Script, Mission, Halt };

    // KaM Remake's formation correction limit Round(members^exponent * perMember), with the exponent and the
    // factor x100 from movement.json `group`, in 30-bit fixed point and rounded half to even like Delphi's
    // Round. Capped at 65535, which the saturating correction count never exceeds.
    [[nodiscard]] std::uint16_t pushbackLimit(std::uint32_t members, const data::GroupRules& rules) noexcept;

    // A troop of warriors under one flag (ADR-0008 point 2). Enters the world only through
    // World::insertGroup, which keeps every member's Unit::group pointing back here.
    struct Group {
        // Bound for the saved member list; no group comes near it.
        static constexpr std::uint32_t kMaxMembers = 65535;

        std::uint8_t owner = 0; // player index, below kMaxPlayers
        // The facing of the formation: the order direction (KaM Remake fOrderLoc.Dir).
        Direction direction = Direction::N;
        std::uint8_t unitsPerRow = 1; // at least 1
        // tickCount() when the group was created. The flag animates from it instead of a per-tick counter.
        std::uint32_t bornTick = 0;
        std::vector<EntityId<Unit>> members; // in order; members[0] carries the flag; index = formation slot
        GroupOrder order = GroupOrder::None;
        // The order point (KaM Remake fOrderLoc), on a vertex of the map (Terrain::containsVertex); kept
        // after the order ends. Starts at the leader's tile.
        TilePos orderTile;
        GroupOrderKind orderKind = GroupOrderKind::None;
        std::uint16_t pushbackCount = 0; // formation corrections of the current order, saturating
        bool manualFormation = false;    // the player changed the formation

        friend bool operator==(const Group&, const Group&) = default;

        // Frame of the flag animation after tick `tick`: 1 in the first tick after creation, like KaM
        // Remake's fTicker.
        [[nodiscard]] std::uint32_t flagFrame(std::uint32_t tick) const noexcept { return tick - bornTick; }

        // Archive description (core/archive.hpp). Owner, members and orderTile are checked by World. The
        // order state follows the members, so the record's earlier offsets stay put.
        template <class Ar, class Self> static void visit(Ar& ar, Self& self) {
            ar.value(self.owner);
            ar.value(self.direction);
            ar.check(static_cast<std::int32_t>(self.direction) < kDirectionCount);
            ar.value(self.unitsPerRow);
            ar.check(self.unitsPerRow != 0);
            ar.value(self.bornTick);
            auto count = static_cast<std::uint32_t>(self.members.size());
            ar.count(count, kMaxMembers);
            if constexpr (Ar::kLoading) {
                self.members.resize(count);
            }
            for (auto& member : self.members) {
                EntityId<Unit>::visit(ar, member);
            }
            ar.value(self.order);
            ar.check(self.order <= GroupOrder::WalkTo);
            ar.value(self.orderTile.x);
            ar.value(self.orderTile.y);
            ar.value(self.orderKind);
            ar.check(self.orderKind <= GroupOrderKind::Halt);
            ar.value(self.pushbackCount);
            ar.value(self.manualFormation);
        }
    };

}
