#include <kr/core/random.hpp>
#include <kr/sim/combat_policy.hpp>
#include <kr/sim/formation_assignment.hpp>
#include <kr/sim/rng_domain.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <initializer_list>
#include <limits>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

// Interactions at a held tile (ADR-0009 pkt 3, movement review §5.1): a walker on a node whose next tile or
// crossed vertex is held tries the rows in their fixed order, until one decides. Each row is one function
// with its threshold in movement.json, so a rule is replaced by replacing either.

namespace kr::sim {

    enum class World::InteractionResult : std::uint8_t {
        Pass, // the row does not apply: the next one decides
        Wait, // the walker stands this tick
    };

    struct World::InteractionContext {
        EntityId<Unit> id;
        Unit& unit;
        WalkAction& walk;
        Direction direction;
        TilePos target;
        // The unit holding `target`; null when only the crossed vertex is in use.
        EntityId<Unit> opponentId;
        Unit* opponent;
        WalkAction* opponentWalk; // null when the opponent does not walk
        // The wait count the rows compare with their thresholds: the larger of the walker's and its walking
        // opponent's, so two blocked walkers escalate together; only the walker's own while its goal is
        // blocked (movement review I4).
        std::uint32_t highest;
        // The one UnitMove stream of the walker's update (movement review §5.4).
        core::RandomStream& random;
        // The one Combat stream of the walker's update, also for its opponent's check (ADR-0011 pkt 2).
        core::RandomStream& combat;
    };

    namespace {

        [[nodiscard]] constexpr Direction opposite(Direction direction) noexcept {
            return static_cast<Direction>((static_cast<std::int32_t>(direction) + 4) % kDirectionCount);
        }

        [[nodiscard]] std::optional<Direction> directionBetween(TilePos from, TilePos to) noexcept {
            for (std::int32_t index = 0; index < kDirectionCount; ++index) {
                if (neighbour(from, static_cast<Direction>(index)) == to) {
                    return static_cast<Direction>(index);
                }
            }
            return std::nullopt;
        }

        // The wait count that decides (InteractionContext::highest).
        [[nodiscard]] std::uint32_t decidingCount(const WalkAction& walk,
                                                  const WalkAction* opponentWalk) noexcept {
            const bool destBlocked = (walk.flags & WalkAction::kDestBlocked) != 0;
            return opponentWalk != nullptr && !destBlocked
                       ? std::max(walk.interactionCount, opponentWalk->interactionCount)
                       : walk.interactionCount;
        }

        // getOutOfTheWay's candidate order, row by row: a tie keeps the first.
        constexpr std::array kAsideOrder{Direction::NW, Direction::N,  Direction::NE, Direction::W,
                                         Direction::E,  Direction::SW, Direction::S,  Direction::SE};

        // An idle person can be pushed (KaM Remake: a Stay that is not locked); animals never are.
        [[nodiscard]] bool isPushable(const Unit& unit) noexcept {
            const auto* stay = std::get_if<StayAction>(&unit.action);
            return stay != nullptr && !stay->locked && !unit.isStepping() && unit.owner != kNatureOwner;
        }

        // KaM Remake's forced exchange: `tile`, a neighbour of the waiting unit, goes to the front of its
        // route; then straight on to the route's next node when that is one step from `tile`, else back to
        // the unit's own tile first. False when the route has no room.
        bool routeThrough(const PassabilityCache& passability, const Unit& waiting, WalkAction& walk,
                          TilePos tile) {
            const std::size_t index = walk.routeIndex;
            const TilePos next = neighbour(waiting.tile, static_cast<Direction>(walk.route[index]));
            const std::optional<Direction> onward = directionBetween(tile, next);
            const bool shortcut = onward && (!isDiagonal(*onward) || passability.canStepDiagonal(tile, next));
            if (walk.route.size() + (shortcut ? 1U : 2U) > WalkAction::kMaxRouteLength) {
                return false;
            }
            const Direction there = *directionBetween(waiting.tile, tile);
            const auto at = walk.route.begin() + static_cast<std::ptrdiff_t>(index);
            if (shortcut) {
                *at = static_cast<std::uint8_t>(*onward);
                walk.route.insert(at, static_cast<std::uint8_t>(there));
            } else {
                walk.route.insert(
                    at, {static_cast<std::uint8_t>(there), static_cast<std::uint8_t>(opposite(there))});
            }
            return true;
        }

        // KaM Remake CheckInteractionFreq: first at `after`, then every `every` counts. Empty rules never
        // fire.
        [[nodiscard]] constexpr bool checkFreq(std::uint32_t count,
                                               data::RepeatingThreshold threshold) noexcept {
            return threshold.every > 0 && count >= threshold.after &&
                   (count - threshold.after) % threshold.every == 0;
        }

        // KaM Remake's fWalkTo and fDistance: the walk's goal, or the route's end for a walk without one.
        [[nodiscard]] RouteGoal walkGoal(const Unit& unit, const WalkAction& walk) noexcept {
            if (walk.distance100 != WalkAction::kNoGoal) {
                return {.target = walk.target, .distance100 = walk.distance100};
            }
            TilePos end = unit.tile;
            for (std::size_t step = walk.routeIndex; step < walk.route.size(); ++step) {
                end = neighbour(end, static_cast<Direction>(walk.route[step]));
            }
            return {.target = end, .distance100 = 0};
        }

        // ADR-0012 pkt 7, 8: the group of `unit` while it stands on its own exact slot, its order taken,
        // during the group's walk order; null otherwise.
        [[nodiscard]] const Group* groupOnSlot(const Pool<Group>& groups, const Unit& unit) noexcept {
            const auto* order = std::get_if<MemberOrderTask>(&unit.task);
            const Group* group = unit.group.empty() ? nullptr : groups.get(unit.group);
            if (group == nullptr || !isMarchOrder(group->order) || order == nullptr ||
                order->pending != PendingOrder::None || !order->exact || unit.tile != order->orderTile) {
                return nullptr;
            }
            return group;
        }

        // ADR-0012 pkt 8 (W1b): the leader standing on its slot is not pushed by a member of its own group.
        // Units of other groups push it as usual, so they never wait out its order.
        [[nodiscard]] bool shieldedLeader(const Pool<Group>& groups, const Pool<Unit>& units,
                                          const Unit& standing, const Unit& walker) noexcept {
            const Group* group = groupOnSlot(groups, standing);
            return group != nullptr && walker.group == standing.group &&
                   units.get(group->members.front()) == &standing;
        }

        // ADR-0012 pkt 8 (W1b), past leaderSwapAfter: a walker of the standing leader's group, not pushed
        // itself and not going to that tile, swaps tiles with it. The leader walks two steps, onto the
        // walker's tile and straight back, as an agreed exchange, so the group order does not correct it.
        // `standingPassability` must allow the walker's tile. False when the swap does not apply.
        bool swapWithLeader(const Pool<Group>& groups, const PassabilityCache& passability,
                            Passability standingPassability, const Unit& walker, WalkAction& walk,
                            Direction direction, Unit& standing) {
            if (walk.status == InteractionStatus::Pushed || walker.group.empty() ||
                walker.group != standing.group || groupOnSlot(groups, standing) == nullptr ||
                walkGoal(walker, walk).target == standing.tile ||
                !passability.passable(walker.tile.x, walker.tile.y, standingPassability)) {
                return false;
            }
            standing.action =
                WalkAction{.route = {static_cast<std::uint8_t>(opposite(direction)),
                                     static_cast<std::uint8_t>(direction)},
                           .routeIndex = 0,
                           .target = standing.tile,
                           // No goal: a goal on its own tile would end the walk before the swap.
                           .distance100 = WalkAction::kNoGoal,
                           .interactionCount = 0,
                           .status = InteractionStatus::None,
                           .flags = WalkAction::kDoExchange};
            walk.flags = static_cast<std::uint8_t>(walk.flags | WalkAction::kDoExchange);
            return true;
        }

        // Instead of a push, a walker of the standing member's group, not pushed itself, trades order
        // targets with it: a pushed member would leave its slot only to walk back, while the trade lets the
        // walker stop on the slot it already reached and sends the idle one on, so the formation fills
        // without push chains. The index in the group stays the slot, so the two trade their entries. Both
        // take the new order in the next tick, the standing member with a route of its own. The leader keeps
        // its slot. Only an idle member on its slot trades, and the walker, now going there, is no such
        // member, so the pair never trades straight back. False when the trade does not apply.
        bool tradeTargetsWithStanding(Pool<Group>& groups, EntityId<Unit> walkerId, Unit& walker,
                                      WalkAction& walk, EntityId<Unit> standingId, Unit& standing) {
            auto* walkerOrder = std::get_if<MemberOrderTask>(&walker.task);
            // Deviation #28: a member that already traded on this way trades no more, else one trade hands
            // its old target to a member that trades it on again and the chain sends members back or aside.
            // A trade only where the standing member is closer to the walker's target than the walker: with
            // the target past it the walker would take a slot behind itself, and pushing past is better.
            if (walk.status == InteractionStatus::Pushed || walkerOrder == nullptr || walkerOrder->traded ||
                walker.group != standing.group || groupOnSlot(groups, standing) == nullptr ||
                assignmentCost(standing.tile, walkerOrder->orderTile) >=
                    assignmentCost(walker.tile, walkerOrder->orderTile)) {
                return false;
            }
            std::vector<EntityId<Unit>>& members = groups.get(standing.group)->members;
            const auto walkerAt = std::ranges::find(members, walkerId);
            const auto standingAt = std::ranges::find(members, standingId);
            if (walkerAt == members.begin() || standingAt == members.begin() || walkerAt == members.end() ||
                standingAt == members.end()) {
                return false;
            }
            std::iter_swap(walkerAt, standingAt);
            auto& standingOrder = std::get<MemberOrderTask>(standing.task);
            std::swap(walkerOrder->orderTile, standingOrder.orderTile);
            std::swap(walkerOrder->exact, standingOrder.exact);
            walkerOrder->pending = PendingOrder::Walk;
            standingOrder.pending = PendingOrder::Walk;
            walkerOrder->traded = true;
            standingOrder.traded = true;
            // The status stays, as after a step taken; the count starts again, so a later trade or push
            // waits out the push threshold anew instead of firing at once on the next blocker.
            walk.interactionCount = 0;
            return true;
        }

        // Lowest priority (row 6): the walker reports Waiting, uses only its own count and starts no
        // exchange, so others can get past it and force exchanges with it.
        void blockGoal(WalkAction& walk) noexcept {
            walk.flags = static_cast<std::uint8_t>(walk.flags | WalkAction::kDestBlocked);
            walk.status = InteractionStatus::Waiting;
        }

        // KaM Remake reports Trying before rows 5-7, whichever of them decides, unless the goal is blocked.
        void markTrying(WalkAction& walk) noexcept {
            if ((walk.flags & WalkAction::kDestBlocked) == 0) {
                walk.status = InteractionStatus::Trying;
            }
        }

        // KaM Remake ChangeStepTo (rows 5 and 7): the walker steps to `tile`, a neighbour of both its tile
        // and its next node, instead. When the node after next is one step from `tile`, `tile` replaces the
        // next node; else it goes in before it, and the walker steps on to the old next node from there. The
        // walker faces `tile` at once. False when the route has no room.
        bool changeStepTo(Unit& unit, WalkAction& walk, TilePos tile) {
            const std::size_t index = walk.routeIndex;
            const auto at = walk.route.begin() + static_cast<std::ptrdiff_t>(index);
            const TilePos next = neighbour(unit.tile, static_cast<Direction>(walk.route[index]));
            const Direction there = *directionBetween(unit.tile, tile);
            if (index + 1 < walk.route.size()) {
                const TilePos afterNext = neighbour(next, static_cast<Direction>(walk.route[index + 1]));
                if (tile == afterNext) {
                    // KaM Remake keeps the node twice, so its node index past this step is one higher than
                    // ours; lastSideStep follows to keep its index distances. It also stands one tick on
                    // `tile` when it skips the copy: a one-off tick that is not visible (movement review
                    // §5.3).
                    walk.lastSideStep = std::max(walk.lastSideStep - 1, WalkAction::kNoSideStep);
                    *at = static_cast<std::uint8_t>(there);
                    walk.route.erase(at + 1);
                    unit.direction = there;
                    return true;
                }
                if (const std::optional<Direction> onward = directionBetween(tile, afterNext)) {
                    *at = static_cast<std::uint8_t>(there);
                    *(at + 1) = static_cast<std::uint8_t>(*onward);
                    unit.direction = there;
                    return true;
                }
            }
            if (walk.route.size() + 1 > WalkAction::kMaxRouteLength) {
                return false;
            }
            *at = static_cast<std::uint8_t>(*directionBetween(tile, next));
            walk.route.insert(at, static_cast<std::uint8_t>(there));
            unit.direction = there;
            return true;
        }

    }

    core::RandomStream World::moveRandom(EntityId<Unit> id) const noexcept {
        return core::RandomStream(core::RngKey{.seed = m_seed,
                                               .domain = static_cast<std::uint16_t>(RngDomain::UnitMove),
                                               .salt = 0,
                                               .subject = id.slot,
                                               .nonce = m_tick});
    }

    core::RandomStream World::combatRandom(EntityId<Unit> id) const noexcept {
        return core::RandomStream(core::RngKey{.seed = m_seed,
                                               .domain = static_cast<std::uint16_t>(RngDomain::Combat),
                                               .salt = 0,
                                               .subject = id.slot,
                                               .nonce = m_tick});
    }

    void World::interact(EntityId<Unit> id, Unit& unit, WalkAction& walk, Direction direction,
                         core::RandomStream& random, core::RandomStream& combat) {
        // Movement review §5.1.
        static constexpr std::array kRows{
            &World::waitVertex,   // 0a
            &World::waitReserved, // 0b
            &World::waitAnimal,   // 0c
            &World::waitDoorway,  // 0d
            &World::checkPushing, // 1
            &World::tryPush,      // 2
            &World::tryExchange,  // 3
            &World::checkPushed,  // 4: always decides for a pushed walker
            &World::tryDodge,     // 5
            &World::tryAvoid,     // 6
            &World::trySideStep,  // 7
            &World::markWaiting,  // 8: always decides
        };
        const TilePos target = neighbour(unit.tile, direction);
        const std::uint32_t occupant = m_occupancy.occupantAt(target);
        const EntityId<Unit> opponentId = occupant == 0 ? EntityId<Unit>{} : m_units.idAt(occupant - 1);
        Unit* opponent = opponentId.empty() ? nullptr : m_units.get(opponentId);
        WalkAction* opponentWalk = opponent != nullptr ? std::get_if<WalkAction>(&opponent->action) : nullptr;
        InteractionContext context{
            .id = id,
            .unit = unit,
            .walk = walk,
            .direction = direction,
            .target = target,
            .opponentId = opponentId,
            .opponent = opponent,
            .opponentWalk = opponentWalk,
            .highest = decidingCount(walk, opponentWalk),
            .random = random,
            .combat = combat,
        };
        for (const auto row : kRows) {
            if ((this->*row)(context) == InteractionResult::Wait) {
                return;
            }
        }
    }

    // 0a, without counting: a diagonal step waits while its vertex is in use, also along its own diagonal
    // by a unit still stepping off this tile (KaM Remake HasVertexUnit).
    World::InteractionResult World::waitVertex(InteractionContext& context) {
        if (!isDiagonal(context.direction)) {
            return InteractionResult::Pass;
        }
        const bool inUse = !m_vertexOccupancy.canCross(context.unit.tile, context.target) ||
                           (context.opponent != nullptr && context.opponent->tile == context.unit.tile);
        return inUse ? InteractionResult::Wait : InteractionResult::Pass;
    }

    // 0b, without counting: the tile is reserved by a unit not on it yet, by KaM Remake's rounded position
    // (Unit::logicalTile). KaM Remake looks for the opponent by that position in the 3x3 around the tile, so
    // a unit still stepping off the tile (before half its step) is the opponent then, and counts. With no
    // unit at all only the vertex blocks, and 0a waits then.
    World::InteractionResult World::waitReserved(InteractionContext& context) {
        if (context.opponent == nullptr) {
            return InteractionResult::Wait;
        }
        if (context.opponent->logicalTile() == context.target) {
            return InteractionResult::Pass;
        }
        // The unit leaving the tile holds its next tile, one of the target's neighbours, until it arrives.
        for (std::int32_t index = 0; index < kDirectionCount; ++index) {
            const TilePos around = neighbour(context.target, static_cast<Direction>(index));
            if (!m_occupancy.contains(around) || m_occupancy.isFree(around)) {
                continue;
            }
            const EntityId<Unit> leavingId = m_units.idAt(m_occupancy.occupantAt(around) - 1);
            Unit* leaving = m_units.get(leavingId);
            if (leaving != nullptr && leaving->tile == context.target &&
                leaving->logicalTile() == context.target) {
                context.opponentId = leavingId;
                context.opponent = leaving;
                context.opponentWalk = std::get_if<WalkAction>(&leaving->action);
                context.highest = decidingCount(context.walk, context.opponentWalk);
                return InteractionResult::Pass;
            }
        }
        return InteractionResult::Wait;
    }

    // 0c, without counting: animals are neither pushed nor exchanged with, so a person waits until the
    // animal moves on (movement review I2).
    World::InteractionResult World::waitAnimal(InteractionContext& context) {
        return context.opponent->owner == kNatureOwner ? InteractionResult::Wait : InteractionResult::Pass;
    }

    // 0d, without counting: KaM Remake waits for a unit going in or out of a house. No such action exists
    // before the houses' entrance ADR, which fills this row.
    World::InteractionResult World::waitDoorway(InteractionContext& /*context*/) {
        return InteractionResult::Pass;
    }

    // 1: a pusher waits, uncounted, while the unit it pushed walks aside. Anyone else on the tile (the
    // pushed unit is gone, or done) starts the count again from 0, as Trying. `highest` stays as computed
    // before the rows, as in KaM Remake, so a new idle blocker on the tile is pushed in this very tick.
    World::InteractionResult World::checkPushing(InteractionContext& context) {
        WalkAction& walk = context.walk;
        if (walk.status != InteractionStatus::Pushing) {
            return InteractionResult::Pass;
        }
        if (context.opponentWalk != nullptr && context.opponentWalk->status == InteractionStatus::Pushed) {
            return InteractionResult::Wait;
        }
        walk.interactionCount = 0;
        walk.status = InteractionStatus::Trying;
        return InteractionResult::Pass;
    }

    // 2: an idle blocker is sent aside (getOutOfTheWay), and the walker waits for it as Pushing. KaM Remake
    // always makes the push: with nowhere to send the blocker its walk ends where it began, so the walker
    // waits as Pushing, uncounted, and the blocker keeps standing, unjammed.
    World::InteractionResult World::tryPush(InteractionContext& context) {
        Unit& opponent = *context.opponent;
        if (context.highest < m_unitDefinitions.interaction.push || !isPushable(opponent)) {
            return InteractionResult::Pass;
        }
        if (enemyBlocksPush(context.unit, context.opponentId, opponent, context.combat)) {
            // The opponent's fight may have replaced its walk, which the later rows must not read.
            context.opponentWalk = std::get_if<WalkAction>(&opponent.action);
            context.highest = decidingCount(context.walk, context.opponentWalk);
            return InteractionResult::Pass;
        }
        if (tradeTargetsWithStanding(m_groups, context.id, context.unit, context.walk, context.opponentId,
                                     opponent)) {
            return InteractionResult::Wait;
        }
        const data::GroupRules& rules = m_unitDefinitions.group;
        if (rules.shieldLeader && shieldedLeader(m_groups, m_units, opponent, context.unit)) {
            if (context.highest < rules.leaderSwapAfter) {
                return InteractionResult::Pass;
            }
            // Blocked long enough: a short swap through the leader, or a member sent to the closest tile
            // that turned out to be the leader's ends its walk where it is (done, as inexact).
            if (swapWithLeader(m_groups, m_passability, passabilityOf(opponent.type), context.unit,
                               context.walk, context.direction, opponent)) {
                return InteractionResult::Wait;
            }
            const auto* order = std::get_if<MemberOrderTask>(&context.unit.task);
            if (order != nullptr && !order->exact &&
                walkGoal(context.unit, context.walk).target == opponent.tile) {
                context.walk.status = InteractionStatus::None;
                context.walk.routeIndex = static_cast<std::uint16_t>(context.walk.route.size());
                return InteractionResult::Wait;
            }
            return InteractionResult::Pass;
        }
        const bool pusherWasPushed = context.walk.status == InteractionStatus::Pushed;
        OutOfTheWay aside = getOutOfTheWay(opponent, context.unit.tile, pusherWasPushed, context.random);
        // S22: the dig never waits for a bystander, but on a site's Fenced tile it may have only footprint
        // tiles around, which getOutOfTheWay refuses; it then steps by the walk-out filter.
        if (aside.tile == opponent.tile &&
            m_terrain.lockAt(opponent.tile.x, opponent.tile.y) == TileLock::Fenced) {
            if (const std::optional<TilePos> exit =
                    siteExitTile(context.opponentId, opponent, WorkSalt::Push)) {
                aside.tile = *exit;
            }
        }
        if (aside.tile == opponent.tile) {
            context.walk.status = InteractionStatus::Pushing;
            return InteractionResult::Wait;
        }
        // Before the walk's own +perPush, as in KaM Remake (terrain-pace.md §3).
        if (aside.badExchange) {
            addJam(opponent.tile, m_unitDefinitions.outOfTheWay.badExchangeJam);
        }
        opponent.action = walkAside(opponent, aside.tile);
        context.walk.status = InteractionStatus::Pushing;
        return InteractionResult::Wait;
    }

    // 3: walkers meeting head-on agree to swap tiles; one Waiting long first gets the walker's tile put into
    // its route (forced exchange). The opponent stands on its node (tile == next, KaM Remake fDoesWalking,
    // movement review I8) and can step onto the walker's tile. updateExchange starts both steps in the
    // next tick (T8). Animals never exchange, so both units of a pair are updated in one phase.
    World::InteractionResult World::tryExchange(InteractionContext& context) {
        const Unit& unit = context.unit;
        const Unit& opponent = *context.opponent;
        WalkAction* theirs = context.opponentWalk;
        if (context.highest < m_unitDefinitions.interaction.exchange ||
            (context.walk.flags & WalkAction::kDestBlocked) != 0 || theirs == nullptr ||
            (theirs->flags & WalkAction::kDoExchange) != 0 || opponent.isStepping() ||
            unit.owner == kNatureOwner || theirs->routeIndex >= theirs->route.size() ||
            !m_passability.passable(unit.tile.x, unit.tile.y, passabilityOf(opponent.type)) ||
            fightBlocksExchange(unit, opponent)) {
            return InteractionResult::Pass;
        }
        const bool headOn =
            neighbour(opponent.tile, static_cast<Direction>(theirs->route[theirs->routeIndex])) == unit.tile;
        if (!headOn && (theirs->status != InteractionStatus::Waiting ||
                        !routeThrough(m_passability, opponent, *theirs, unit.tile))) {
            return InteractionResult::Pass;
        }
        context.walk.flags = static_cast<std::uint8_t>(context.walk.flags | WalkAction::kDoExchange);
        theirs->flags = static_cast<std::uint8_t>(theirs->flags | WalkAction::kDoExchange);
        return InteractionResult::Wait;
    }

    // 4: a pushed walker only waits, and counts; at `pushed` it picks another tile, away from nobody, and
    // starts a new pushed walk there. With no tile to pick, KaM Remake ends its walk: it is done at the
    // start of its next update (updateWalk).
    World::InteractionResult World::checkPushed(InteractionContext& context) {
        WalkAction& walk = context.walk;
        if (walk.status != InteractionStatus::Pushed) {
            return InteractionResult::Pass;
        }
        if (walk.interactionCount >= m_unitDefinitions.interaction.pushed) {
            const OutOfTheWay aside = getOutOfTheWay(context.unit, std::nullopt, false, context.random);
            if (aside.tile != context.unit.tile) {
                walk = walkAside(context.unit, aside.tile);
            } else {
                walk.status = InteractionStatus::None;
                walk.routeIndex = static_cast<std::uint16_t>(walk.route.size());
            }
            return InteractionResult::Wait;
        }
        if (walk.interactionCount < std::numeric_limits<std::uint32_t>::max()) {
            ++walk.interactionCount;
        }
        return InteractionResult::Wait;
    }

    // 5: a walker on a tile beside the step, 45 degrees to the left and then to the right, that stands on
    // its node and steps next onto the walker's tile, swaps with it: the walker's route goes to that tile
    // instead (changeStepTo), and updateExchange starts both steps in the next tick. KaM Remake checks no
    // vertex here for a diagonal swap; updateExchange waits for it.
    World::InteractionResult World::tryDodge(InteractionContext& context) {
        Unit& unit = context.unit;
        if (!checkFreq(context.highest, m_unitDefinitions.interaction.dodge) || unit.owner == kNatureOwner) {
            return InteractionResult::Pass;
        }
        const Passability passability = passabilityOf(unit.type);
        for (const std::int32_t turn : {kDirectionCount - 1, 1}) {
            const auto side = static_cast<Direction>((static_cast<std::int32_t>(context.direction) + turn) %
                                                     kDirectionCount);
            const TilePos tile = neighbour(unit.tile, side);
            if (!m_terrain.containsTile(tile.x, tile.y) ||
                !(m_passability.passable(tile.x, tile.y, passability) || digWalkable(unit, tile)) ||
                (isDiagonal(side) && !m_passability.canStepDiagonal(unit.tile, tile)) ||
                m_occupancy.isFree(tile)) {
                continue;
            }
            const EntityId<Unit> otherId = m_units.idAt(m_occupancy.occupantAt(tile) - 1);
            Unit* other = m_units.get(otherId);
            WalkAction* theirs = other != nullptr ? std::get_if<WalkAction>(&other->action) : nullptr;
            if (theirs == nullptr || other->tile != tile || other->isStepping() ||
                other->owner == kNatureOwner || (theirs->flags & WalkAction::kDoExchange) != 0 ||
                theirs->routeIndex >= theirs->route.size() ||
                neighbour(tile, static_cast<Direction>(theirs->route[theirs->routeIndex])) != unit.tile ||
                !m_passability.passable(unit.tile.x, unit.tile.y, passabilityOf(other->type)) ||
                !changeStepTo(unit, context.walk, tile)) {
                continue;
            }
            context.walk.flags = static_cast<std::uint8_t>(context.walk.flags | WalkAction::kDoExchange);
            theirs->flags = static_cast<std::uint8_t>(theirs->flags | WalkAction::kDoExchange);
            markTrying(context.walk);
            return InteractionResult::Wait;
        }
        return InteractionResult::Pass;
    }

    // 6: a busy blocker (Unit::isBusy) will not move, so at the walker's own count 10, then every 50, it
    // plans a new route from its tile that avoids busy units' tiles by cost. A busy blocker on the goal, or a
    // new route still starting on a busy unit's tile, blocks the goal: the walker waits at lowest priority,
    // and re-plans at these counts whatever blocks it until a route is free. A new route replaces the old
    // one with the interaction state from scratch, and the walker steps in the next tick.
    RouteGoal World::routeGoalOf(const Unit& unit, const WalkAction& walk) const {
        if (!walk.house.empty()) {
            if (const std::optional<RouteGoal> goal = houseGoal(walk.house, walk.distance100)) {
                return *goal;
            }
        }
        return walkGoal(unit, walk);
    }

    World::InteractionResult World::tryAvoid(InteractionContext& context) {
        WalkAction& walk = context.walk;
        const Unit& unit = context.unit;
        if (!checkFreq(walk.interactionCount, m_unitDefinitions.interaction.avoid)) {
            return InteractionResult::Pass;
        }
        const bool busy = context.opponent->isBusy();
        const RouteGoal goal = routeGoalOf(unit, walk);
        // KaM Remake still goes around a busy unit on its goal when the goal is a house's; a house goal's
        // target is a house cell, which no unit stands on.
        if (busy && context.opponent->tile == goal.target) {
            blockGoal(walk);
            return InteractionResult::Pass;
        }
        if (!busy && (walk.flags & WalkAction::kDestBlocked) == 0) {
            return InteractionResult::Pass;
        }
        std::optional<std::vector<std::uint8_t>> route = planRoute(unit, unit.tile, goal, true, walk.mode);
        if (!route) {
            return InteractionResult::Pass;
        }
        if (!route->empty()) {
            const std::uint32_t occupant =
                m_occupancy.occupantAt(neighbour(unit.tile, static_cast<Direction>(route->front())));
            const Unit* holder = occupant == 0 ? nullptr : m_units.get(m_units.idAt(occupant - 1));
            if (holder != nullptr && holder->isBusy()) {
                blockGoal(walk);
                return InteractionResult::Pass;
            }
        }
        // KaM Remake SetInitValues; the goal and a pending new goal stay.
        walk.route = std::move(*route);
        walk.routeIndex = 0;
        walk.interactionCount = 0;
        walk.status = InteractionStatus::None;
        walk.flags =
            static_cast<std::uint8_t>(walk.flags & ~(WalkAction::kDestBlocked | WalkAction::kDoExchange));
        walk.lastSideStep = WalkAction::kNoSideStep;
        return InteractionResult::Wait;
    }

    // 7: the walker steps aside to a random free tile next to its own and straight beside the blocker,
    // then on to the blocked node: preferably one next to the node after it, so the route skips the
    // blocked node. Within 2 nodes of the last side step only those count. Not when the blocker stands on
    // the walk's end, where stepping aside gains nothing.
    World::InteractionResult World::trySideStep(InteractionContext& context) {
        WalkAction& walk = context.walk;
        if (!checkFreq(walk.interactionCount, m_unitDefinitions.interaction.sideStep) ||
            (walk.flags & WalkAction::kDoExchange) != 0 ||
            !sideStep(context.unit, walk, context.target, context.random)) {
            return InteractionResult::Pass;
        }
        markTrying(walk);
        return InteractionResult::Wait;
    }

    bool World::sideStep(Unit& unit, WalkAction& walk, TilePos blocked, core::RandomStream& random) const {
        const std::size_t index = walk.routeIndex;
        std::optional<TilePos> afterNext;
        if (index + 1 < walk.route.size()) {
            afterNext = neighbour(blocked, static_cast<Direction>(walk.route[index + 1]));
        }
        if (blocked == walkGoal(unit, walk).target) {
            return false;
        }
        const Passability passability = passabilityOf(unit.type);
        std::array<TilePos, kDirectionCount> all{};
        std::array<TilePos, kDirectionCount> best{};
        std::int32_t allCount = 0;
        std::int32_t bestCount = 0;
        for (const Direction direction : kAsideOrder) {
            const TilePos tile = neighbour(unit.tile, direction);
            const bool besideBlocker = std::abs(tile.x - blocked.x) + std::abs(tile.y - blocked.y) == 1;
            if (!besideBlocker || !m_terrain.containsTile(tile.x, tile.y) ||
                m_terrain.lockAt(tile.x, tile.y) != TileLock::None ||
                !m_passability.passable(tile.x, tile.y, passability) ||
                (isDiagonal(direction) && !m_passability.canStepDiagonal(unit.tile, tile)) ||
                !m_occupancy.isFree(tile)) {
                continue;
            }
            all[static_cast<std::size_t>(allCount++)] = tile;
            if (afterNext && (tile == *afterNext || areNeighbours(tile, *afterNext))) {
                best[static_cast<std::size_t>(bestCount++)] = tile;
            }
        }
        const bool onlyBest = static_cast<std::int32_t>(walk.routeIndex) - walk.lastSideStep < 2;
        const bool fromBest = bestCount > 0;
        const std::int32_t count = fromBest ? bestCount : (onlyBest ? 0 : allCount);
        if (count == 0) {
            return false;
        }
        const TilePos tile = (fromBest ? best : all)[static_cast<std::size_t>(random.below(count))];
        // Set first: changeStepTo corrects it when it skips a node.
        const std::int32_t previousSideStep = walk.lastSideStep;
        walk.lastSideStep = walk.routeIndex;
        if (!changeStepTo(unit, walk, tile)) {
            walk.lastSideStep = previousSideStep;
            return false;
        }
        return true;
    }

    World::ObstacleCheck World::checkForObstacle(Unit& unit, WalkAction& walk, core::RandomStream& random) {
        // KaM Remake also ends a worker's walk whose next tile is nearer an enemy tower in range; no tower
        // shoots before the fight ADR.
        const auto direction = static_cast<Direction>(walk.route[walk.routeIndex]);
        const TilePos next = neighbour(unit.tile, direction);
        if (!m_terrain.containsTile(next.x, next.y) ||
            ((m_passability.passable(next.x, next.y, passabilityOf(unit.type)) || digWalkable(unit, next)) &&
             (!isDiagonal(direction) || m_passability.canStepDiagonal(unit.tile, next)))) {
            return ObstacleCheck::Clear;
        }
        // A real obstacle tries the side step at once, whatever the count (the Remake passes the
        // threshold as the count).
        if (sideStep(unit, walk, next, random)) {
            return ObstacleCheck::Clear;
        }
        std::optional<std::vector<std::uint8_t>> route =
            planRoute(unit, unit.tile, routeGoalOf(unit, walk), false, walk.mode);
        if (!route) {
            return ObstacleCheck::NoRoute;
        }
        // The Remake's SetActionWalk to the same goal: a fresh walk, its interaction state from scratch.
        walk = WalkAction{.route = std::move(*route),
                          .routeIndex = 0,
                          .target = walk.target,
                          .distance100 = walk.distance100,
                          .mode = walk.mode};
        return ObstacleCheck::ReRouted;
    }

    void World::smoothDiagSideStep(const Unit& unit, WalkAction& walk) const {
        const std::size_t index = walk.routeIndex;
        if (index + 1 >= walk.route.size()) {
            return;
        }
        const TilePos next = neighbour(unit.tile, static_cast<Direction>(walk.route[index]));
        const TilePos afterNext = neighbour(next, static_cast<Direction>(walk.route[index + 1]));
        TilePos between;
        if (afterNext.x == unit.tile.x && std::abs(afterNext.y - unit.tile.y) == 2 && next.x != unit.tile.x) {
            between = {unit.tile.x, next.y};
        } else if (afterNext.y == unit.tile.y && std::abs(afterNext.x - unit.tile.x) == 2 &&
                   next.y != unit.tile.y) {
            between = {next.x, unit.tile.y};
        } else {
            return;
        }
        // KaM Remake checks neither the diagonals nor the tile locks here: both steps are straight.
        if (!m_terrain.containsTile(between.x, between.y) ||
            !m_passability.passable(between.x, between.y, passabilityOf(unit.type)) ||
            !m_occupancy.isFree(between)) {
            return;
        }
        const auto straight = static_cast<std::uint8_t>(*directionBetween(unit.tile, between));
        walk.route[index] = straight;
        walk.route[index + 1] = straight;
    }

    // 8: no solution this tick, and every such tick counts. The walker reports Trying, or Waiting once
    // blocked long or with its goal blocked, so others may force an exchange with it.
    World::InteractionResult World::markWaiting(InteractionContext& context) {
        WalkAction& walk = context.walk;
        const bool destBlocked = (walk.flags & WalkAction::kDestBlocked) != 0;
        if (!destBlocked) {
            walk.status = InteractionStatus::Trying;
        }
        if (walk.interactionCount >= m_unitDefinitions.interaction.waiting || destBlocked) {
            walk.status = InteractionStatus::Waiting;
        }
        // Saturates: a walker with its goal blocked waits without limit.
        if (walk.interactionCount < std::numeric_limits<std::uint32_t>::max()) {
            ++walk.interactionCount;
        }
        return InteractionResult::Wait;
    }

    // The lower slot of an agreed pair starts both steps in its first update after the agreement. Whichever
    // unit agreed, that is the next tick, since a higher slot agrees only after the lower one's update (T8:
    // the flag in tick t, the swap in t+1). Both wait for it without counting, and while a step along the
    // other diagonal crosses their vertex (unit-walk.md Q2). Both steps start at once, so the occupancy
    // grid swaps the two tiles in one go.
    bool World::updateExchange(EntityId<Unit> id, Unit& unit, WalkAction& walk, Direction direction,
                               std::uint16_t ticks) {
        const TilePos target = neighbour(unit.tile, direction);
        const std::uint32_t occupant = m_occupancy.occupantAt(target);
        const EntityId<Unit> partnerId = occupant == 0 ? EntityId<Unit>{} : m_units.idAt(occupant - 1);
        Unit* partner = partnerId.empty() ? nullptr : m_units.get(partnerId);
        WalkAction* theirs = partner != nullptr ? std::get_if<WalkAction>(&partner->action) : nullptr;
        const Direction back = opposite(direction);
        if (theirs == nullptr || (theirs->flags & WalkAction::kDoExchange) == 0 || partner->isStepping() ||
            theirs->routeIndex >= theirs->route.size() ||
            theirs->route[theirs->routeIndex] != static_cast<std::uint8_t>(back)) {
            walk.flags = static_cast<std::uint8_t>(walk.flags & ~WalkAction::kDoExchange);
            return false;
        }
        const data::StepTicks partnerTicks = m_unitDefinitions.stepTicksOf(partner->type);
        const std::uint16_t partnerTotal =
            isDiagonal(direction) ? partnerTicks.diagonal : partnerTicks.straight;
        if (partnerTotal == 0) {
            walk.flags = static_cast<std::uint8_t>(walk.flags & ~WalkAction::kDoExchange);
            return false;
        }
        if (id.slot > partnerId.slot ||
            (isDiagonal(direction) && !m_vertexOccupancy.canCross(unit.tile, target))) {
            return true;
        }
        beginExchange(id, unit, walk, ticks, partnerId, *partner, *theirs, partnerTotal, direction);
        return true;
    }

    void World::beginExchange(EntityId<Unit> id, Unit& unit, WalkAction& walk, std::uint16_t ticks,
                              EntityId<Unit> partnerId, Unit& partner, WalkAction& theirs,
                              std::uint16_t partnerTicks, Direction direction) noexcept {
        const TilePos from = unit.tile;
        const TilePos target = neighbour(from, direction);
        // The partner's step 0 advances in its own update later in this tick.
        const auto begin = [](Unit& stepper, WalkAction& steps, Direction way, std::uint16_t total) {
            stepper.direction = way;
            stepper.next = neighbour(stepper.tile, way);
            stepper.step = 0;
            stepper.stepTotal = total;
            stepper.exchanging = true;
            steps.stepTaken();
            steps.status = InteractionStatus::None;
        };
        begin(unit, walk, direction, ticks);
        begin(partner, theirs, opposite(direction), partnerTicks);
        m_occupancy.place(target, id.slot);
        m_occupancy.place(from, partnerId.slot);
        if (isDiagonal(direction)) {
            m_vertexOccupancy.enter(from, target);
            m_vertexOccupancy.enter(target, from);
        }
    }

    // combat.md E4: a fighter does not swap tiles. Its FightAction is no walk, so tryExchange passes on it
    // before asking; the rule stays here, where the design keeps it, should a fight ever walk.
    bool World::fightBlocksExchange(const Unit& /*unit*/, const Unit& opponent) const noexcept {
        return std::holds_alternative<FightAction>(opponent.action);
    }

    bool World::enemyBlocksPush(const Unit& unit, EntityId<Unit> opponentId, Unit& opponent,
                                core::RandomStream& combat) {
        return isEnemy(*this, unit.owner, opponent.owner) && checkForEnemy(opponentId, opponent, combat);
    }

    World::OutOfTheWay World::getOutOfTheWay(const Unit& unit, std::optional<TilePos> pusher,
                                             bool pusherWasPushed, core::RandomStream& random) const {
        const data::OutOfTheWayRules& rules = m_unitDefinitions.outOfTheWay;
        const Passability passability = passabilityOf(unit.type);
        OutOfTheWay best{.tile = unit.tile, .badExchange = false};
        std::int64_t bestWeight = std::numeric_limits<std::int64_t>::min();
        const bool shield = m_unitDefinitions.group.shieldLeader;
        for (const Direction direction : kAsideOrder) {
            const TilePos tile = neighbour(unit.tile, direction);
            if (!m_terrain.containsTile(tile.x, tile.y) ||
                m_terrain.lockAt(tile.x, tile.y) != TileLock::None ||
                !m_passability.passable(tile.x, tile.y, passability) ||
                (isDiagonal(direction) && !m_passability.canStepDiagonal(unit.tile, tile))) {
                continue;
            }
            const bool vacant = m_occupancy.isFree(tile);
            const bool isPusher = pusher == tile;
            const Unit* occupant =
                vacant ? nullptr : m_units.get(m_units.idAt(m_occupancy.occupantAt(tile) - 1));
            const bool pushable =
                isPusher ? !pusherWasPushed
                         : occupant != nullptr && occupant->tile == tile && isPushable(*occupant) &&
                               !(shield && shieldedLeader(m_groups, m_units, *occupant, unit));
            const std::int64_t weight =
                std::int64_t{vacant ? rules.free : 0} + (pushable ? rules.pushable : 0) -
                std::int64_t{rules.jam} * jamAt(tile) + (rules.random > 0 ? random.below(rules.random) : 0);
            if (weight > bestWeight) {
                bestWeight = weight;
                best = {.tile = tile, .badExchange = isPusher && pusherWasPushed};
            }
        }
        return best;
    }

    std::optional<TilePos> World::siteExitTile(EntityId<Unit> id, const Unit& unit, WorkSalt salt) const {
        constexpr std::int32_t kFree = 4000;
        constexpr std::int32_t kPushable = 100;
        constexpr std::int32_t kRandom = 200;
        core::RandomStream random(core::RngKey{.seed = m_seed,
                                               .domain = static_cast<std::uint16_t>(RngDomain::Work),
                                               .salt = static_cast<std::uint16_t>(salt),
                                               .subject = id.slot,
                                               .nonce = m_tick});
        const Passability passability = passabilityOf(unit.type);
        std::optional<TilePos> best;
        std::int32_t bestScore = -1;
        for (const Direction direction : kAsideOrder) {
            const TilePos tile = neighbour(unit.tile, direction);
            if (!m_terrain.containsTile(tile.x, tile.y) ||
                (m_terrain.lockAt(tile.x, tile.y) != TileLock::None &&
                 m_terrain.lockAt(tile.x, tile.y) != TileLock::Fenced) ||
                !m_passability.passable(tile.x, tile.y, passability) ||
                (isDiagonal(direction) && !m_passability.canStepDiagonal(unit.tile, tile))) {
                continue;
            }
            const bool vacant = m_occupancy.isFree(tile);
            const Unit* occupant =
                vacant ? nullptr : m_units.get(m_units.idAt(m_occupancy.occupantAt(tile) - 1));
            const bool pushable = occupant != nullptr && occupant->tile == tile && isPushable(*occupant);
            const std::int32_t score =
                (vacant ? kFree : 0) + (pushable ? kPushable : 0) + random.below(kRandom);
            if (score > bestScore) {
                bestScore = score;
                best = tile;
            }
        }
        return best;
    }

    void World::pushOffDugTile(TilePos tile, EntityId<Unit> builder) {
        const std::uint32_t occupant = m_occupancy.occupantAt(tile);
        if (occupant == 0 || occupant == builder.slot + 1) {
            return;
        }
        const EntityId<Unit> id = m_units.idAt(occupant - 1);
        Unit& unit = *m_units.get(id);
        if (unit.tile != tile || !isPushable(unit)) {
            return;
        }
        if (const std::optional<TilePos> aside = siteExitTile(id, unit, WorkSalt::Push)) {
            unit.action = walkAside(unit, *aside);
        }
    }

    std::uint8_t World::jamAt(TilePos tile) const noexcept {
        return m_terrain.containsTile(tile.x, tile.y)
                   ? m_jam.valueAt(m_terrain.tileIndex(tile.x, tile.y), m_tick, m_unitDefinitions.jam)
                   : std::uint8_t{0};
    }

    void World::addJam(TilePos tile, std::uint32_t amount) noexcept {
        m_jam.add(m_terrain.tileIndex(tile.x, tile.y), m_tick, amount, m_unitDefinitions.jam);
    }

    // KaM Remake's pushed walk goes to `tile` at distance 0; the step is direct, so its route is the one
    // step. JamMeter counts it on the tile left and the tile taken.
    WalkAction World::walkAside(const Unit& unit, TilePos tile) {
        addJam(tile, m_unitDefinitions.jam.perPush);
        addJam(unit.tile, m_unitDefinitions.jam.perPush);
        return WalkAction{.route = {static_cast<std::uint8_t>(*directionBetween(unit.tile, tile))},
                          .routeIndex = 0,
                          .target = tile,
                          .distance100 = 0,
                          .interactionCount = 0,
                          .status = InteractionStatus::Pushed,
                          .flags = 0};
    }

}
