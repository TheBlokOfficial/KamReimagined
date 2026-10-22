#include <kr/core/random.hpp>
#include <kr/sim/rng_domain.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <variant>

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
        std::uint16_t highest;
        // The one UnitMove stream of the walker's update (movement review §5.4).
        core::RandomStream random;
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
        [[nodiscard]] std::uint16_t decidingCount(const WalkAction& walk,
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

    }

    void World::interact(EntityId<Unit> id, Unit& unit, WalkAction& walk, Direction direction) {
        // Movement review §5.1. W9 puts tryDodge, tryAvoid and trySideStep (rows 5-7) before markWaiting.
        static constexpr std::array kRows{
            &World::waitVertex,   // 0a
            &World::waitReserved, // 0b
            &World::waitAnimal,   // 0c
            &World::waitDoorway,  // 0d
            &World::checkPushing, // 1
            &World::tryPush,      // 2
            &World::tryExchange,  // 3
            &World::checkPushed,  // 4: always decides for a pushed walker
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
            .random =
                core::RandomStream(core::RngKey{.seed = m_seed,
                                                .domain = static_cast<std::uint16_t>(RngDomain::UnitMove),
                                                .salt = 0,
                                                .subject = id.slot,
                                                .nonce = m_tick}),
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
        if (context.highest < m_unitDefinitions.interaction.push || !isPushable(opponent) ||
            enemyBlocksPush(opponent)) {
            return InteractionResult::Pass;
        }
        const bool pusherWasPushed = context.walk.status == InteractionStatus::Pushed;
        const OutOfTheWay aside =
            getOutOfTheWay(opponent, context.unit.tile, pusherWasPushed, context.random);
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
        if (walk.interactionCount < std::numeric_limits<std::uint16_t>::max()) {
            ++walk.interactionCount;
        }
        return InteractionResult::Wait;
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
        if (walk.interactionCount < std::numeric_limits<std::uint16_t>::max()) {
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
        const TilePos from = unit.tile;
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
        begin(*partner, *theirs, back, partnerTotal);
        m_occupancy.place(target, id.slot);
        m_occupancy.place(from, partnerId.slot);
        if (isDiagonal(direction)) {
            m_vertexOccupancy.enter(from, target);
            m_vertexOccupancy.enter(target, from);
        }
        return true;
    }

    bool World::fightBlocksExchange(const Unit& /*unit*/, const Unit& /*opponent*/) const noexcept {
        return false;
    }

    bool World::enemyBlocksPush(const Unit& /*opponent*/) const noexcept {
        return false;
    }

    World::OutOfTheWay World::getOutOfTheWay(const Unit& unit, std::optional<TilePos> pusher,
                                             bool pusherWasPushed, core::RandomStream& random) const {
        const data::OutOfTheWayRules& rules = m_unitDefinitions.outOfTheWay;
        const Passability passability = passabilityOf(unit.type);
        OutOfTheWay best{.tile = unit.tile, .badExchange = false};
        std::int64_t bestWeight = std::numeric_limits<std::int64_t>::min();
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
                         : occupant != nullptr && occupant->tile == tile && isPushable(*occupant);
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
