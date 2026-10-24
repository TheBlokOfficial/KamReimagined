#include <kr/sim/flow_field.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

// The step phase of a Flow group (ADR-0013 pkt 8): the members standing on a node pick their next tiles by
// recursive PIBT with priority inheritance over the group's flow values, and their steps start here, before
// the units' update moves them.

namespace kr::sim {

    namespace {

        using DiagonalStep = std::pair<TilePos, TilePos>;

        // Two diagonal steps through one vertex along different diagonals pass through each other; a swap
        // shares the diagonal (ADR-0013 pkt 9, R7).
        [[nodiscard]] bool crosses(DiagonalStep a, DiagonalStep b) noexcept {
            const auto corner = [](DiagonalStep s) {
                return TilePos{std::max(s.first.x, s.second.x), std::max(s.first.y, s.second.y)};
            };
            const auto nwSe = [](DiagonalStep s) { return s.second.x - s.first.x == s.second.y - s.first.y; };
            return corner(a) == corner(b) && nwSe(a) != nwSe(b);
        }

        // At rest, the open-ended stay every ended action leaves, or on a phase step without an agreed
        // exchange. Any other action (a stranger's push, a turn) makes the member an obstacle until it ends.
        [[nodiscard]] bool hasFlowAction(const Unit& unit) noexcept {
            if (const auto* stay = std::get_if<StayAction>(&unit.action)) {
                return stay->ticksLeft == 0 && !stay->locked;
            }
            const auto* walk = std::get_if<WalkAction>(&unit.action);
            return walk != nullptr && (walk->flags & WalkAction::kFlow) != 0 &&
                   (walk->flags & WalkAction::kDoExchange) == 0;
        }

    }

    struct World::FlowPhase {
        // Out: not in N, an obstacle. InProgress: on the PIBT stack, its tile blocked to its descendants.
        enum class State : std::uint8_t { Out, Unplanned, InProgress, Planned };
        struct Member {
            Unit* unit = nullptr;
            MemberOrderTask* task = nullptr;
            State state = State::Out;
            std::uint32_t value = kFlowUnreachable;
            bool cutOff = false;   // its slot map does not reach its tile: it follows the field (see towards)
            TilePos plan;          // the tile chosen, or tried while InProgress; the own tile to stay
            Direction direction{}; // of the step to `plan`
        };

        World& world;
        const Group& group;
        const FlowField& field;
        std::vector<DiagonalStep>& diagonals;
        std::uint16_t noReturn = 0; // FlowRules::noReturnTicks
        std::vector<Member> members;
        std::vector<std::size_t> executed; // the current tree in post-order: a leaf frees its tile first

        void run() {
            std::vector<std::size_t> order;
            for (std::size_t i = 0; i < group.members.size(); ++i) {
                Unit* unit = world.m_units.get(group.members[i]);
                auto* task = unit != nullptr && world.m_units.isAlive(group.members[i])
                                 ? std::get_if<MemberOrderTask>(&unit->task)
                                 : nullptr;
                if (task == nullptr) {
                    continue;
                }
                Member& member = members[i];
                member.unit = unit;
                member.task = task;
                // A member on its target holds no pending walk, so checkOrderDone sees it idle and done.
                const bool onTarget = !unit->isStepping() && unit->tile == task->orderTile;
                task->pending = onTarget ? PendingOrder::None : PendingOrder::Walk;
                if (task->progressTick == 0 || onTarget) {
                    task->progressTick = world.m_tick;
                }
                if (!unit->isStepping() && hasFlowAction(*unit)) {
                    member.state = State::Unplanned;
                    // On the scale `towards` compares on: the field where the slot map has no value.
                    member.value = field.value(i, unit->tile);
                    member.cutOff = member.value == kFlowUnreachable;
                    if (member.cutOff) {
                        member.value = field.fieldValue(unit->tile);
                    }
                    member.plan = unit->tile;
                    order.push_back(i);
                }
            }
            // The cut off members last: their field minimum is somebody else's target, so they must not
            // hold it against its owner. Then the longest without progress, the farthest, the lower slot.
            std::ranges::sort(order, [&](std::size_t a, std::size_t b) {
                if (members[a].cutOff != members[b].cutOff) {
                    return members[b].cutOff;
                }
                const std::uint32_t waitA = world.m_tick - members[a].task->progressTick;
                const std::uint32_t waitB = world.m_tick - members[b].task->progressTick;
                if (waitA != waitB) {
                    return waitA > waitB;
                }
                return members[a].value != members[b].value ? members[a].value > members[b].value : a < b;
            });
            for (const std::size_t i : order) {
                if (members[i].state == State::Unplanned) {
                    executed.clear();
                    static_cast<void>(plan(i, std::nullopt));
                    for (const std::size_t done : executed) {
                        execute(done);
                    }
                }
            }
        }

        // PIBT: a root moves only to a strictly better tile, else stays; a member pushed from `parent`'s
        // tile yields to any free corridor tile but the parent's, or stays and fails its pusher.
        bool plan(std::size_t i, std::optional<TilePos> parent) {
            Member& member = members[i];
            const TilePos from = member.unit->tile;
            member.state = State::InProgress;
            const data::StepTicks ticks = world.m_unitDefinitions.stepTicksOf(member.unit->type);
            const bool returning =
                member.task->lastEnteredTick != 0 && world.m_tick - member.task->lastEnteredTick < noReturn;
            struct Candidate {
                std::uint32_t value;
                std::int64_t index;
                Direction direction;
            };
            std::array<Candidate, kDirectionCount> candidates{};
            std::size_t count = 0;
            for (std::int32_t d = 0; d < kDirectionCount; ++d) {
                const auto direction = static_cast<Direction>(d);
                const TilePos to = neighbour(from, direction);
                if (to == parent || !world.m_occupancy.contains(to) ||
                    (isDiagonal(direction) ? ticks.diagonal : ticks.straight) == 0 ||
                    (isDiagonal(direction) && !world.m_passability.canStepDiagonal(from, to)) ||
                    (returning && to == member.task->lastEnteredTile)) {
                    continue;
                }
                const std::uint32_t value = towards(i, from, to);
                if (value != kFlowUnreachable && (parent.has_value() || value < member.value)) {
                    candidates[count++] = {value, std::int64_t{to.y} * world.m_terrain.width() + to.x,
                                           direction};
                }
            }
            std::sort(candidates.begin(), candidates.begin() + static_cast<std::ptrdiff_t>(count),
                      [](const Candidate& a, const Candidate& b) {
                          return a.value != b.value ? a.value < b.value : a.index < b.index;
                      });
            for (std::size_t c = 0; c < count; ++c) {
                const TilePos to = neighbour(from, candidates[c].direction);
                std::optional<std::size_t> occupant;
                if (!isFree(from, to, occupant) || (member.cutOff && !parent && occupant)) {
                    continue; // a cut off root takes free tiles only, it pushes nobody off a target
                }
                member.plan = to;
                member.direction = candidates[c].direction;
                const bool diagonal = isDiagonal(member.direction);
                if (diagonal) {
                    diagonals.emplace_back(from, to);
                }
                if (!occupant || plan(*occupant, from)) {
                    member.state = State::Planned;
                    executed.push_back(i);
                    return true;
                }
                if (diagonal) {
                    diagonals.pop_back();
                }
            }
            member.plan = from;
            member.state = State::Planned;
            executed.push_back(i);
            return !parent.has_value();
        }

        // The value of `to` for member `i` stepping from `from`, on the scale of `from`: the field outside
        // the arrival zone, the slot map inside, which a member in the zone does not leave (ADR-0013 pkt 7).
        // value() alone mixes the two at the zone's edge, where the slot map may exceed the field.
        // A member whose own slot map does not reach its tile (its target is cut off from it, by water in
        // the zone say) would never move or yield, so it follows the field and may leave the zone.
        [[nodiscard]] std::uint32_t towards(std::size_t i, TilePos from, TilePos to) const noexcept {
            if (field.value(i, from) == kFlowUnreachable || !field.inArrivalZone(from)) {
                return field.fieldValue(to);
            }
            return field.inArrivalZone(to) ? field.value(i, to) : kFlowUnreachable;
        }

        // `occupant`: the unplanned member of N standing on `to`, to be pushed.
        bool isFree(TilePos from, TilePos to, std::optional<std::size_t>& occupant) const {
            for (const Member& other : members) {
                if ((other.state == State::InProgress || other.state == State::Planned) && other.plan == to) {
                    return false;
                }
            }
            if (from.x != to.x && from.y != to.y) {
                if (!world.m_vertexOccupancy.canCross(from, to) ||
                    std::ranges::any_of(diagonals, [&](DiagonalStep s) { return crosses(s, {from, to}); })) {
                    return false;
                }
            }
            const std::uint32_t held = world.m_occupancy.occupantAt(to);
            if (held == 0) {
                return true;
            }
            for (std::size_t j = 0; j < members.size(); ++j) {
                if (group.members[j].slot + 1 == held) {
                    // A planned member here walks off first; a stepping or busy one, or an ancestor, blocks.
                    if (members[j].state == State::Unplanned) {
                        occupant = j;
                    }
                    return members[j].state == State::Unplanned || members[j].state == State::Planned;
                }
            }
            return false; // a stranger
        }

        void execute(std::size_t i) {
            const Member& member = members[i];
            Unit& unit = *member.unit;
            if (member.plan == unit.tile) {
                if (std::holds_alternative<WalkAction>(unit.action)) {
                    unit.action = StayAction{};
                    world.stand(unit);
                }
                return;
            }
            const data::StepTicks ticks = world.m_unitDefinitions.stepTicksOf(unit.type);
            // A one-step route: the intent a stranger's exchange reads (ADR-0013 pkt 8, R10).
            WalkAction walk;
            walk.route = {static_cast<std::uint8_t>(member.direction)};
            walk.flags = WalkAction::kFlow;
            walk.stepTaken();
            unit.action = std::move(walk);
            world.startStep(group.members[i], unit, member.direction,
                            isDiagonal(member.direction) ? ticks.diagonal : ticks.straight, false);
            if (towards(i, unit.tile, member.plan) < member.value) {
                member.task->progressTick = world.m_tick;
            }
        }
    };

    void World::completeFlowSteps(Group& group) {
        if (group.order != GroupOrder::WalkTo) {
            return;
        }
        // A step that arrived ends before the phases read the nodes, so each lasts exactly its ticks.
        for (const EntityId<Unit> member : group.members) {
            Unit* unit = m_units.get(member);
            if (unit == nullptr || !m_units.isAlive(member) || unit->stepTotal == 0 ||
                unit->step != unit->stepTotal) {
                continue;
            }
            const TilePos left = unit->tile;
            completeStep(*unit);
            if (auto* task = std::get_if<MemberOrderTask>(&unit->task)) {
                task->lastEnteredTile = left;
                task->lastEnteredTick = m_tick;
            }
        }
    }

    void World::updateFlowGroup(EntityId<Group> id, Group& group,
                                std::vector<std::pair<TilePos, TilePos>>& diagonals) {
        if (group.order != GroupOrder::WalkTo) {
            return;
        }
        const FlowField* field = flowField(id);
        if (field == nullptr) {
            return;
        }
        FlowPhase phase{.world = *this,
                        .group = group,
                        .field = *field,
                        .diagonals = diagonals,
                        .noReturn = groupRules().flow.noReturnTicks,
                        .members = std::vector<FlowPhase::Member>(group.members.size()),
                        .executed = {}};
        phase.run();
    }

}
