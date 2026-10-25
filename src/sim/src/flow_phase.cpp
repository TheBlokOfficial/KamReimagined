#include <kr/sim/flow_field.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <map>
#include <optional>
#include <queue>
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

        // A one-step route: the intent a stranger's exchange reads (ADR-0013 pkt 8, R10).
        [[nodiscard]] WalkAction flowWalk(Direction direction) {
            WalkAction walk;
            walk.route = {static_cast<std::uint8_t>(direction)};
            walk.flags = WalkAction::kFlow;
            return walk;
        }

        // The tile after `tile` on the member's detour; none off it or at its end.
        [[nodiscard]] std::optional<TilePos> detourStep(const MemberOrderTask& task, TilePos tile) {
            const auto at = std::ranges::find(task.detourRoute, tile);
            if (at == task.detourRoute.end() || std::next(at) == task.detourRoute.end()) {
                return std::nullopt;
            }
            return *std::next(at);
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
            // The member it swaps tiles with; this one starts both steps.
            std::optional<std::size_t> partner;
            bool exchanged = false; // took another member's target in this phase
            // Staying, it faces this stranger's tile with a step not taken (ADR-0013 pkt 10).
            std::optional<Direction> waitOn;
        };

        World& world;
        Group& group;
        const FlowField& field;
        std::vector<DiagonalStep>& diagonals;
        data::FlowRules rules;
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
                // A detour holds for its commit time and as long as its route leads on from the member, to a
                // tile no stranger holds: else a stranger on it would hold the member until stallTicks.
                if (task->detourEndTick != 0 && world.m_tick >= task->detourEndTick) {
                    const std::optional<TilePos> next = detourStep(*task, unit->tile);
                    if (!next || strangerAt(member, *next)) {
                        task->detourBlock = {};
                        task->detourRoute.clear();
                        task->detourEndTick = 0;
                    }
                }
                if (!unit->isStepping() && hasFlowAction(*unit)) {
                    member.state = State::Unplanned;
                    rate(i);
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

        // On the scale `towards` compares on: the field where the slot map has no value.
        void rate(std::size_t i) {
            Member& member = members[i];
            member.value = field.value(i, member.unit->tile);
            member.cutOff = member.value == kFlowUnreachable;
            if (member.cutOff) {
                member.value = field.fieldValue(member.unit->tile);
            }
        }

        // PIBT: a root moves only to a strictly better tile, else stays; a member pushed from `parent`'s
        // tile yields to any free corridor tile but the parent's, or stays and fails its pusher. Only a root
        // exchanges (ADR-0013 pkt 9): a pushed member's partner would have to take the parent's tile.
        bool plan(std::size_t i, std::optional<TilePos> parent) {
            Member& member = members[i];
            const TilePos from = member.unit->tile;
            member.state = State::InProgress;
            const data::StepTicks ticks = world.m_unitDefinitions.stepTicksOf(member.unit->type);
            MemberOrderTask& task = *member.task;
            const bool returning =
                task.lastEnteredTick != 0 && world.m_tick - task.lastEnteredTick < rules.noReturnTicks;
            const bool blocked = world.m_tick < task.detourEndTick && !task.detourRoute.empty();
            const std::optional<TilePos> onRoute = detourStep(task, from);
            // Off its slot map a member compares tiles on the multi-source field, which leads to the nearest
            // target of the formation, not its own: the straight way to the slot comes first, the field
            // second.
            const bool byField = offSlotMap(i, from);
            struct Candidate {
                std::int32_t distance;
                std::uint32_t value;
                std::int64_t index;
                Direction direction;
                bool back;  // the tile left by the last step, open to an exchange only
                bool route; // the detour's next tile: first, whatever its value (ADR-0013 pkt 6, 10)
            };
            std::array<Candidate, kDirectionCount> candidates{};
            std::size_t count = 0;
            for (std::int32_t d = 0; d < kDirectionCount; ++d) {
                const auto direction = static_cast<Direction>(d);
                const TilePos to = neighbour(from, direction);
                if (to == parent || !world.m_occupancy.contains(to) ||
                    (isDiagonal(direction) ? ticks.diagonal : ticks.straight) == 0 ||
                    (isDiagonal(direction) && !world.m_passability.canStepDiagonal(from, to)) ||
                    (blocked && to == task.detourBlock)) {
                    continue;
                }
                const std::int64_t index = std::int64_t{to.y} * world.m_terrain.width() + to.x;
                if (to == onRoute) {
                    if (world.m_passability.passable(to.x, to.y, world.passabilityOf(member.unit->type))) {
                        candidates[count++] = {0, 0, index, direction, false, true};
                    }
                    continue;
                }
                const std::uint32_t value = towards(i, from, to);
                if (value != kFlowUnreachable && (parent.has_value() || value < member.value)) {
                    candidates[count++] = {slotDistance(i, byField, to),
                                           value,
                                           index,
                                           direction,
                                           returning && to == task.lastEnteredTile,
                                           false};
                }
            }
            std::sort(candidates.begin(), candidates.begin() + static_cast<std::ptrdiff_t>(count),
                      [](const Candidate& a, const Candidate& b) {
                          if (a.route != b.route) {
                              return a.route;
                          }
                          if (a.distance != b.distance) {
                              return a.distance < b.distance;
                          }
                          return a.value != b.value ? a.value < b.value : a.index < b.index;
                      });
            std::optional<Direction> waitOn; // the best tile a stranger holds, better than the own one
            for (std::size_t c = 0; c < count; ++c) {
                const TilePos to = neighbour(from, candidates[c].direction);
                std::optional<std::size_t> occupant;
                if (!isFree(from, to, occupant)) {
                    if (!waitOn && !candidates[c].back &&
                        (candidates[c].route || candidates[c].value < member.value) &&
                        strangerAt(member, to)) {
                        waitOn = candidates[c].direction;
                    }
                    continue;
                }
                if (member.cutOff && !parent && occupant) {
                    continue; // a cut off root takes free tiles only, it pushes nobody off a target
                }
                if (world.m_movementMode == MovementMode::Flow2 && occupant) {
                    if (tswapStep(i, *occupant, c == 0 && !candidates[c].route, candidates[c].direction,
                                  candidates[c].back)) {
                        return true;
                    }
                    continue; // groupmates are never pushed: wait or take another better tile
                }
                if (!parent && occupant) {
                    const std::size_t j = *occupant;
                    const bool onTarget = members[j].task->orderTile == to;
                    if (onTarget && c == 0 && !candidates[c].route && i > 0 && j > 0 && !member.exchanged) {
                        exchangeTargets(i, j);
                        const bool planned = plan(j, std::nullopt);
                        // The displaced member is at `i` now, past the order loop: it stands unless the new
                        // owner's plan has reached it.
                        if (members[i].state == State::Unplanned) {
                            members[i].plan = members[i].unit->tile;
                            members[i].state = State::Planned;
                            executed.push_back(i);
                        }
                        return planned;
                    }
                    // Review R5: a partner on its target swaps targets or yields, never tiles.
                    if (!onTarget && swapTiles(i, j, candidates[c].direction)) {
                        return true;
                    }
                }
                if (candidates[c].back && !(member.exchanged && to == member.task->orderTile)) {
                    continue; // only an exchange steps back at once (ADR-0013 pkt 8, 9)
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
            // A member left standing goes round a stranger blocking it since it came here, last made progress
            // or the stranger came, and into the corridor from off it at once (ADR-0013 pkt 6, 10). A pushed
            // one too: the back of a column plans its front as pushed, and a front that never faced its
            // stranger would neither exchange with it nor go round it, so two groups head-on would stand.
            const bool off =
                field.value(i, from) == kFlowUnreachable && field.fieldValue(from) == kFlowUnreachable;
            const std::uint32_t since = std::max({task.progressTick, task.lastEnteredTick,
                                                  waitOn ? strangerSince(neighbour(from, *waitOn)) : 0});
            member.plan = from; // not the tile tried last, which the second pass would find taken
            if (task.detourEndTick == 0 &&
                (off || (waitOn && world.m_tick - since >= rules.strangerWaitTicks)) &&
                startDetour(i, waitOn ? neighbour(from, *waitOn) : from)) {
                return plan(i, parent);
            }
            member.waitOn = waitOn;
            member.state = State::Planned;
            executed.push_back(i);
            return !parent.has_value();
        }

        // The value of `to` for member `i` stepping from `from`, on the scale of `from`: the field where the
        // slot map does not cover `from`, else the slot map, which a member does not leave (ADR-0013 pkt 7).
        // value() alone mixes the two at the zone's edge, where the slot map may exceed the field. A slot
        // map covering the corridor leads its member out of the zone and back, round a wall say.
        // A member whose own slot map does not reach its tile (its target is cut off from it, by water in
        // the zone say) would never move or yield, so it follows the field and may leave the zone.
        [[nodiscard]] std::uint32_t towards(std::size_t i, TilePos from, TilePos to) const noexcept {
            if (field.value(i, from) == kFlowUnreachable || !field.slotMapCovers(i, from)) {
                return field.fieldValue(to);
            }
            return field.slotMapCovers(i, to) ? field.value(i, to) : kFlowUnreachable;
        }

        // Review R5: tiles are swapped only when the partner fares no worse on the member's tile, so with the
        // member strictly better off the pair never swaps back.
        bool swapTiles(std::size_t i, std::size_t j, Direction direction, bool anyValue = false) {
            Member& member = members[i];
            Member& partner = members[j];
            const TilePos from = member.unit->tile;
            const TilePos to = partner.unit->tile;
            const data::StepTicks ticks = world.m_unitDefinitions.stepTicksOf(partner.unit->type);
            const std::uint32_t value = towards(j, to, from);
            if ((isDiagonal(direction) ? ticks.diagonal : ticks.straight) == 0 || value == kFlowUnreachable ||
                (value > partner.value && !anyValue)) {
                return false;
            }
            member.plan = to;
            member.direction = direction;
            member.partner = j;
            member.state = State::Planned;
            partner.plan = from;
            partner.direction =
                static_cast<Direction>((static_cast<std::int32_t>(direction) + 4) % kDirectionCount);
            partner.state = State::Planned;
            if (isDiagonal(direction)) {
                diagonals.emplace_back(from, to); // the partner's step shares this diagonal
            }
            executed.push_back(i);
            return true;
        }

        // Flow2 (ADR-0013 pkt 15): member `i` meets groupmate `j`, unplanned, on its next tile; `best` when
        // that tile is its best one, `back` when it is the tile left by the last step. No push: a target swap
        // with `j` standing on its target, a tile exchange of the leader, a target rotation round a cycle of
        // waiting members, or else a wait.
        bool tswapStep(std::size_t i, std::size_t j, bool best, Direction direction, bool back) {
            const TilePos to = members[j].unit->tile;
            const bool onTarget = members[j].task->orderTile == to;
            if (onTarget && best && i > 0 && j > 0 && !members[i].exchanged) {
                exchangeTargets(i, j); // `i` is the standing one now, off to the walker's target
                static_cast<void>(plan(i, std::nullopt));
                stay(j);
                return true;
            }
            // The leader keeps its target (ADR-0013 pkt 5): it exchanges tiles with a groupmate that would
            // not step on anyway, and a groupmate exchanges tiles with it on its target when the tile past it
            // is free, so the two never trade back. These exchanges skip the value and return guards of
            // swapTiles, so none steps back on the tile just left, or the pair would swing.
            if (i == 0 && !back && (onTarget || !walksOn(j)) && swapTiles(i, j, direction, true)) {
                return true;
            }
            if (j == 0 && onTarget && best && !back) {
                const std::optional<TilePos> past = wanted(i, to);
                if (past && world.m_occupancy.occupantAt(*past) == 0 && swapTiles(i, j, direction, true)) {
                    return true;
                }
            }
            return best && i > 0 && rotateCycle(i);
        }

        // Whether member `i` at `from` compares tiles on the field rather than on its slot map.
        [[nodiscard]] bool offSlotMap(std::size_t i, TilePos from) const noexcept {
            return field.value(i, from) == kFlowUnreachable || !field.slotMapCovers(i, from);
        }

        // The first key plan sorts the tiles of member `i` by: off its slot map, the octile distance to its
        // target, else none.
        [[nodiscard]] std::int32_t slotDistance(std::size_t i, bool byField, TilePos tile) const {
            const TilePos target = members[i].task->orderTile;
            const std::int32_t dx = std::abs(tile.x - target.x);
            const std::int32_t dy = std::abs(tile.y - target.y);
            return byField ? 10 * std::max(dx, dy) + 4 * std::min(dx, dy) : 0;
        }

        // The tile member `k` would step to from `from` if it were free, as plan sorts them: the better
        // tiles by octile distance (off the slot map), value and tile index. With `freeOnly`, among the
        // tiles nobody holds.
        [[nodiscard]] std::optional<TilePos> wanted(std::size_t k, TilePos from,
                                                    bool freeOnly = false) const {
            const data::StepTicks ticks = world.m_unitDefinitions.stepTicksOf(members[k].unit->type);
            const std::uint32_t own = towards(k, from, from);
            const bool byField = offSlotMap(k, from);
            std::optional<TilePos> best;
            std::array<std::int64_t, 3> bestKey{};
            for (std::int32_t d = 0; d < kDirectionCount; ++d) {
                const auto direction = static_cast<Direction>(d);
                const TilePos to = neighbour(from, direction);
                if (!world.m_occupancy.contains(to) ||
                    (isDiagonal(direction) ? ticks.diagonal : ticks.straight) == 0 ||
                    (isDiagonal(direction) && !world.m_passability.canStepDiagonal(from, to)) ||
                    (freeOnly && world.m_occupancy.occupantAt(to) != 0)) {
                    continue;
                }
                const std::uint32_t value = towards(k, from, to);
                const std::array<std::int64_t, 3> key{slotDistance(k, byField, to), value,
                                                      std::int64_t{to.y} * world.m_terrain.width() + to.x};
                if (value < own && (!best || key < bestKey)) {
                    best = to;
                    bestKey = key;
                }
            }
            return best;
        }

        // Whether member `k` has a free better tile to step to by itself.
        [[nodiscard]] bool walksOn(std::size_t k) const {
            const std::optional<TilePos> next = wanted(k, members[k].unit->tile);
            return next && *next != members[0].unit->tile && world.m_occupancy.occupantAt(*next) == 0;
        }

        // The groupmate standing on `tile`, waiting: unplanned with no free better tile to step to, or
        // planned to stay, and off its target.
        [[nodiscard]] std::optional<std::size_t> waiterAt(TilePos tile) const {
            const std::uint32_t held = world.m_occupancy.occupantAt(tile);
            for (std::size_t j = 0; held != 0 && j < members.size(); ++j) {
                if (group.members[j].slot + 1 == held) {
                    const Member& other = members[j];
                    const bool waits = (other.state == State::Unplanned && !wanted(j, tile, true)) ||
                                       (other.state == State::Planned && other.plan == other.unit->tile);
                    return waits && other.task->orderTile != tile ? std::optional{j} : std::nullopt;
                }
            }
            return std::nullopt;
        }

        // TSWAP's deadlock rule: when the chain of members each wanting the next one's tile comes back to
        // `i`, each one takes the target of the one wanting its tile, and all wait a phase. The leader keeps
        // its target, so a chain through it does not rotate; it exchanges tiles instead.
        bool rotateCycle(std::size_t i) {
            constexpr std::size_t kMaxCycle = 32;
            std::vector<std::size_t> cycle{i};
            for (std::size_t k = i; cycle.size() <= kMaxCycle;) {
                const std::optional<TilePos> next = wanted(k, members[k].unit->tile);
                if (next && *next == members[i].unit->tile && cycle.size() > 1) {
                    for (std::size_t m = 0; m + 1 < cycle.size(); ++m) {
                        exchangeTargets(cycle[m], cycle[m + 1]);
                    }
                    for (const std::size_t member : cycle) {
                        stay(member);
                    }
                    return true;
                }
                const std::optional<std::size_t> j = next ? waiterAt(*next) : std::nullopt;
                if (!j || *j == 0 || std::ranges::find(cycle, *j) != cycle.end()) {
                    return false;
                }
                cycle.push_back(*j);
                k = *j;
            }
            return false;
        }

        void stay(std::size_t k) {
            members[k].plan = members[k].unit->tile;
            members[k].state = State::Planned;
            executed.push_back(k);
        }

        // ADR-0013 pkt 9 (review R4, R8): member `i` takes the target of `j`, standing on it, and `j` gets
        // the target of `i`, deeper in the formation. The index stays the slot, so the members trade their
        // entries, and the reservations, keyed by slot, stay put.
        void exchangeTargets(std::size_t i, std::size_t j) {
            std::swap(group.members[i], group.members[j]);
            std::swap(members[i], members[j]);
            std::swap(members[i].task->orderTile, members[j].task->orderTile);
            std::swap(members[i].task->exact, members[j].task->exact);
            members[i].task->pending = PendingOrder::Walk;
            members[j].exchanged = true;
            rate(i);
            rate(j);
        }

        // `occupant`: the unplanned member of N standing on `to`, to be pushed.
        bool isFree(TilePos from, TilePos to, std::optional<std::size_t>& occupant) const {
            for (const Member& other : members) {
                if ((other.state == State::InProgress || other.state == State::Planned) && other.plan == to) {
                    return false;
                }
                // Flow2 follows a tick later, so a row never shifts as one (ADR-0013 pkt 15).
                if (other.state == State::Planned && other.unit->tile == to &&
                    world.m_movementMode == MovementMode::Flow2) {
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

        [[nodiscard]] bool strangerAt(const Member& member, TilePos tile) const {
            const std::uint32_t held = world.m_occupancy.occupantAt(tile);
            const Unit* holder = held == 0 ? nullptr : world.m_units.get(world.m_units.idAt(held - 1));
            return holder != nullptr && !world.flowGroupmates(*member.unit, *holder);
        }

        // Since when the stranger on `tile` holds it, as far as known: a member of another Flow group since
        // its last step. Head-on in a column, the member waited for its groupmates long before, and would
        // go round a stranger that has just come and is about to exchange with it.
        [[nodiscard]] std::uint32_t strangerSince(TilePos tile) const {
            const Unit* holder =
                world.m_units.get(world.m_units.idAt(world.m_occupancy.occupantAt(tile) - 1));
            const auto* task = std::get_if<MemberOrderTask>(&holder->task);
            return task != nullptr ? task->lastEnteredTick : 0;
        }

        // ADR-0013 pkt 6, 10: a route round the strangers' tiles and `blocked` to the nearest tile with a
        // smaller value on the member's own scale (value(), not the field: an approach map lifts it), by
        // integer Dijkstra over at most detourNodeLimit expanded nodes, as A* cannot aim at the nearest of
        // many goals. A failed search, too, waits detourCommitTicks before the next one.
        bool startDetour(std::size_t i, TilePos blocked) {
            const Member& member = members[i];
            MemberOrderTask& task = *member.task;
            const TilePos from = member.unit->tile;
            // A cut off member rates its tile on the field (rate), so its goal is a tile lower on the field.
            const auto valueOf = [&](TilePos tile) {
                return member.cutOff ? field.fieldValue(tile) : field.value(i, tile);
            };
            const std::int64_t width = world.m_terrain.width();
            const Passability passability = world.passabilityOf(member.unit->type);
            const data::StepTicks ticks = world.m_unitDefinitions.stepTicksOf(member.unit->type);
            const auto key = [width](TilePos tile) { return std::int64_t{tile.y} * width + tile.x; };
            const auto tileOf = [width](std::int64_t at) {
                return TilePos{static_cast<std::int32_t>(at % width), static_cast<std::int32_t>(at / width)};
            };
            struct Seen {
                std::uint32_t cost;
                std::int64_t parent; // -1 at the start
                bool closed;
            };
            std::map<std::int64_t, Seen> seen{{key(from), {0, -1, false}}};
            using Open = std::pair<std::uint32_t, std::int64_t>; // ties go to the lower tile index
            std::priority_queue<Open, std::vector<Open>, std::greater<>> open;
            open.emplace(0, key(from));
            task.detourBlock = blocked;
            task.detourRoute.clear();
            task.detourEndTick = world.m_tick + rules.detourCommitTicks;
            for (std::uint32_t expanded = 0; !open.empty() && expanded < rules.detourNodeLimit;) {
                const auto [cost, at] = open.top();
                open.pop();
                Seen& node = seen.at(at);
                if (node.closed) {
                    continue;
                }
                node.closed = true;
                ++expanded;
                const TilePos tile = tileOf(at);
                if (tile != from && valueOf(tile) < member.value) {
                    for (std::int64_t k = at; k != -1; k = seen.at(k).parent) {
                        task.detourRoute.push_back(tileOf(k));
                    }
                    std::ranges::reverse(task.detourRoute);
                    return true;
                }
                for (std::int32_t d = 0; d < kDirectionCount; ++d) {
                    const auto direction = static_cast<Direction>(d);
                    const TilePos to = neighbour(tile, direction);
                    if ((isDiagonal(direction) ? ticks.diagonal : ticks.straight) == 0 ||
                        !world.m_occupancy.contains(to) ||
                        !world.m_passability.passable(to.x, to.y, passability) ||
                        (isDiagonal(direction) && !world.m_passability.canStepDiagonal(tile, to)) ||
                        to == blocked || strangerAt(member, to)) {
                        continue;
                    }
                    const std::uint32_t next = cost + (isDiagonal(direction) ? kFlowDiagonal : kFlowStraight);
                    const auto [it, fresh] = seen.try_emplace(key(to), Seen{next, at, false});
                    if (fresh || (!it->second.closed && next < it->second.cost)) {
                        it->second = {next, at, false};
                        open.emplace(next, key(to));
                    }
                }
            }
            return false;
        }

        void execute(std::size_t i) {
            const Member& member = members[i];
            Unit& unit = *member.unit;
            if (member.plan == unit.tile) {
                auto* walk = std::get_if<WalkAction>(&unit.action);
                if (member.waitOn) {
                    // The same wait goes on, its interaction state with it; a stranger's exchange reads it.
                    const auto code = static_cast<std::uint8_t>(*member.waitOn);
                    if (walk == nullptr || walk->routeIndex >= walk->route.size() ||
                        walk->route[walk->routeIndex] != code) {
                        world.releaseFightVertex(unit);
                        unit.action = flowWalk(*member.waitOn);
                        world.stand(unit);
                    }
                } else if (walk != nullptr) {
                    unit.action = StayAction{};
                    world.stand(unit);
                }
                return;
            }
            noteProgress(i);
            world.releaseFightVertex(unit);
            unit.action = flowWalk(member.direction);
            auto& walk = std::get<WalkAction>(unit.action);
            if (member.partner) {
                const Member& partner = members[*member.partner];
                noteProgress(*member.partner);
                world.releaseFightVertex(*partner.unit);
                partner.unit->action = flowWalk(partner.direction);
                world.beginExchange(group.members[i], unit, walk, ticksOf(member),
                                    group.members[*member.partner], *partner.unit,
                                    std::get<WalkAction>(partner.unit->action), ticksOf(partner),
                                    member.direction);
                return;
            }
            walk.stepTaken();
            world.startStep(group.members[i], unit, member.direction, ticksOf(member), false);
        }

        [[nodiscard]] std::uint16_t ticksOf(const Member& member) const {
            const data::StepTicks ticks = world.m_unitDefinitions.stepTicksOf(member.unit->type);
            return isDiagonal(member.direction) ? ticks.diagonal : ticks.straight;
        }

        void noteProgress(std::size_t i) const {
            const Member& member = members[i];
            if (towards(i, member.unit->tile, member.plan) < member.value) {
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
                        .rules = groupRules().flow,
                        .members = std::vector<FlowPhase::Member>(group.members.size()),
                        .executed = {}};
        phase.run();
    }

}
