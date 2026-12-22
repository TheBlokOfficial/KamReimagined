#include <kr/core/random.hpp>
#include <kr/sim/combat_detect.hpp>
#include <kr/sim/combat_policy.hpp>
#include <kr/sim/group_combat.hpp>
#include <kr/sim/placement.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <utility>
#include <variant>
#include <vector>

// The unit phase of World::tick(): steps between tiles and the actions that drive them (ADR-0009 pkt 1, 2,
// 4).

namespace kr::sim {

    namespace {

        // KaM Remake's CanBeInterrupted for a walk: on a node, not pushed and without an agreed exchange.
        // Any other action by canInterruptAction with the member order's `forced`: a locked stay is not
        // interruptible, nor a locked fight, which also ends the victim's call back to its attacker (a
        // ranged fighter passes it, but never searches outside a stay); a steer is.
        [[nodiscard]] bool canBeInterrupted(const World& world, const Unit& unit) noexcept {
            const auto* walk = std::get_if<WalkAction>(&unit.action);
            if (walk == nullptr) {
                const auto* order = std::get_if<MemberOrderTask>(&unit.task);
                return canInterruptAction(world, unit, order != nullptr && order->forced);
            }
            return !unit.isStepping() && walk->status != InteractionStatus::Pushed &&
                   (walk->flags & WalkAction::kDoExchange) == 0;
        }

        // Remake's TKMUnitActionStay.MakeSound: the step is checked before the tick's increment, against the
        // loop's frame count in the unit's facing; a loop without frames is silent.
        void emitWorkerStepSounds(const UnitDefinitions& definitions, EntityId<Unit> id, const Unit& unit,
                                  data::UnitAction anim, std::vector<WorldEvent>& events) {
            const auto type = static_cast<std::size_t>(unit.type);
            if (type >= definitions.soundSteps.size() || definitions.soundSteps[type].empty() ||
                type >= definitions.combatTraits.size()) {
                return;
            }
            const auto facing = static_cast<data::UnitDirection>(unit.direction);
            const std::uint32_t frames = definitions.combatTraits[type].frames(anim, facing);
            if (frames == 0) {
                return;
            }
            const auto step = static_cast<std::uint8_t>(unit.animStep % frames);
            for (const data::WorkerSoundStep& entry : definitions.soundSteps[type]) {
                if (entry.matches(anim, step, facing)) {
                    events.emplace_back(WorkerStepSound{.unit = id,
                                                        .tile = unit.tile,
                                                        .type = unit.type,
                                                        .anim = anim,
                                                        .step = step,
                                                        .direction = unit.direction});
                }
            }
        }

    }

    bool World::walkUnit(EntityId<Unit> id, std::span<const Direction> route) {
        Unit* unit = m_units.get(id);
        if (unit == nullptr || !m_units.isAlive(id) || route.size() > WalkAction::kMaxRouteLength) {
            return false;
        }
        WalkAction walk;
        walk.route.reserve(route.size());
        for (const Direction direction : route) {
            if (static_cast<std::int32_t>(direction) >= kDirectionCount) {
                return false;
            }
            walk.route.push_back(static_cast<std::uint8_t>(direction));
        }
        releaseFightVertex(*unit);
        unit->action = std::move(walk);
        return true;
    }

    bool World::walkUnitTo(EntityId<Unit> id, RouteGoal goal, RouteMode mode) {
        return goal.house.count == 0 && startWalkTo(id, goal, {}, mode);
    }

    bool World::walkUnitTo(EntityId<Unit> id, EntityId<House> house, std::int32_t distance100,
                           RouteMode mode) {
        const std::optional<RouteGoal> goal = houseGoal(house, distance100);
        return goal && startWalkTo(id, *goal, house, mode);
    }

    bool World::roadConnected(TilePos a, TilePos b) const noexcept {
        if (!terrain().containsTile(a.x, a.y) || !terrain().containsTile(b.x, b.y)) {
            return false;
        }
        const AreaId area = m_terrainState.passability().walkConnectAt(a.x, a.y, Passability::WalkRoad);
        return area != kNoArea &&
               area == m_terrainState.passability().walkConnectAt(b.x, b.y, Passability::WalkRoad);
    }

    std::optional<RouteGoal> World::houseGoal(EntityId<House> id, std::int32_t distance100) const {
        const House* house = m_houses.get(id);
        if (house == nullptr) {
            return std::nullopt;
        }
        const TilePos position{house->x, house->y};
        return RouteGoal{.target = position,
                         .distance100 = distance100,
                         .house = houseCells(m_houseTypes.types[house->type].plan, position)};
    }

    bool World::startWalkTo(EntityId<Unit> id, const RouteGoal& goal, EntityId<House> house, RouteMode mode) {
        Unit* unit = m_units.get(id);
        if (unit == nullptr || !m_units.isAlive(id) || goal.distance100 < 0 ||
            goal.distance100 > WalkAction::kMaxDistance100 || !WalkAction::targetInBounds(goal.target)) {
            return false;
        }
        std::optional<std::vector<std::uint8_t>> route = planRoute(*unit, unit->next, goal, false, mode);
        if (!route) {
            return false;
        }
        releaseFightVertex(*unit);
        unit->action = WalkAction{.route = std::move(*route),
                                  .routeIndex = 0,
                                  .target = goal.target,
                                  .distance100 = goal.distance100,
                                  .house = house,
                                  .mode = mode};
        return true;
    }

    std::optional<std::vector<std::uint8_t>> World::planRoute(const Unit& unit, TilePos from, RouteGoal goal,
                                                              bool avoidLocked, RouteMode mode) {
        std::vector<std::uint8_t> codes;
        if (walkGoalReached(from, goal)) {
            return codes;
        }
        const PathView view = pathView();
        RouteQuery query{
            .from = from, .goal = goal, .passability = passabilityOf(unit.type), .avoidLocked = avoidLocked};
        std::optional<TileMask> dug = digWalkMask(unit);
        // A unit left on a tile it cannot walk (a Digged tile after its task ended, S22 with no way off) has
        // no WalkConnect area there; its own tile as extra walk lets the route start.
        if (!dug && terrain().containsTile(from.x, from.y) &&
            !m_terrainState.passability().passable(from.x, from.y, query.passability)) {
            dug = TileMask{.origin = from, .width = 1, .height = 1, .tiles = {1}};
        }
        query.extraWalk = dug ? &*dug : nullptr;
        // R3: a target off any road network takes the whole route on foot.
        const AreaId roadArea = terrain().containsTile(goal.target.x, goal.target.y)
                                    ? m_terrainState.passability().walkConnectAt(goal.target.x, goal.target.y,
                                                                                 Passability::WalkRoad)
                                    : kNoArea;
        if (mode != RouteMode::Free && roadArea != kNoArea) {
            // R5: going around a busy unit may leave the road, at a cost (KaM Remake Route_MakeAvoid).
            query.passability = avoidLocked ? Passability::Walk : Passability::WalkRoad;
            query.offRoadCosts = avoidLocked;
            if (mode == RouteMode::RoadLeadIn && !avoidLocked &&
                m_terrainState.passability().walkConnectAt(from.x, from.y, Passability::WalkRoad) !=
                    roadArea) {
                RouteQuery leadIn = query;
                leadIn.passability = Passability::Walk;
                leadIn.toRoadArea = roadArea;
                const std::optional<Route> lead = m_pathfinder.findRoute(view, leadIn);
                if (!lead) {
                    return std::nullopt;
                }
                for (const Direction direction : lead->steps) {
                    codes.push_back(static_cast<std::uint8_t>(direction));
                    query.from = neighbour(query.from, direction);
                }
            }
        }
        const std::optional<Route> route = m_pathfinder.findRoute(view, query);
        if (!route || codes.size() + route->steps.size() > WalkAction::kMaxRouteLength) {
            return std::nullopt;
        }
        codes.reserve(codes.size() + route->steps.size());
        for (const Direction direction : route->steps) {
            codes.push_back(static_cast<std::uint8_t>(direction));
        }
        return codes;
    }

    PathView World::pathView() const noexcept {
        return PathView{.passability = m_terrainState.passability(),
                        .occupancy = m_occupancy,
                        .units = m_units,
                        .costs = m_unitDefinitions.pathCost};
    }

    std::optional<std::int32_t> World::routeLength100(TilePos from, TilePos to, RouteMode mode) {
        RouteQuery query{.from = from,
                         .goal = RouteGoal{.target = to},
                         .passability = mode == RouteMode::Free ? Passability::Walk : Passability::WalkRoad};
        // A carrier left on a tile it cannot walk still has a way to its offer, as planRoute gives it.
        std::optional<TileMask> own;
        if (mode == RouteMode::Free && terrain().containsTile(from.x, from.y) &&
            !m_terrainState.passability().passable(from.x, from.y, Passability::Walk)) {
            own = TileMask{.origin = from, .width = 1, .height = 1, .tiles = {1}};
            query.extraWalk = &*own;
        }
        const std::optional<Route> route = m_pathfinder.findRoute(pathView(), query);
        if (!route) {
            return std::nullopt;
        }
        std::int32_t length = 0;
        for (const Direction direction : route->steps) {
            length += isDiagonal(direction) ? 141 : 100;
        }
        return length;
    }

    // KaM Remake CheckForNewDestination: the route to the new goal starts on this node, from scratch. The
    // interaction state stays, as in the Remake, which resets neither the count, the status nor the flags.
    bool World::takeNewGoal(const Unit& unit, WalkAction& walk) {
        const RouteGoal goal{.target = walk.newTarget, .distance100 = walk.newDistance100};
        walk.newTarget = {};
        walk.newDistance100 = WalkAction::kNoGoal;
        std::optional<std::vector<std::uint8_t>> route = planRoute(unit, unit.tile, goal, false, walk.mode);
        if (!route) {
            return false;
        }
        walk.route = std::move(*route);
        walk.routeIndex = 0;
        walk.target = goal.target;
        walk.distance100 = goal.distance100;
        walk.house = {};
        return true;
    }

    std::optional<TilePos> World::closestTile(EntityId<Unit> id, TilePos target) const {
        const Unit* unit = m_units.get(id);
        if (unit == nullptr || !m_units.isAlive(id)) {
            return std::nullopt;
        }
        const Passability passability = passabilityOf(unit->type);
        const AreaId area = standArea(unit->next, passability);
        const auto suits = [&](TilePos tile) {
            const std::uint32_t occupant = m_occupancy.occupantAt(tile);
            return m_terrainState.passability().passable(tile.x, tile.y, passability) &&
                   m_terrainState.passability().walkConnectAt(tile.x, tile.y, passability) == area &&
                   (occupant == 0 || occupant == id.slot + 1);
        };
        return findPlace(target, terrain().width(), terrain().height(), suits,
                         m_unitDefinitions.walk.closestTileDepth)
            .value_or(unit->next);
    }

    AreaId World::standArea(TilePos tile, Passability passability) const noexcept {
        const PassabilityCache& map = m_terrainState.passability();
        if (!terrain().containsTile(tile.x, tile.y) || terrain().lockAt(tile.x, tile.y) == TileLock::House) {
            return kNoArea;
        }
        if (map.passable(tile.x, tile.y, passability)) {
            return map.walkConnectAt(tile.x, tile.y, passability);
        }
        for (std::uint8_t d = 0; d < kDirectionCount; ++d) {
            const TilePos next = neighbour(tile, static_cast<Direction>(d));
            if (terrain().containsTile(next.x, next.y) && map.passable(next.x, next.y, passability) &&
                map.canStepDiagonal(tile, next)) {
                return map.walkConnectAt(next.x, next.y, passability);
            }
        }
        return kNoArea;
    }

    // data::UnitPassability and Passability list tpWalk, tpWolf, tpFish, tpCrab in the same order.
    Passability World::passabilityOf(UnitType type) const noexcept {
        return static_cast<Passability>(
            m_unitDefinitions.types.types[static_cast<std::size_t>(type)].passability);
    }

    // People by slot, then animals by slot, after the groups (ADR-0009 pkt 4).
    // Sequential with immediate reservation: a lower slot wins a tie for a free tile, whatever its hand.
    void World::updateUnits() {
        for (const bool animals : {false, true}) {
            m_units.forEachAlive([&](EntityId<Unit> id, Unit& unit) {
                if (isAnimal(unit) == animals) {
                    m_updating = id;
                    updateUnit(id, unit);
                }
            });
        }
        m_updating = {};
    }

    // Arrival, action, new step, move, task (ADR-0009 pkt 1). The action runs before the task, so a walk a
    // task creates in tick T starts moving in tick T+1, as in KaM Remake.
    void World::updateUnit(EntityId<Unit> id, Unit& unit) {
        if (std::holds_alternative<DieTask>(unit.task) && !updateDying(id, unit)) {
            return;
        }
        // A corpse lies where the death found it, part way along its step, as in KaM Remake, where the death
        // drops the walk and nothing moves the body again: no arrival, no vertex taken, no advance. A unit
        // dying after an exchange step still walks that step, which is its partner's too.
        const auto* die = std::get_if<DieTask>(&unit.task);
        const bool dying = die != nullptr && die->phase == DiePhase::Animating;
        if (!isAnimal(unit) && !isDeadOrDying(unit) && starve(id, unit)) {
            return;
        }
        // A VanishTask given by this update's action did its first phase on creation, like TKMTaskDie.Create;
        // its kill waits for the next tick.
        const bool vanishing = std::holds_alternative<VanishTask>(unit.task);
        // ADR-0011 pkt 2, 4: the phase check comes before the arrival, so a unit arriving now (still
        // stepping) is checked on its node only. A fighter is not interruptible, so it is not checked. A
        // fight found here or on the node replaces the action before it runs, so it starts in this update.
        core::RandomStream combat = combatRandom(id);
        if (enemyCheckDue(m_tick, id, m_unitDefinitions.combat.detect.enemyCheckEvery)) {
            checkForEnemy(id, unit, combat);
        }
        const bool arrived = !dying && unit.stepTotal > 0 && unit.step == unit.stepTotal;
        if (arrived) {
            completeStep(unit);
        }
        // On the node, without the phase; an enemy seen holds the walk for this tick, fight or not (S10).
        const bool held =
            arrived && std::holds_alternative<WalkAction>(unit.action) && checkForEnemy(id, unit, combat);

        // Step 0 here is an animal's U-turn that only reserved its tile (Unit). It takes the crossed vertex
        // whatever action it has by now, so the vertex count stays matched to completeStep's leave, and waits
        // without limit while a step along the other diagonal crosses it, like KaM Remake's Steer. An
        // exchange partner's step 0 is started by the lower slot of the pair, vertex included. A corpse at
        // step 0 never takes it: vanish leaves the vertex only after step 0, so it would never be given back.
        bool advance = !dying;
        if (advance && unit.isStepping() && unit.step == 0 && !unit.exchanging &&
            unit.tile.x != unit.next.x && unit.tile.y != unit.next.y) {
            advance = m_vertexOccupancy.canCross(unit.tile, unit.next);
            if (advance) {
                m_vertexOccupancy.enter(unit.tile, unit.next);
            }
        }
        // From here to the advance below, a step out of a house started in this update takes its vertex at
        // once, as the advance moves it off step 0 in the same update. Started anywhere else (starve above,
        // the logistics pass, another unit's update, the task run after the advance), it stays at step 0
        // without the vertex, which the rule above takes in the unit's next update, so the vertex is entered
        // once and a tick never ends with a step-0 diagonal holding it (VertexOccupancy).
        m_advancing = id;

        if (auto* stay = std::get_if<StayAction>(&unit.action)) {
            // A limited stay ends in the tick its count reaches 0, since 0 means no limit.
            if (stay->ticksLeft > 0 && --stay->ticksLeft == 0) {
                unit.action = StayAction{};
                if (isAnimal(unit) && std::holds_alternative<NoTask>(unit.task)) {
                    onAnimalActionDone(unit);
                }
            }
        } else if (auto* walk = std::get_if<WalkAction>(&unit.action)) {
            if (!held && !updateWalk(id, unit, *walk, combat)) {
                unit.action = StayAction{};
                stand(unit);
            }
        } else if (auto* steer = std::get_if<SteerAction>(&unit.action)) {
            if (!updateSteer(id, unit, *steer, arrived)) {
                advance = false;
            }
        } else if (auto* fight = std::get_if<FightAction>(&unit.action)) {
            updateFight(id, unit, *fight, combat);
        } else if (auto* storm = std::get_if<StormAction>(&unit.action)) {
            updateStorm(id, unit, *storm, combat);
        } else if (std::holds_alternative<AbandonWalkAction>(unit.action) && !unit.isStepping()) {
            // The arrival above has made the step's tile the unit's, so it stands in the tick it gets there.
            unit.action = StayAction{};
            stand(unit);
            joinGroupOnExit(id, unit);
        }
        // A starved unit still alive is walking out to die (C4) and runs no task.
        const bool starved = !isAnimal(unit) && unit.condition == 0 && !isDeadOrDying(unit);
        if (!starved) {
            // After the action, so a phase starts in the tick the previous one's stay ended (KaM Remake).
            updateHouseAttack(id, unit, combat);
            // D10: before the step out below, so a worker inside a closed house starts out in this update.
            leaveClosedHome(id, unit);
            // A free unit inside a house that is not its home steps out, a graduate at E+1
            // (economy-g4-people.md §2); blocked, it waits inside and tries again next tick. Its arrival on
            // the street turns the walk into a stay above, so the tasks below run its idle logic in the
            // arrival tick.
            if (const auto* stay = std::get_if<StayAction>(&unit.action);
                unit.insideHouse && unit.home.empty() && std::holds_alternative<NoTask>(unit.task) &&
                unit.group.empty() && !isAnimal(unit) && stay != nullptr && stay->ticksLeft == 0 &&
                !unit.isStepping()) {
                static_cast<void>(leaveHouse(id));
            }
            updateHungryWalk(id, unit);
            updateEat(id, unit);
            updateGoHome(id, unit);
            updateWork(id, unit);
            updateDeliver(id, unit);
            updateBuild(id, unit);
        }

        // Every stepping tick advances the step and the walk animation; a waiting unit keeps its frame. An
        // animated stay (a corpse, held on its step above) advances its own loop once per tick instead, and a
        // fight its Work loop in updateFight.
        const auto* stay = std::get_if<StayAction>(&unit.action);
        const bool animated = stay != nullptr && stay->animate;
        m_advancing = {};
        if (advance && unit.isStepping()) {
            ++unit.step;
            if (!animated && !std::holds_alternative<FightAction>(unit.action)) {
                ++unit.animStep;
            }
        }
        if (animated) {
            emitWorkerStepSounds(m_unitDefinitions, id, unit, stay->anim, m_events);
            ++unit.animStep;
        }
        if (finishEntry(id, unit)) {
            // KaM Remake runs the task in the update its go-in ends (KM_Units.pas UpdateState), so the phase
            // inside starts in the tick the unit hides (handoff-timing-recon M1, M2; field work 1, 2).
            updateHungryWalk(id, unit);
            updateEat(id, unit);
            updateGoHome(id, unit);
            updateWork(id, unit);
            updateDeliver(id, unit);
        }

        if (vanishing) {
            removeUnit(id, unit);
        }
    }

    bool World::starve(EntityId<Unit> id, Unit& unit) {
        const std::uint32_t period = std::max<std::uint32_t>(m_unitDefinitions.types.rules.decayPeriod, 1);
        const auto* eat = std::get_if<EatTask>(&unit.task);
        const bool eating = eat != nullptr && eat->phase == EatPhase::Eat;
        if (m_tick % period == unit.conditionPhase && unit.condition > 0 && !eating) {
            --unit.condition;
            // I2, L14: a free serf turning hungry is a change for the pass, which sends it to eat this
            // tick, as a pass run every tick would.
            if (unit.condition == m_unitDefinitions.types.rules.hungryBelow - 1 && isFreeCarrier(unit)) {
                markLogisticsDirty();
            }
        }
        // KaM Remake tests every update, not only on a decrement, so a unit placed at 0 dies at once.
        if (unit.condition > 0) {
            return false;
        }
        // C4: a unit inside walks out first, again while its door is blocked, and dies in the first update
        // that finds it standing outside. Its task ends at the door, keeping what kill releases.
        if (unit.insideHouse) {
            if (leaveHouse(id)) {
                releaseInnSlot(id, unit);
                if (!std::holds_alternative<DeliverTask>(unit.task)) {
                    unit.task = NoTask{};
                }
            }
            return false;
        }
        if (std::holds_alternative<AbandonWalkAction>(unit.action) && unit.isStepping() &&
            unit.insideOf.empty()) {
            return false;
        }
        kill(id, kNoHand);
        return true;
    }

    bool World::checkForEnemy(EntityId<Unit> id, Unit& unit, core::RandomStream& combat) {
        // ADR-0011 pkt 4: a fight with a warrior keeps the unit from searching; one with a civilian does not.
        // W9: only a member searches, and never from inside a house.
        if (unit.group.empty() || unit.insideHouse || memberInFight(*this, unit) ||
            !canBeInterrupted(*this, unit) || !mayAutoEngage(unit) ||
            (isRangedUnit(*this, unit) && !rangedMaySearch(unit))) {
            return false;
        }
        const std::optional<EntityId<Unit>> enemy = findEnemy(*this, id, combat);
        if (!enemy) {
            return false;
        }
        notePickedFight(unit, *enemy);
        fightEnemy(id, unit, *enemy, combat);
        return true;
    }

    void World::completeStep(Unit& unit) noexcept {
        // By the tiles, not the direction, like VertexOccupancy::rebuild.
        if (unit.tile.x != unit.next.x && unit.tile.y != unit.next.y) {
            m_vertexOccupancy.leave(unit.tile, unit.next);
        }
        unit.tile = unit.next;
        unit.step = 0;
        unit.stepTotal = 0;
        unit.exchanging = false;
    }

    bool World::updateWalk(EntityId<Unit> id, Unit& unit, WalkAction& walk, core::RandomStream& combat) {
        if (unit.isStepping()) {
            return true; // decisions are taken on nodes only
        }
        // A new goal is taken on a node, waiting there too, but not while pushed or exchanging (KaM Remake
        // CanAbandonInternal). Without a route the walk is aborted here, as the Remake's arActAborted.
        if (walk.newDistance100 != WalkAction::kNoGoal && walk.status != InteractionStatus::Pushed &&
            (walk.flags & WalkAction::kDoExchange) == 0 && !takeNewGoal(unit, walk)) {
            return false;
        }
        // Checked on every node, so the walk may stop short of its route (movement review H5).
        if (walk.distance100 != WalkAction::kNoGoal && walkGoalReached(unit.tile, routeGoalOf(unit, walk))) {
            return false;
        }
        if (walk.routeIndex >= walk.route.size()) {
            return false;
        }
        // Also in every tick of a wait, so a side step is undone as soon as the unit it went around is gone.
        core::RandomStream random = moveRandom(id);
        if ((walk.flags & WalkAction::kDoExchange) == 0) {
            smoothDiagSideStep(unit, walk);
            // Not during an agreed exchange, as in KaM Remake.
            switch (checkForObstacle(unit, walk, random)) {
            case ObstacleCheck::Clear:
                break;
            case ObstacleCheck::ReRouted:
                return true; // the new walk starts in the next tick
            case ObstacleCheck::NoRoute:
                return false;
            }
        }
        const auto direction = static_cast<Direction>(walk.route[walk.routeIndex]);
        const TilePos target = neighbour(unit.tile, direction);
        const data::StepTicks ticks = m_unitDefinitions.stepTicksOf(unit.type);
        const std::uint16_t total = isDiagonal(direction) ? ticks.diagonal : ticks.straight;
        if (!m_occupancy.contains(target) || total == 0) {
            return false;
        }
        if ((walk.flags & WalkAction::kDoExchange) != 0 && updateExchange(id, unit, walk, direction, total)) {
            return true;
        }
        // A held tile or a crossed vertex makes the unit wait, facing the way it came and keeping its frame,
        // until an interaction resolves it.
        if (!m_occupancy.isFree(target) ||
            (isDiagonal(direction) && !m_vertexOccupancy.canCross(unit.tile, target))) {
            interact(id, unit, walk, direction, random, combat);
            return true;
        }
        startStep(id, unit, direction, total);
        walk.stepTaken();
        return true;
    }

    // Reserves the next tile and frees the current one at once, so a unit updated later in the same tick may
    // already take the tile this one leaves.
    void World::startStep(EntityId<Unit> id, Unit& unit, Direction direction, std::uint16_t ticks,
                          bool enterVertex) noexcept {
        const TilePos target = neighbour(unit.tile, direction);
        unit.direction = direction;
        unit.next = target;
        unit.step = 0;
        unit.stepTotal = ticks;
        m_occupancy.clear(unit.tile);
        m_occupancy.place(target, id.slot);
        if (enterVertex && isDiagonal(direction)) {
            m_vertexOccupancy.enter(unit.tile, target);
        }
    }

    // A unit that stops walking shows the still frame of its direction, like a newly placed one.
    void World::stand(Unit& unit) const noexcept {
        unit.animStep = m_unitDefinitions.types.render.stillFrames[static_cast<std::size_t>(unit.direction)];
    }

}
