#pragma once

#include <kr/data/movement_rules.hpp>
#include <kr/sim/direction.hpp>
#include <kr/sim/entity_id.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace kr::sim {

    struct House;
    struct Unit;

    // Who gives a group order (ADR-0009 pkt 7). Player and Ai come from the hand's controller.
    enum class OrderSource : std::uint8_t { Player, Ai, Script, Mission };
    // The group's order (KaM Remake fOrder). Saved, so values are only ever appended.
    enum class GroupOrder : std::uint8_t { None, WalkTo, AttackUnit, AttackHouse, Storm };
    // An order the group marches in formation for: a melee attack walks to its target like a walk order.
    // AttackHouse is not one: every member walks to the house on its own; nor is Storm: every member runs
    // straight on from where it stands.
    [[nodiscard]] constexpr bool isMarchOrder(GroupOrder order) noexcept {
        return order == GroupOrder::WalkTo || order == GroupOrder::AttackUnit;
    }
    // What the current or last order came from (KaM Remake fOrderWalkKind); Halt is the Stop button.
    enum class GroupOrderKind : std::uint8_t { None, Player, Ai, Script, Mission, Halt };

    // KaM Remake's formation correction limit Round(members^exponent * perMember), with the exponent and the
    // factor x100 from movement.json `group`, in 30-bit fixed point and rounded half to even like Delphi's
    // Round. Capped at 65535, which the saturating correction count never exceeds.
    [[nodiscard]] std::uint16_t pushbackLimit(std::uint32_t members, const data::GroupRules& rules) noexcept;

    // The group rules in force for the world's MovementMode (ADR-0012 pkt 4, ADR-0013 pkt 3), from
    // World::groupRules(): movement.json `group`, with the orderDoneEvery of `alternative` in Alternative
    // and of `flow` in Flow; the alternative elements, all zero and switched off outside Alternative; the
    // flow numbers, all zero outside Flow.
    struct EffectiveGroupRules {
        data::GroupRules group;
        data::AlternativeRules alternative;
        data::FlowRules flow;
    };

    // The tile reserved for a formation slot no member can reach (ADR-0012 pkt 6).
    struct SlotReservation {
        std::uint16_t slot = 0; // index into Group::members
        TilePos tile;           // a tile of the map

        friend bool operator==(const SlotReservation&, const SlotReservation&) = default;
    };

    // A troop of warriors under one flag (ADR-0008 point 2). Enters the world only through
    // World::insertGroup, which keeps every member's Unit::group pointing back here.
    struct Group {
        // Bound for the saved member list; no group comes near it.
        static constexpr std::uint32_t kMaxMembers = 65535;
        // Bounds for the saved lane: the route as long as a WalkAction's, the offsets wider than any map.
        static constexpr std::size_t kMaxLaneRoute = 65535;
        static constexpr std::int32_t kMaxLaneOffset = 65535;
        // Bound for the saved flow route: a WalkAction's route length, plus its start.
        static constexpr std::uint32_t kMaxFlowRoute = 65536;
        // Bound for the offender list; each enemy warrior is on it at most once.
        static constexpr std::uint32_t kMaxOffenders = 65535;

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
        // ADR-0012 pkt 6, with `inexactTargets`: the tile reserved at the order for each slot off the map,
        // impassable or outside the leader's WalkConnect area, by ascending slot. The member of such a slot
        // walks there, corrections included. Cleared by every order; empty in Standard. A future change of
        // the members (death, split, join) must clear it too, as the slots shift.
        std::vector<SlotReservation> reservations;
        // ADR-0012 pkt 11: corrections the leader got past pushbackLimit() in the current order.
        std::uint8_t leaderCorrections = 0;
        // ADR-0012 pkt 10, with `lanes`: the leader's route at the walk order, from laneStart (its node then)
        // as WalkAction::route codes, and for each slot the offset of its member's node from the leader's
        // then. A member's lane is the route moved by its slot's offset. Cleared by every order; empty for a
        // turn on the spot, without a route and in Standard; ignored once isMarchOrder() is false. A future
        // change of the members must clear it too, as the slots shift.
        TilePos laneStart;
        std::vector<std::uint8_t> laneRoute;
        std::vector<TilePos> laneOffsets; // by slot; empty exactly when laneRoute is
        // ADR-0013 pkt 6 and 12, in Flow only (empty and zero otherwise): the group route of the current
        // order, the tiles of one A* route from the leader's node to its target; the lowest potential (sum
        // of the members' distances) the order reached so far and the tick it was reached.
        std::vector<TilePos> flowRoute;
        std::uint64_t flowBestPotential = 0;
        std::uint32_t flowBestTick = 0;
        // ADR-0013 pkt 6, in Flow only: the rectangle of the members' nodes at the assignment, corners
        // included, one of the corridor's three parts. Kept as state, as the nodes move on.
        TilePos flowStartMin;
        TilePos flowStartMax;
        // ADR-0011 pkt 11 (KaM Remake fOffenders): the enemy warriors a member picked a fight with, in the
        // order picked, without duplicates; a dead one stays until the next prune (World::checkForFight).
        std::vector<EntityId<Unit>> offenders;
        // Deviation #22: the last prune found no member in a fight and kept the offenders it would forget.
        bool pruneGrace = false;
        // ADR-0011 pkt 12 (KaM Remake fOrderTargetUnit, fOrderTargetGroup): the unit an AttackUnit order
        // attacks and the group it belonged to at the order; either may be dead until the next clean-up.
        EntityId<Unit> targetUnit;
        EntityId<Group> targetGroup;
        std::uint16_t followTicker = 0; // ticks the target was off orderTile while followed
        // KaM Remake fOrderLoc.Dir != dirNA: `direction` is an order's facing. An attack clears it, so its
        // repeat faces the leader's way.
        bool orderFacing = true;
        // KaM Remake fOrderLoc != (0, 0): orderTile holds an order point; a house attack and a storm clear
        // it.
        bool orderTileSet = true;
        // ADR-0011 pkt 13 (KaM Remake fOrderTargetHouse): the house an AttackHouse order attacks; it may be
        // destroyed until the next order check.
        EntityId<House> targetHouse;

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
            ar.check(self.order <= GroupOrder::Storm);
            ar.value(self.orderTile.x);
            ar.value(self.orderTile.y);
            ar.value(self.orderKind);
            ar.check(self.orderKind <= GroupOrderKind::Halt);
            ar.value(self.pushbackCount);
            ar.value(self.manualFormation);
            // World checks that each reserved tile is on the map.
            auto reserved = static_cast<std::uint32_t>(self.reservations.size());
            ar.count(reserved, kMaxMembers);
            if constexpr (Ar::kLoading) {
                self.reservations.resize(reserved);
            }
            std::uint32_t nextSlot = 0;
            for (auto& reservation : self.reservations) {
                ar.value(reservation.slot);
                ar.value(reservation.tile.x);
                ar.value(reservation.tile.y);
                ar.check(reservation.slot >= nextSlot && reservation.slot < self.members.size());
                nextSlot = std::uint32_t{reservation.slot} + 1;
            }
            ar.value(self.leaderCorrections);
            // World checks that the route stays on the map.
            ar.value(self.laneStart.x);
            ar.value(self.laneStart.y);
            ar.bytes(self.laneRoute, kMaxLaneRoute);
            for (const std::uint8_t code : self.laneRoute) {
                ar.check(code < kDirectionCount);
            }
            auto offsets = static_cast<std::uint32_t>(self.laneOffsets.size());
            ar.count(offsets, kMaxMembers);
            if constexpr (Ar::kLoading) {
                self.laneOffsets.resize(offsets);
            }
            for (auto& offset : self.laneOffsets) {
                ar.value(offset.x);
                ar.value(offset.y);
                ar.check(offset.x >= -kMaxLaneOffset && offset.x <= kMaxLaneOffset &&
                         offset.y >= -kMaxLaneOffset && offset.y <= kMaxLaneOffset);
            }
            ar.check(self.laneRoute.empty() ? self.laneOffsets.empty()
                                            : self.laneOffsets.size() == self.members.size());
            // World checks that the route is on the map.
            visitTiles(ar, self.flowRoute, kMaxFlowRoute);
            ar.value(self.flowBestPotential);
            ar.value(self.flowBestTick);
            ar.value(self.flowStartMin.x);
            ar.value(self.flowStartMin.y);
            ar.value(self.flowStartMax.x);
            ar.value(self.flowStartMax.y);
            ar.check(self.flowStartMin.x <= self.flowStartMax.x &&
                     self.flowStartMin.y <= self.flowStartMax.y);
            // ADR-0011 pkt 1: a duplicate is rejected; a dead or freed offender is not, as the prune drops
            // it.
            auto offenders = static_cast<std::uint32_t>(self.offenders.size());
            ar.count(offenders, kMaxOffenders);
            if constexpr (Ar::kLoading) {
                self.offenders.resize(offenders);
            }
            for (auto& offender : self.offenders) {
                EntityId<Unit>::visit(ar, offender);
                ar.check(!offender.empty());
            }
            if constexpr (Ar::kLoading) {
                std::vector<std::uint64_t> keys;
                keys.reserve(self.offenders.size());
                for (const auto& offender : self.offenders) {
                    keys.push_back((std::uint64_t{offender.slot} << 32U) | offender.generation);
                }
                std::ranges::sort(keys);
                ar.check(std::ranges::adjacent_find(keys) == keys.end());
            }
            ar.value(self.pruneGrace);
            // World checks the targets' slots; a target set only with an AttackUnit order.
            EntityId<Unit>::visit(ar, self.targetUnit);
            EntityId<Group>::visit(ar, self.targetGroup);
            ar.check(self.order == GroupOrder::AttackUnit ||
                     (self.targetUnit.empty() && self.targetGroup.empty()));
            ar.value(self.followTicker);
            ar.value(self.orderFacing);
            ar.value(self.orderTileSet);
            // World checks the slot; a house set only with an AttackHouse order.
            EntityId<House>::visit(ar, self.targetHouse);
            ar.check(self.order == GroupOrder::AttackHouse || self.targetHouse.empty());
        }
    };

}
