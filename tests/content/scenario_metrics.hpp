#pragma once

#include <kr/sim/entity_id.hpp>
#include <kr/sim/group.hpp>
#include <kr/sim/placement.hpp>
#include <kr/sim/unit.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <variant>
#include <vector>

// Measures how the groups of a world run move, tick by tick: the numbers a movement scenario pins as ceilings
// (docs/recon/group-movement-recon/m1b-map.md). Used by the hidden metrics dump only; call observe() at tick
// 0 and after every World::tick().
namespace kr::content::testing {

    // What one group did over the run. Ticks are world ticks; -1 means it never happened.
    struct GroupMetrics {
        std::int64_t firstOrderTick = -1; // first tick the group had an order running
        std::int64_t clearTick =
            -1; // first tick after that when no order runs and every member is on its slot
        std::int64_t firstStepTick = -1;     // first tick any member changed tile
        std::int64_t lastFirstStepTick = -1; // first tick by which every member had changed tile once
        std::uint32_t longestStand = 0; // longest run of ticks a walking member kept tile, next tile and step
        std::uint32_t stalls10 = 0;     // stand episodes that reached 10 ticks
        std::uint32_t stalls30 = 0;     // ... reached 30 ticks
        std::uint16_t pushbacks = 0;    // highest Group::pushbackCount seen
        std::uint32_t peakStarts =
            0; // most members that began a step (tile == next before, stepping now) in one tick
        std::uint32_t steps = 0;     // tile changes over all members
        std::uint32_t reversals = 0; // tile changes back onto the tile held before the previous one
    };

    class MovementMeter {
    public:
        void observe(const sim::World& world) {
            const std::uint32_t tick = world.tickCount();
            world.groups().forEach([&](sim::EntityId<sim::Group> id, const sim::Group& group) {
                observeGroup(world, tick, id.slot, group);
            });
        }

        // By group slot, in slot order.
        [[nodiscard]] const std::map<std::uint32_t, GroupMetrics>& groups() const noexcept {
            return m_groups;
        }

    private:
        struct Member {
            bool seen = false;
            sim::TilePos tile;
            sim::TilePos before; // the tile held before `tile`
            sim::TilePos next;
            std::uint16_t step = 0;
            std::uint32_t stand = 0;
            bool moved = false;
        };

        struct Track {
            std::vector<Member> members; // by formation slot
        };

        static bool onSlot(const sim::Group& group, std::size_t slot, const sim::Unit& unit) {
            const sim::TilePos offset =
                sim::groupOffset(group.direction, static_cast<std::int32_t>(slot), group.unitsPerRow);
            return unit.tile == sim::TilePos{group.orderTile.x + offset.x, group.orderTile.y + offset.y} &&
                   !unit.isStepping() && std::holds_alternative<sim::NoTask>(unit.task) &&
                   unit.direction == group.direction;
        }

        void observeGroup(const sim::World& world, std::uint32_t tick, std::uint32_t key,
                          const sim::Group& group) {
            GroupMetrics& metrics = m_groups[key];
            Track& track = m_tracks[key];
            track.members.resize(group.members.size());
            if (group.order != sim::GroupOrder::None && metrics.firstOrderTick < 0) {
                metrics.firstOrderTick = tick;
            }
            metrics.pushbacks = std::max(metrics.pushbacks, group.pushbackCount);

            std::uint32_t starts = 0;
            bool allOnSlots = true;
            bool allMoved = true;
            for (std::size_t slot = 0; slot < group.members.size(); ++slot) {
                const sim::Unit* unit = world.units().get(group.members[slot]);
                if (unit == nullptr || sim::isDeadOrDying(*unit)) {
                    continue;
                }
                Member& member = track.members[slot];
                allOnSlots = allOnSlots && onSlot(group, slot, *unit);
                if (member.seen) {
                    if (unit->tile != member.tile) {
                        ++metrics.steps;
                        if (unit->tile == member.before) {
                            ++metrics.reversals;
                        }
                        if (metrics.firstStepTick < 0) {
                            metrics.firstStepTick = tick;
                        }
                        member.moved = true;
                        member.before = member.tile;
                    }
                    if (unit->isStepping() && member.next == member.tile) {
                        ++starts;
                    }
                    const bool walking = std::holds_alternative<sim::WalkAction>(unit->action);
                    if (walking && unit->tile == member.tile && unit->next == member.next &&
                        unit->step == member.step) {
                        ++member.stand;
                        metrics.longestStand = std::max(metrics.longestStand, member.stand);
                        metrics.stalls10 += member.stand == 10 ? 1 : 0;
                        metrics.stalls30 += member.stand == 30 ? 1 : 0;
                    } else {
                        member.stand = 0;
                    }
                } else {
                    member.before = unit->tile;
                }
                member.seen = true;
                member.tile = unit->tile;
                member.next = unit->next;
                member.step = unit->step;
                allMoved = allMoved && member.moved;
            }
            metrics.peakStarts = std::max(metrics.peakStarts, starts);
            if (metrics.lastFirstStepTick < 0 && metrics.firstStepTick >= 0 && allMoved) {
                metrics.lastFirstStepTick = tick;
            }
            if (metrics.clearTick < 0 && metrics.firstOrderTick >= 0 && tick > metrics.firstOrderTick &&
                group.order == sim::GroupOrder::None && allOnSlots) {
                metrics.clearTick = tick;
            }
        }

        std::map<std::uint32_t, GroupMetrics> m_groups;
        std::map<std::uint32_t, Track> m_tracks;
    };

}
