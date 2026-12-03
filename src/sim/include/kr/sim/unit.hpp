#pragma once

#include <kr/data/combat_rules.hpp>
#include <kr/data/movement_rules.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/data/work_plans.hpp>
#include <kr/data/worker_step_sounds.hpp>
#include <kr/sim/direction.hpp>
#include <kr/sim/entity_id.hpp>
#include <kr/sim/plan_kind.hpp>
#include <kr/sim/terrain.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace kr::sim {

    struct Delivery;
    struct FieldPlan;
    struct Group;
    struct House;
    struct HousePlan;

    // Id of a data::UnitTypeDefinition (units.json); saved in game state, so ids never change.
    enum class UnitType : std::uint8_t {};

    // Owner of animals (KaM Remake HAND_ANIMAL); players own 0..kMaxPlayers-1 (house.hpp).
    inline constexpr std::uint8_t kNatureOwner = 255;

    // Unit type data World needs, by UnitType. Definitions, not state: neither saved nor hashed.
    struct UnitDefinitions {
        data::UnitTypeTable types;
        std::vector<data::UnitStats> stats; // unit.dat stats of each type's record, patches applied
        // Ticks of a step of each type, from its stats and movement.json (ADR-0009 pkt 1). A type without an
        // entry, or with zero ticks, cannot walk.
        std::vector<data::StepTicks> stepTicks;
        // movement.json `animal` (ADR-0009 pkt 9). The zero default (no data) leaves animals standing.
        data::AnimalRules animal;
        // movement.json `pathCost` (ADR-0009 pkt 2). The zero default (no data) finds no routes.
        data::PathCostRules pathCost;
        // movement.json `walk` (ADR-0009 pkt 6). The zero default (no data) finds no closest tile.
        data::WalkRules walk;
        // movement.json `group` (ADR-0009 pkt 6). The zero default (no data) never ends a group order and
        // switches every optional group rule off.
        data::GroupRules group;
        // movement.json `interaction` (ADR-0009 pkt 3). The zero default (no data) tries every solution at
        // once.
        data::InteractionRules interaction;
        // movement.json `outOfTheWay` (ADR-0009 pkt 3). The zero default (no data) leaves the first
        // candidate tile.
        data::OutOfTheWayRules outOfTheWay;
        // movement.json `jam` (ADR-0009 pkt 3). The zero default (no data) keeps every JamMeter at 0.
        data::JamRules jam;
        // combat.json (ADR-0011 pkt 17). The zero default (no data) regenerates no hit points.
        data::CombatRules combat;
        // unit.dat work and die animation lengths by type id (ADR-0011 pkt 10). A type without an entry, or
        // with a zero count, leaves no corpse: it is removed in the tick of its death.
        std::vector<data::UnitCombatTraits> combatTraits;
        // maxHealth of each house type (data::houseMaxHealthTable, ADR-0011 pkt 13), indexed by house type
        // id. A type without an entry takes damage without limit and is never destroyed.
        std::vector<std::int32_t> houseMaxHealth;
        // Sight radius of each house type (ADR-0029), indexed by house type id: houses.json's one radius
        // when set, else houses.dat's; 0 without either.
        std::vector<std::int16_t> houseSight;
        // The work stay steps that raise WorkerStepSound (sound/worker_steps.json, ADR-0028), indexed by type
        // id; a type without an entry is silent.
        std::vector<std::vector<data::WorkerSoundStep>> soundSteps;

        [[nodiscard]] bool knows(UnitType type) const noexcept {
            const auto index = static_cast<std::size_t>(type);
            return index < types.types.size() && index < stats.size();
        }

        // Zero ticks when the type cannot walk.
        [[nodiscard]] data::StepTicks stepTicksOf(UnitType type) const noexcept {
            const auto index = static_cast<std::size_t>(type);
            return index < stepTicks.size() ? stepTicks[index] : data::StepTicks{};
        }
    };

    // Pairs every type with its unit.dat record; a record missing from `dat` gives zero stats and combat
    // traits. Step ticks come from `speed` (movement.json); empty rules give none, so no type can walk.
    [[nodiscard]] UnitDefinitions makeUnitDefinitions(data::UnitTypeTable types, const data::UnitDatFile& dat,
                                                      const data::SpeedRules& speed);

    // Actions and tasks are POD variants (ADR-0002 point 7); the movement ADR adds alternatives. The variant
    // index is part of the save format, so alternatives are only ever appended.
    // Standing still (KaM Remake TKMUnitActionStay). The default is the open-ended stay of an idle unit.
    struct StayAction {
        std::uint16_t ticksLeft = 0; // 0: no time limit; else ticks until the action ends
        // A locked stay cannot be interrupted, so walkers wait instead of pushing the unit (an animal's first
        // ticks, a worker busy at its spot).
        bool locked = false;
        // The loop drawn while staying, and whether animStep advances through it (ADR-0011 pkt 1): a corpse
        // plays Die; any other stay holds its walk frame.
        data::UnitAction anim = data::UnitAction::Walk;
        bool animate = false;

        friend bool operator==(const StayAction&, const StayAction&) = default;
        template <class Ar, class Self> static void visit(Ar& ar, Self& self) {
            ar.value(self.ticksLeft);
            ar.value(self.locked);
            ar.value(self.anim);
            ar.check(self.anim <= data::UnitAction::Unknown);
            ar.value(self.animate);
        }
    };
    // Where a walker stands in the interactions at a held tile (KaM Remake TKMInteractionStatus, movement
    // review §5.1). Saved, so values are only ever appended.
    enum class InteractionStatus : std::uint8_t {
        None,    // walking, or blocked without a solution yet
        Pushing, // waits for the unit it pushed to step aside
        Pushed,  // walks aside for a pusher
        Trying,  // its push failed
        Waiting, // blocked long: others may force an exchange with it
    };

    // Where a walk's routes may go (ADR-0015 pkt 11, economy-g1-logistics.md §8). The task chooses it, not
    // the unit type. A road mode whose goal target has no road network walks Free (R3). Saved, so values are
    // only ever appended.
    enum class RouteMode : std::uint8_t {
        Free,       // the type's own passability: soldiers, animals, groups, a civilian on foot (R2)
        Road,       // road tiles of the target's network only (R1); no route from off that network
        RoadLeadIn, // off the target's network, first on foot to its tile of lowest A* f, then by road (R4)
    };

    // Walking a given route node by node (KaM Remake TKMUnitActionWalkTo, ADR-0009 pkt 2, 3).
    struct WalkAction {
        // Bound for the saved route; a route crosses at most a few largest maps.
        static constexpr std::uint32_t kMaxRouteLength = 65535;
        // distance100 of a walk that just follows its route to the end.
        static constexpr std::int32_t kNoGoal = -1;
        // Bound of distance100 (sim::RouteGoal); far above any fight range.
        static constexpr std::int32_t kMaxDistance100 = 100000;
        // Bound of |target.x| and |target.y| for a walk with a goal: further off the largest map no tile is
        // within kMaxDistance100, and the goal tests' integer lengths stay far from overflow.
        static constexpr std::int32_t kMaxTargetCoordinate = Terrain::kMaxEdge + kMaxDistance100 / 100;
        // `flags` bits; the others are reserved for the later interactions (movement review §5.2).
        static constexpr std::uint8_t kDestBlocked = 1U << 0; // a busy unit holds the goal: lowest priority
        static constexpr std::uint8_t kDoExchange = 1U << 1; // agreed to swap tiles with the next tile's unit
        static constexpr std::uint8_t kKnownFlags = kDestBlocked | kDoExchange;
        // lastSideStep of a walk without a side step yet: at least 2 below any routeIndex, so the first one
        // may take any tile (KaM Remake starts fLastSideStepNodePos at -3).
        static constexpr std::int32_t kNoSideStep = -2;

        [[nodiscard]] static constexpr bool targetInBounds(TilePos target) noexcept {
            return target.x >= -kMaxTargetCoordinate && target.x <= kMaxTargetCoordinate &&
                   target.y >= -kMaxTargetCoordinate && target.y <= kMaxTargetCoordinate;
        }

        // Direction codes (Direction values) of the steps, 1 byte each, so a walking unit costs little in
        // the save and the per-tick hash.
        std::vector<std::uint8_t> route;
        std::uint16_t routeIndex = 0; // the next step to take; route.size() once the last one is taken
        // The walk's goal (sim::RouteGoal): it ends on the first node within reach of `target`, whatever is
        // left of the route (KaM Remake CheckWalkComplete).
        TilePos target;
        std::int32_t distance100 = kNoGoal;
        // A walk to a house (ADR-0011 pkt 13): the goal is the house's cells, `target` its position, so a
        // new route on the way keeps them (World::routeGoalOf). World checks on load that the house exists.
        EntityId<House> house = {};
        // A goal ordered during the walk (KaM Remake fNewWalkTo): the route to it is planned on the next node
        // (World::takeNewGoal). newDistance100 is kNoGoal, and newTarget zero, when none is pending.
        TilePos newTarget = {};
        std::int32_t newDistance100 = kNoGoal;
        // Interaction state (movement review §5.2): ticks blocked on this node by the counting rows, reset
        // by a step taken.
        std::uint32_t interactionCount = 0;
        InteractionStatus status = InteractionStatus::None;
        std::uint8_t flags = 0;
        // routeIndex of the last side step (row 7): one taken less than 2 nodes ago leaves only the tiles
        // next to the node after next (KaM Remake fLastSideStepNodePos).
        std::int32_t lastSideStep = kNoSideStep;
        RouteMode mode = RouteMode::Free; // kept by every new route on the way

        // The step at routeIndex has started: the wait on the node is over. The status stays, as in KaM
        // Remake: only an exchange and a new walk reset it, so a Waiting walker that waits without counting
        // (rows 0a-0c) is still Waiting, and a pushed walk stays pushed to its end.
        void stepTaken() noexcept {
            ++routeIndex;
            interactionCount = 0;
            flags = static_cast<std::uint8_t>(flags & ~kDoExchange);
        }

        friend bool operator==(const WalkAction&, const WalkAction&) = default;
        template <class Ar, class Self> static void visit(Ar& ar, Self& self) {
            ar.bytes(self.route, kMaxRouteLength);
            ar.value(self.routeIndex);
            ar.value(self.target.x);
            ar.value(self.target.y);
            ar.value(self.distance100);
            EntityId<House>::visit(ar, self.house);
            ar.value(self.newTarget.x);
            ar.value(self.newTarget.y);
            ar.value(self.newDistance100);
            ar.value(self.interactionCount);
            ar.value(self.status);
            ar.value(self.flags);
            ar.value(self.lastSideStep);
            ar.value(self.mode);
            if constexpr (Ar::kLoading) {
                ar.check(self.mode <= RouteMode::RoadLeadIn);
                ar.check(self.distance100 >= kNoGoal && self.distance100 <= kMaxDistance100);
                ar.check(self.distance100 == kNoGoal || targetInBounds(self.target));
                ar.check(self.house.empty() || self.distance100 != kNoGoal);
                ar.check(self.newDistance100 >= kNoGoal && self.newDistance100 <= kMaxDistance100);
                ar.check(self.newDistance100 == kNoGoal ? self.newTarget == TilePos{}
                                                        : targetInBounds(self.newTarget));
                ar.check(self.routeIndex <= self.route.size());
                ar.check(self.status <= InteractionStatus::Waiting);
                ar.check((self.flags & ~kKnownFlags) == 0);
                ar.check(self.lastSideStep >= kNoSideStep &&
                         self.lastSideStep <= static_cast<std::int32_t>(kMaxRouteLength));
                for (const std::uint8_t code : self.route) {
                    ar.check(code < kDirectionCount);
                }
            }
        }
    };

    // An animal's aimless wander, tile by tile, for as long as it can move (KaM Remake TKMUnitActionSteer,
    // ADR-0009 pkt 9). Decisions are taken on nodes only.
    struct SteerAction {
        // Steps since the last change of direction, failed attempts included; wraps like the Remake's Byte.
        std::uint8_t desire = 0;
        std::uint16_t stuckFor = 0; // consecutive ticks without any neighbour to step to

        friend bool operator==(const SteerAction&, const SteerAction&) = default;
        template <class Ar, class Self> static void visit(Ar& ar, Self& self) {
            ar.value(self.desire);
            ar.value(self.stuckFor);
        }
    };

    struct Unit;

    // A fight with one opponent (KaM Remake TKMUnitActionFight, ADR-0011 pkt 1, 5). Locked from its start, so
    // neither an enemy check nor a walker takes the unit out of it; it ends by itself.
    struct FightAction {
        static constexpr std::int8_t kNoDelay = -1; // not drawn yet on this visit of the step
        static constexpr std::int8_t kMaxDelay = 15;
        static constexpr std::uint8_t kMaxVertexKind = 2;

        EntityId<Unit> opponent = {};
        // Melee: pause ticks left on a pause step of the Work loop, kNoDelay until the step's draw.
        std::int8_t delay = kNoDelay;
        bool locked = true;
        // The diagonal vertex towards the opponent a melee fighter holds (VertexOccupancy::vertexOf), and
        // along which diagonal: 0 none, else VertexOccupancy::Diagonal + 1.
        TilePos vertex = {};
        std::uint8_t vertexKind = 0;

        friend bool operator==(const FightAction&, const FightAction&) = default;
        template <class Ar, class Self> static void visit(Ar& ar, Self& self) {
            EntityId<Unit>::visit(ar, self.opponent);
            ar.value(self.delay);
            ar.check(self.delay >= kNoDelay && self.delay <= kMaxDelay);
            ar.value(self.locked);
            ar.value(self.vertex.x);
            ar.value(self.vertex.y);
            ar.value(self.vertexKind);
            ar.check(self.vertexKind <= kMaxVertexKind);
        }
    };

    // A walk given up (KaM Remake TKMUnitActionAbandonWalk, ADR-0011 pkt 13): the unit finishes the step it
    // is on and ends standing on its next tile. The step itself lives in Unit, so the action holds nothing.
    struct AbandonWalkAction {
        // Names the alternative in the save fingerprint, as its empty visit leaves no layout of its own.
        static constexpr std::string_view kSchemaName = "AbandonWalkAction";
        friend bool operator==(const AbandonWalkAction&, const AbandonWalkAction&) = default;
        template <class Ar, class Self> static void visit(Ar& /*ar*/, Self& /*self*/) {}
    };

    // A member's storm run (ADR-0011 pkt 14, combat.md E15): it waits delayLeft ticks for its row, then runs
    // straight on in its direction for up to stamina tiles, tilesRun of them so far. Locked for the whole
    // run, the wait included, so orders wait in `pending` until it ends.
    struct StormAction {
        std::uint8_t delayLeft = 0;
        std::uint8_t stamina = 1;
        std::uint8_t tilesRun = 0;

        friend bool operator==(const StormAction&, const StormAction&) = default;
        template <class Ar, class Self> static void visit(Ar& ar, Self& self) {
            ar.value(self.delayLeft);
            ar.value(self.stamina);
            ar.check(self.stamina >= 1);
            ar.value(self.tilesRun);
        }
    };

    // Saved by alternative index, so alternatives are only ever appended.
    using UnitAction =
        std::variant<StayAction, WalkAction, SteerAction, FightAction, AbandonWalkAction, StormAction>;

    struct NoTask {
        static constexpr std::string_view kSchemaName = "NoTask"; // as AbandonWalkAction's
        friend bool operator==(const NoTask&, const NoTask&) = default;
        template <class Ar, class Self> static void visit(Ar& /*ar*/, Self& /*self*/) {}
    };
    // The silent death of an animal (KaM Remake TKMTaskDie for TKMUnitAnimal, ADR-0009 pkt 9). The Remake
    // skips phase 0 of a visible unit and runs phase 1 (a locked stay) in the tick of the kill, so what is
    // left is one phase: the animal stands locked, keeping its tile, until the task's first update in the
    // next tick kills it and frees the tile.
    struct VanishTask {
        static constexpr std::string_view kSchemaName = "VanishTask"; // as AbandonWalkAction's
        friend bool operator==(const VanishTask&, const VanishTask&) = default;
        template <class Ar, class Self> static void visit(Ar& /*ar*/, Self& /*self*/) {}
    };
    // An order the member has not taken yet: a walk to orderTile, a fight with attackingUnit, an attack on
    // targetHouse or a storm run after stormDelay. Saved, so values are only ever appended.
    enum class PendingOrder : std::uint8_t { None, Walk, Fight, AttackHouse, Storm };
    // The order a member carries out once taken: its walk (with the fights its group gives it) or an attack
    // on targetHouse (KaM Remake TKMTaskAttackHouse). Saved, so values are only ever appended.
    enum class MemberOrder : std::uint8_t { Walk, AttackHouse };
    // A group member's order (KaM Remake TKMUnitWarrior fNextOrder, fOrderLoc, fUseExactTarget and FaceDir,
    // ADR-0009 pkt 6). The group gives it; the member takes it once its action can be interrupted.
    struct MemberOrderTask {
        // Bound of |orderTile.x| and |orderTile.y|: beyond every formation slot of a Group::kMaxMembers
        // group.
        static constexpr std::int32_t kMaxCoordinate = Terrain::kMaxEdge + (1 << 17);

        PendingOrder pending = PendingOrder::None;
        TilePos orderTile; // the member's formation slot, possibly off the map
        // Walk onto orderTile itself; else to the closest free tile around it, and the order counts as done
        // once the member stops.
        bool exact = false;
        Direction faceDir = Direction::N; // faced once the slot is reached
        // ADR-0011 pkt 11 (KaM Remake fNextOrderForced, fAttackingUnit): a forced order also takes a ranged
        // member out of a locked fight (canInterruptAction); the enemy the member fights or walks to help
        // against, the target of a pending Fight.
        bool forced = true;
        EntityId<Unit> attackingUnit = {};
        // ADR-0011 pkt 13 (combat.md E14): the house a pending or current AttackHouse names; the attack's
        // phase, kNoHousePhase outside one; the tick the phase began (in phase 0 also of the last route to
        // the house, planned again every walk.attackHouseRetry ticks), 0 outside an attack.
        static constexpr std::uint8_t kNoHousePhase = 0xFF;
        static constexpr std::uint8_t kMaxHousePhase = 4;
        MemberOrder current = MemberOrder::Walk;
        EntityId<House> targetHouse = {};
        std::uint8_t houseAttackPhase = kNoHousePhase;
        std::uint32_t houseAttackTick = 0;
        // ADR-0011 pkt 14 (combat.md E15): the ticks a pending Storm waits for the member's row.
        std::uint8_t stormDelay = 0;
        // ADR-0011 pkt 4, S9 (KaM Remake FaceDir = dirNA): the order names no facing, as after an attack or a
        // storm, so a ranged member searches for enemies whichever way it faces and faceDir is not turned to.
        bool faceAny = false;

        // Every end of a house attack goes through here, so the phase never outlives its order.
        void endHouseAttack() noexcept {
            current = MemberOrder::Walk;
            targetHouse = {};
            houseAttackPhase = kNoHousePhase;
            houseAttackTick = 0;
        }

        friend bool operator==(const MemberOrderTask&, const MemberOrderTask&) = default;
        template <class Ar, class Self> static void visit(Ar& ar, Self& self) {
            ar.value(self.pending);
            ar.check(self.pending <= PendingOrder::Storm);
            ar.value(self.orderTile.x);
            ar.value(self.orderTile.y);
            ar.check(self.orderTile.x >= -kMaxCoordinate && self.orderTile.x <= kMaxCoordinate &&
                     self.orderTile.y >= -kMaxCoordinate && self.orderTile.y <= kMaxCoordinate);
            ar.value(self.exact);
            ar.value(self.faceDir);
            ar.check(static_cast<std::int32_t>(self.faceDir) < kDirectionCount);
            ar.value(self.forced);
            EntityId<Unit>::visit(ar, self.attackingUnit);
            ar.check(self.pending != PendingOrder::Fight || !self.attackingUnit.empty());
            // World checks that targetHouse is one of its houses and houseAttackTick is not ahead.
            ar.value(self.current);
            ar.check(self.current <= MemberOrder::AttackHouse);
            EntityId<House>::visit(ar, self.targetHouse);
            ar.value(self.houseAttackPhase);
            ar.value(self.houseAttackTick);
            const bool attacking = self.current == MemberOrder::AttackHouse;
            ar.check(attacking ? self.houseAttackPhase <= kMaxHousePhase
                               : self.houseAttackPhase == kNoHousePhase && self.houseAttackTick == 0);
            ar.check(self.targetHouse.empty() == (!attacking && self.pending != PendingOrder::AttackHouse));
            ar.value(self.stormDelay);
            ar.value(self.faceAny);
        }
    };
    // The death of a person (KaM Remake TKMTaskDie, ADR-0011 pkt 10). Saved, so values are only ever
    // appended.
    enum class DiePhase : std::uint8_t {
        PendingExchange, // killed while swapping tiles: dies once the exchange step ends
        Animating,       // the corpse lies locked on its tile until startTick + Count(Die, direction)
    };
    struct DieTask {
        DiePhase phase = DiePhase::Animating;
        std::uint32_t startTick = 0; // Animating: the tick the death started, in which nothing happens

        friend bool operator==(const DieTask&, const DieTask&) = default;
        template <class Ar, class Self> static void visit(Ar& ar, Self& self) {
            ar.value(self.phase);
            ar.check(self.phase <= DiePhase::Animating);
            ar.value(self.startTick);
        }
    };
    // A citizen's way to its home (economy-g1-production.md W1-W8, KaM Remake FindHome and TKMTaskGoHome).
    // Saved, so values are only ever appended.
    enum class HomePhase : std::uint8_t {
        Seek,  // homeless, standing: searches once ticksLeft is 0 (W4)
        Walk,  // to the tile below its home's entrance; without a route, tries again once ticksLeft is 0
        Enter, // stepping in through the door (W6), then inside for ticksLeft ticks
        Rest,  // inside, staying ticksLeft ticks before asking for work (W7)
    };
    struct GoHomeTask {
        HomePhase phase = HomePhase::Seek;
        std::uint16_t ticksLeft = 0;

        friend bool operator==(const GoHomeTask&, const GoHomeTask&) = default;
        template <class Ar, class Self> static void visit(Ar& ar, Self& self) {
            ar.value(self.phase);
            ar.check(self.phase <= HomePhase::Rest);
            ar.value(self.ticksLeft);
        }
    };
    // A worker's production cycle inside its home (economy-g1-production.md C1, C2, C6). Saved, so values
    // are only ever appended.
    enum class WorkPhase : std::uint8_t {
        Rest,  // stays ticksLeft ticks, then asks for work: after a cycle or a failed start (C1)
        Work,  // plays house step `step` for ticksLeft more ticks; step == the plan's step count is the
               // 1-tick wait before the product (C2)
        Field, // holds a field-work plan (T1-T4), which the field work runs
    };
    // What a field-work plan does (economy-g1-production.md T3). Saved, so values are only ever appended.
    enum class FieldAction : std::uint8_t {
        None,
        Chop,  // fell the full tree on `target`, standing on `stand` and facing the tree's vertex (T2)
        Plant, // plant object `sapling` on `target`, standing on it (`stand` == `target`)
        Stone,
        Fish,
        CornCut,
        CornSow,
        Wine,
    };
    // A plan's field work kind: FieldAction is data::FieldWorkKind shifted past None. `action` is not None.
    [[nodiscard]] constexpr data::FieldWorkKind fieldWorkKind(FieldAction action) noexcept {
        return static_cast<data::FieldWorkKind>(static_cast<std::uint8_t>(action) - 1U);
    }
    [[nodiscard]] constexpr FieldAction fieldAction(data::FieldWorkKind kind) noexcept {
        return static_cast<FieldAction>(static_cast<std::uint8_t>(kind) + 1U);
    }
    static_assert(fieldAction(data::FieldWorkKind::Chop) == FieldAction::Chop &&
                  fieldAction(data::FieldWorkKind::Plant) == FieldAction::Plant &&
                  fieldAction(data::FieldWorkKind::Stone) == FieldAction::Stone &&
                  fieldAction(data::FieldWorkKind::Fish) == FieldAction::Fish &&
                  fieldAction(data::FieldWorkKind::CornCut) == FieldAction::CornCut &&
                  fieldAction(data::FieldWorkKind::CornSow) == FieldAction::CornSow &&
                  fieldAction(data::FieldWorkKind::Wine) == FieldAction::Wine);
    static_assert(fieldWorkKind(FieldAction::Wine) == data::FieldWorkKind::Wine);
    // Whether the kind brings a product home, so a target lost meanwhile loses the cycle (C5); sowing and
    // planting bring nothing.
    [[nodiscard]] constexpr bool fieldActionHarvests(FieldAction action) noexcept {
        return action != FieldAction::None && action != FieldAction::Plant && action != FieldAction::CornSow;
    }
    // The field work entry of `action` in a house's economy, nullptr without one.
    [[nodiscard]] inline const data::FieldWork* fieldWorkOf(const data::HouseEconomy& economy,
                                                            FieldAction action) noexcept {
        const auto found =
            std::ranges::find(economy.fieldWork, fieldWorkKind(action), &data::FieldWork::kind);
        return action == FieldAction::None || found == economy.fieldWork.end() ? nullptr : &*found;
    }
    // The step of a Field plan, held in WorkTask::step (economy-g1-production.md C3, C4). Saved, so values
    // are only ever appended.
    enum class FieldStep : std::uint8_t {
        Leave,        // inside: goes out once the tile below the entrance is free
        GoOut,        // outside, stepping out through the door, then ticksLeft ticks
        ToSpot,       // walking to `stand`
        Check,        // at `stand`, 1 tick
        Pause,        // 1 tick
        Work,         // the work animation for ticksLeft ticks
        BeforeEffect, // waits ticksLeft ticks, then fells or plants
        AfterEffect,  // stands ticksLeft ticks after the effect
        Return,       // walking to the tile below the entrance
        Enter,        // stepping in through the door, then inside for ticksLeft ticks
        Store,        // ticksLeft ticks before the product goes into the output
    };
    struct WorkTask {
        WorkPhase phase = WorkPhase::Rest;
        std::uint8_t step = 0;
        std::uint32_t ticksLeft = 0;
        // The plan of phase Field, None in the others.
        FieldAction field = FieldAction::None;
        // Also a mine's ore tile in phase Work, picked at the start and dug at the end.
        TilePos target = {};
        TilePos stand = {};
        std::uint8_t sapling = 0;
        // C5: another woodcutter felled the tree during the work, so the worker comes back empty-handed.
        bool lostCycle = false;
        // W5: a corn cut whose field was found cut on arrival sows it instead, showing the cut's hand layers.
        bool retarget = false;

        friend bool operator==(const WorkTask&, const WorkTask&) = default;

        // The kind whose hand layers the worker shows (economy-g3-production.md W5).
        [[nodiscard]] FieldAction handField() const noexcept {
            return retarget ? FieldAction::CornCut : field;
        }

        [[nodiscard]] FieldStep fieldStep() const noexcept { return static_cast<FieldStep>(step); }
        // Where a Field plan's worker is: inside before it leaves and once it is back.
        [[nodiscard]] bool fieldInside() const noexcept {
            return fieldStep() == FieldStep::Leave || fieldStep() >= FieldStep::Enter;
        }
        // A harvesting worker on its way back holds the product (a chop's trunk) unless it lost the cycle.
        [[nodiscard]] bool carryingProduct() const noexcept {
            return phase == WorkPhase::Field && fieldActionHarvests(field) && !lostCycle &&
                   fieldStep() >= FieldStep::Return;
        }

        template <class Ar, class Self> static void visit(Ar& ar, Self& self) {
            ar.value(self.phase);
            ar.check(self.phase <= WorkPhase::Field);
            ar.value(self.step);
            ar.check(
                self.phase == WorkPhase::Work || self.step == 0 ||
                (self.phase == WorkPhase::Field && self.step <= static_cast<std::uint8_t>(FieldStep::Store)));
            ar.value(self.ticksLeft);
            ar.value(self.field);
            ar.check(self.field <= FieldAction::Wine &&
                     (self.phase == WorkPhase::Field) == (self.field != FieldAction::None));
            ar.value(self.target.x);
            ar.value(self.target.y);
            ar.value(self.stand.x);
            ar.value(self.stand.y);
            ar.value(self.sapling);
            ar.value(self.lostCycle);
            ar.check(!self.lostCycle || fieldActionHarvests(self.field));
            ar.value(self.retarget);
            ar.check(!self.retarget || self.field == FieldAction::CornSow);
        }
    };
    // A carrier holding a delivery record (economy-g1-logistics.md L21): the record names the source, the
    // ware and the target, the carrier holds only its id. World checks that the record names this carrier.
    // The phases go house to house (L18). Saved, so values are only ever appended.
    enum class DeliverPhase : std::uint8_t {
        ToSource, // leaving a house if inside, then walking to the source's door and stepping in
        InSource, // inside the source, ticksLeft ticks; the ware was taken off on entry
        ToTarget, // stepping out with the ware, walking to the target's door and stepping in
        InTarget, // inside the target (beside a builder), ticksLeft ticks, then the hand-over
        Rethink,  // L20: with the ware and a new target, standing ticksLeft ticks with `?`, then ToTarget
    };
    // Ticks inside the source and the target house (economy-g1-logistics.md L18).
    inline constexpr std::uint8_t kDeliveryStayTicks = 5;
    // The pause with `?` before the walk to a new target (economy-g1-logistics.md L20); within the saved
    // bound of ticksLeft.
    inline constexpr std::uint8_t kRethinkTicks = 5;
    static_assert(kRethinkTicks <= kDeliveryStayTicks);
    struct DeliverTask {
        EntityId<Delivery> delivery = {};
        DeliverPhase phase = DeliverPhase::ToSource;
        std::uint8_t ticksLeft = 0; // In* and Rethink phases
        // To* phases: the walk to the door was given, so standing idle away from the door abandons it (L20).
        bool walking = false;
        // Rethink and ToTarget: the target is a store not in Delivery, the last resort for a carried piece,
        // so its mode is not checked on the way (D6).
        bool forced = false;
        // ToTarget to a builder: its tile when the walk was given, to follow it once it moved away (G2 L6).
        TilePos aim = {};

        friend bool operator==(const DeliverTask&, const DeliverTask&) = default;
        template <class Ar, class Self> static void visit(Ar& ar, Self& self) {
            EntityId<Delivery>::visit(ar, self.delivery);
            ar.check(!self.delivery.empty());
            ar.value(self.phase);
            ar.check(self.phase <= DeliverPhase::Rethink);
            ar.value(self.ticksLeft);
            ar.check(self.ticksLeft <= kDeliveryStayTicks);
            ar.value(self.walking);
            ar.value(self.forced);
            ar.value(self.aim.x);
            ar.value(self.aim.y);
            ar.check(WalkAction::targetInBounds(self.aim));
        }
    };
    // The phases of a builder's job (ADR-0018 point 8). Saved, so values are only ever appended.
    enum class BuildPhase : std::uint8_t {
        Walk,      // walking to the plan's target tile (A5), then waiting there
        Dig,       // digging the site's footprint tile by tile (S5-S7)
        WalkOut,   // stepping off the dug site (S9); not entered yet
        Approach,  // picking a hit spot of a Wood or Stone site and walking to it (S12)
        Hit,       // hitting the site from the spot (S13)
        FieldWork, // working a field plan's tile after arrival, the plan closed (F1, F2)
    };
    // F1: a road's phases 1..8 at the tile; step 9 waits for phase 8's stay to end.
    inline constexpr std::uint8_t kRoadWorkSteps = 9;
    // F3: a corn field's phase 1, one step per hit of phase 2's ten, phase 3, then the wait for its stay.
    inline constexpr std::uint8_t kCornWorkSteps = 13;
    // F4: a wine field's phases 1..7 at the tile; step 8 waits for phase 7's stay to end.
    inline constexpr std::uint8_t kWineWorkSteps = 8;
    // The last step of a field kind's work, which waits for the last phase's stay to end; 0 for a kind
    // without work at the tile (a house).
    [[nodiscard]] constexpr std::uint8_t fieldWorkSteps(PlanKind kind) noexcept {
        return kind == PlanKind::Road   ? kRoadWorkSteps
               : kind == PlanKind::Corn ? kCornWorkSteps
               : kind == PlanKind::Wine ? kWineWorkSteps
                                        : 0;
    }
    // F9: the step whose stay the hand-over of the kind's ware cuts, 0 for a kind without a ware. The ware
    // is demanded from step 2 (phase 1 ran) to it.
    [[nodiscard]] constexpr std::uint8_t fieldWorkWaitStep(PlanKind kind) noexcept {
        return kind == PlanKind::Road ? 4 : kind == PlanKind::Wine ? 5 : 0;
    }
    // F5: the lock on the tile from phase 1 until the work releases it in its last phase.
    [[nodiscard]] constexpr TileLock fieldWorkLock(PlanKind kind) noexcept {
        return kind == PlanKind::Road ? TileLock::RoadWork : TileLock::FieldWork;
    }
    // Work ticks per dug tile: an 11-tick swing, then three 11-tick segments with flattens (S6).
    inline constexpr std::uint8_t kDigTicks = 44;
    inline constexpr std::uint8_t kMaxDigTiles = 16; // the 4x4 plan
    // S12: one hit spot candidate per side of each footprint tile; S13: hits from one spot.
    inline constexpr std::uint8_t kMaxHitSpots = 4 * kMaxDigTiles;
    inline constexpr std::uint8_t kHitsPerSpot = 5;
    // A builder holding a plan (ADR-0018 points 3, 8): the plan names the builder, the builder its plan;
    // World checks both ends. `kind` is the plan's: House with housePlan set, else a field kind with
    // fieldPlan set. From Dig on a house plan's builder holds its site instead (S4): `site` set, housePlan
    // empty; the site has no builder field, so World checks that no two tasks share one. A builder hitting a
    // Wood or Stone site (Approach, Hit) holds it the same way, with up to the type's maxBuilders others.
    struct BuildTask {
        PlanKind kind = PlanKind::House;
        EntityId<HousePlan> housePlan = {};
        EntityId<FieldPlan> fieldPlan = {};
        BuildPhase phase = BuildPhase::Walk;
        // The walk to the target was given, so standing idle away from it gives the job up (S4).
        bool walking = false;
        EntityId<House> site = {};
        std::uint8_t tileIndex = 0; // Dig: the footprint tile in S5 order being dug
        std::uint8_t ticksLeft = 0; // Dig: work ticks left on the tile, 0 before the work there starts
        // S12: the hit spot candidates walkable at the task's start, bit 4 * footprint tile + side (N, E, S,
        // W); a cell two tiles touch counts twice.
        std::uint64_t hitSpots = 0;
        std::uint8_t hitSpot = 0;  // Approach, Hit: the candidate picked
        std::uint8_t hitsLeft = 0; // Approach, Hit: hits left from the spot, 0 before a pick
        std::uint8_t hitStage = 0; // Hit: the next stay of the hit, 0 wind-up, 1 swing
        // The hits repair the Done house `site` instead of building it (R2): kind House, Approach or Hit.
        bool repair = false;
        // FieldWork: the tile, the next step to run (1..fieldWorkSteps(kind), F9) and whether the kind's
        // ware (a road's stone, a wine field's wood) is still demanded from the builder (F1, F4: High4, one
        // piece, from phase 1 until the hand-over).
        TilePos tile{};
        std::uint8_t step = 0;
        bool wareDemand = false;
        // A delivery names this builder for the demanded ware (L3): the demand is open only without one.
        bool wareInTransit = false;

        friend bool operator==(const BuildTask&, const BuildTask&) = default;
        template <class Ar, class Self> static void visit(Ar& ar, Self& self) {
            ar.value(self.kind);
            ar.check(self.kind <= PlanKind::Wine);
            EntityId<HousePlan>::visit(ar, self.housePlan);
            EntityId<FieldPlan>::visit(ar, self.fieldPlan);
            ar.value(self.phase);
            ar.check(self.phase <= BuildPhase::FieldWork);
            ar.value(self.walking);
            EntityId<House>::visit(ar, self.site);
            ar.value(self.tileIndex);
            ar.value(self.ticksLeft);
            ar.value(self.hitSpots);
            ar.value(self.hitSpot);
            ar.value(self.hitsLeft);
            ar.value(self.hitStage);
            const bool house = self.kind == PlanKind::House;
            // A field plan's task holds no plan once the work on its tile started (F6).
            const bool fieldWork = self.phase == BuildPhase::FieldWork;
            const bool onSite = self.phase != BuildPhase::Walk && !fieldWork;
            ar.check((house ? self.fieldPlan.empty() : self.fieldPlan.empty() == fieldWork) &&
                     (house && !onSite) != self.housePlan.empty() && onSite != self.site.empty() &&
                     (house || !onSite) && !(house && fieldWork) && self.ticksLeft <= kDigTicks &&
                     self.tileIndex < kMaxDigTiles);
            const bool hitting = self.phase == BuildPhase::Approach || self.phase == BuildPhase::Hit;
            ar.check(self.hitSpot < kMaxHitSpots && self.hitsLeft <= kHitsPerSpot && self.hitStage <= 1 &&
                     (hitting || (self.hitSpots == 0 && self.hitsLeft == 0)) &&
                     (self.phase != BuildPhase::Hit || self.hitsLeft > 0) &&
                     (self.hitsLeft == 0 || ((self.hitSpots >> self.hitSpot) & 1U) != 0));
            ar.value(self.repair);
            ar.check(!self.repair || (house && hitting && !self.site.empty() && self.housePlan.empty()));
            ar.value(self.tile.x);
            ar.value(self.tile.y);
            ar.value(self.step);
            ar.value(self.wareDemand);
            const std::uint8_t waitStep = fieldWorkWaitStep(self.kind);
            ar.check(fieldWork
                         ? self.step >= 1 && self.step <= fieldWorkSteps(self.kind) &&
                               self.wareDemand == (waitStep != 0 && self.step >= 2 && self.step <= waitStep)
                         : self.step == 0 && !self.wareDemand && self.tile == TilePos{});
            ar.value(self.wareInTransit);
            ar.check(!self.wareInTransit || self.wareDemand);
        }
    };
    // A hungry citizen's or recruit's inn visit (economy-g4-people.md I1-I9, ADR-0020 §9). Saved, so values
    // are only ever appended.
    enum class EatPhase : std::uint8_t {
        Walk,  // out of its house if inside, then to the tile below the inn's entrance
        Enter, // stepping in; inside, it takes a free slot or leaves (I7)
        Eat,   // inside, holding eater slot `slot`; the meal's end follows from the slot (I5)
        Leave, // the slot freed, steps out in the next update that finds the door free
    };
    struct EatTask {
        EntityId<House> inn = {};
        EatPhase phase = EatPhase::Walk;
        std::uint8_t slot = 0;
        std::uint8_t mealsEaten = 0;

        friend bool operator==(const EatTask&, const EatTask&) = default;
        template <class Ar, class Self> static void visit(Ar& ar, Self& self) {
            EntityId<House>::visit(ar, self.inn);
            ar.value(self.phase);
            ar.check(self.phase <= EatPhase::Leave && !self.inn.empty());
            ar.value(self.slot);
            ar.value(self.mealsEaten);
            ar.check(self.phase == EatPhase::Eat
                         ? self.mealsEaten > 0
                         : self.slot == 0 && (self.phase == EatPhase::Leave || self.mealsEaten == 0));
        }
    };
    // A hungry citizen's or recruit's walk out of its home and back while no inn is in reach
    // (economy-g4-people.md I8, ADR-0020). Saved, so values are only ever appended.
    enum class HungryPhase : std::uint8_t {
        Stay1, // inside for ticksLeft ticks, then steps out, again while its door is blocked
        Out,   // stepping out of its home
        Stand, // outside for ticksLeft ticks
        In,    // to the tile below its home's door and in, again while the entrance is held
        Stay2, // inside for ticksLeft ticks, then checks hunger and the inns again
    };
    struct HungryWalkTask {
        HungryPhase phase = HungryPhase::Stay1;
        std::uint16_t ticksLeft = 0;

        friend bool operator==(const HungryWalkTask&, const HungryWalkTask&) = default;
        template <class Ar, class Self> static void visit(Ar& ar, Self& self) {
            ar.value(self.phase);
            ar.check(self.phase <= HungryPhase::Stay2);
            ar.value(self.ticksLeft);
        }
    };
    using UnitTask = std::variant<NoTask, VanishTask, MemberOrderTask, DieTask, GoHomeTask, WorkTask,
                                  DeliverTask, BuildTask, EatTask, HungryWalkTask>;

    // The bubble over a citizen (KaM Remake TKMUnitThought). Saved, so values are only ever appended.
    enum class UnitThought : std::uint8_t {
        None,
        Quest, // "?": homeless (W4)
        Home,  // walking home (W7)
        Build, // G2 build tasks
        Stone,
        Wood,
        Eat,   // never stored: shownThought reads it from the condition (T1)
        Death, // never stored, as Eat
    };

    // Animation loop (data::UnitAction) an action draws from.
    [[nodiscard]] constexpr data::UnitAction animationOf(const StayAction& action) noexcept {
        return action.anim;
    }
    [[nodiscard]] constexpr data::UnitAction animationOf(const WalkAction& /*action*/) noexcept {
        return data::UnitAction::Walk;
    }
    [[nodiscard]] constexpr data::UnitAction animationOf(const SteerAction& /*action*/) noexcept {
        return data::UnitAction::Walk;
    }
    [[nodiscard]] constexpr data::UnitAction animationOf(const FightAction& /*action*/) noexcept {
        return data::UnitAction::Work;
    }
    [[nodiscard]] constexpr data::UnitAction animationOf(const AbandonWalkAction& /*action*/) noexcept {
        return data::UnitAction::Walk;
    }
    // KaM Remake: the row's wait stands in Walk's still frame, the run uses Special and the last tile, walked
    // (tilesRun == stamina once its step started), Walk again.
    [[nodiscard]] constexpr data::UnitAction animationOf(const StormAction& action) noexcept {
        return action.delayLeft == 0 && action.tilesRun < action.stamina ? data::UnitAction::Special
                                                                         : data::UnitAction::Walk;
    }
    [[nodiscard]] inline data::UnitAction animationOf(const UnitAction& action) noexcept {
        return std::visit([](const auto& a) { return animationOf(a); }, action);
    }

    namespace detail {

        template <class Variant, std::size_t... I>
        void emplaceAlternative(Variant& variant, std::size_t index, std::index_sequence<I...> /*all*/) {
            static_cast<void>(((index == I ? (variant.template emplace<I>(), true) : false) || ...));
        }

        // Saves the alternative index as a u8, then the alternative.
        template <class Ar, class Variant> void visitVariant(Ar& ar, Variant& variant) {
            using Plain = std::remove_const_t<Variant>;
            constexpr std::size_t kSize = std::variant_size_v<Plain>;
            static_assert(kSize <= 256);
            auto index = static_cast<std::uint8_t>(variant.index());
            ar.value(index);
            if constexpr (Ar::kLoading) {
                ar.check(index < kSize);
                if (!ar.ok()) {
                    return;
                }
                emplaceAlternative(variant, index, std::make_index_sequence<kSize>{});
            }
            std::visit(
                [&ar](auto& alternative) {
                    std::remove_cvref_t<decltype(alternative)>::visit(ar, alternative);
                },
                variant);
        }

    }

    // A person or an animal (ADR-0008 point 2). Enters the world only through World::insertUnit or
    // World::insertGroup.
    //
    // A step between tiles (ADR-0009 pkt 1): standing, next == tile and step == stepTotal == 0; stepping,
    // next is a neighbour of tile and 1 <= step <= stepTotal, or step == 0 after an animal turned back along
    // the diagonal it had just walked and only reserved the tile, not yet the vertex (ADR-0009 pkt 9,
    // deviations.md #14). Between ticks step == stepTotal
    // means the unit has reached next but its next update has not processed the arrival yet: tile still holds
    // the node it left, so the diagonal vertex stays in use until then.
    struct Unit {
        UnitType type{};
        std::uint8_t owner = 0; // player index below kMaxPlayers, or kNatureOwner
        TilePos tile;           // the node last processed
        TilePos next;           // the reserved tile: what UnitOccupancy holds
        std::uint16_t step = 0;
        std::uint16_t stepTotal = 0; // ticks of the current step, fixed when it starts
        bool exchanging = false;     // swapping tiles with another unit until the step ends
        Direction direction = Direction::N;
        // Step of the current action's animation loop; state, because it follows the action history. Starts
        // at the type's still frame for `direction`, so units placed together do not animate in lockstep.
        std::uint32_t animStep = 0;
        std::int32_t condition = 0; // ticks until hunger
        std::int16_t hitPoints = 0;
        std::uint8_t fishCount = 0;
        EntityId<Group> group; // empty, or the group whose members list this unit
        UnitAction action;
        UnitTask task;
        // Base tick of the regeneration phase (ADR-0011 pkt 9): set by insertion and by a hit at full hit
        // points, so a later hit does not shift the phase.
        std::uint32_t hpRegenFrom = 0;
        // ADR-0011 pkt 6: the tick of the unit's last shot, 0 before any. On the unit, not its order task,
        // so it outlives the order: a shooter entering a fight reloads on from it.
        std::uint32_t lastShotTick = 0;
        // The house the unit works in, empty = none. Written only by World::assignWorker/releaseWorker, which
        // keep house.worker == u <=> u.home == house.
        EntityId<House> home;
        // Inside a house: holds no tile, is not drawn and is not seen by combat. Written only by the World's
        // entry (enterHouse, finishEntry), leaveHouse and standOutside.
        bool insideHouse = false;
        // The house the unit is stepping into or is inside, any house, not only its home; empty = none.
        // Written by the same functions as insideHouse and by destroyHouse.
        EntityId<House> insideOf;
        UnitThought thought = UnitThought::None;
        // The tick in each decay period at which condition drops (economy-g4-people.md C1, S8): the creation
        // tick mod UnitRules::decayPeriod, a graduate's training start's. World checks the range.
        std::uint8_t conditionPhase = 0;
        // A warrior the barracks equipped (economy-g4-people.md B6): still group-less, he becomes a new
        // one-man group on the street tile his exit reaches. Cleared there.
        bool joinsGroupOnExit = false;
        // The barracks that equipped him, set and cleared with joinsGroupOnExit: his exit clears insideOf
        // before the new group looks up the rally point (B7). It may die meanwhile, so only a living one
        // counts.
        EntityId<House> equippedIn;
        // ADR-0020 F2: the Feed order asked food for this warrior and none was handed over yet; World keeps
        // it consistent with World::foodDemands(). Travels with the warrior on a split or merge (F7).
        bool foodRequested = false;
        // ADR-0020 §10: ticks a serf still stays after handing food to a warrior, its record closed; not a
        // free carrier meanwhile (World::isFreeCarrier). Then it goes to eat if hungry, else it is free.
        std::uint8_t deliveryHold = 0;

        friend bool operator==(const Unit&, const Unit&) = default;

        [[nodiscard]] bool isStepping() const noexcept { return next != tile; }

        // KaM Remake Action.Locked: busy at its spot, so walkers go around it instead of waiting for it to
        // move (interaction row 6, the pathfinder's avoid mode): a locked stay or fight, or a storm run.
        [[nodiscard]] bool isBusy() const noexcept {
            if (std::holds_alternative<StormAction>(action)) {
                return true;
            }
            if (const auto* fight = std::get_if<FightAction>(&action)) {
                return fight->locked;
            }
            const auto* stay = std::get_if<StayAction>(&action);
            return stay != nullptr && stay->locked;
        }

        // The tile the unit counts as standing on for sight, ranges and the like: KaM Remake's
        // PositionRound, the nearer of tile and next, next on a tie.
        [[nodiscard]] TilePos logicalTile() const noexcept {
            return 2 * std::uint32_t{step} >= std::uint32_t{stepTotal} ? next : tile;
        }

        // Archive description (core/archive.hpp). Type, owner, tile, next, the step and group are checked
        // by World. The step fields follow the group, so the record's earlier offsets stay put.
        template <class Ar, class Self> static void visit(Ar& ar, Self& self) {
            ar.value(self.type);
            ar.value(self.owner);
            ar.value(self.tile.x);
            ar.value(self.tile.y);
            ar.value(self.direction);
            ar.check(static_cast<std::int32_t>(self.direction) < kDirectionCount);
            ar.value(self.animStep);
            ar.value(self.condition);
            ar.value(self.hitPoints);
            ar.value(self.fishCount);
            EntityId<Group>::visit(ar, self.group);
            ar.value(self.next.x);
            ar.value(self.next.y);
            ar.value(self.step);
            ar.value(self.stepTotal);
            ar.value(self.exchanging);
            detail::visitVariant(ar, self.action);
            detail::visitVariant(ar, self.task);
            ar.value(self.hpRegenFrom);
            ar.value(self.lastShotTick);
            EntityId<House>::visit(ar, self.home);
            ar.value(self.insideHouse);
            ar.value(self.thought);
            ar.check(self.thought <= UnitThought::Wood);
            EntityId<House>::visit(ar, self.insideOf);
            ar.value(self.conditionPhase);
            ar.value(self.joinsGroupOnExit);
            EntityId<House>::visit(ar, self.equippedIn);
            ar.check(self.joinsGroupOnExit || self.equippedIn.empty());
            ar.value(self.foodRequested);
            ar.value(self.deliveryHold);
            ar.check(self.deliveryHold <= kDeliveryStayTicks);
            ar.check(self.deliveryHold == 0 || std::holds_alternative<NoTask>(self.task) ||
                     std::holds_alternative<DieTask>(self.task) ||
                     std::holds_alternative<VanishTask>(self.task));
        }
    };

    // Whether the unit is dying or dead (ADR-0011 pkt 1): it has left its group and takes no part in fights.
    [[nodiscard]] inline bool isDeadOrDying(const Unit& unit) noexcept {
        return std::holds_alternative<DieTask>(unit.task) || std::holds_alternative<VanishTask>(unit.task);
    }

    // Whether the unit is an animal. The owner decides, not the type's kind: the importer gives animals the
    // nature owner by their kind, and tests build animals from any type that way.
    [[nodiscard]] inline bool isAnimal(const Unit& unit) noexcept {
        return unit.owner == kNatureOwner;
    }

    // The bubble drawn over a unit (economy-g4-people.md T1): hunger and death come from its condition, so
    // they are read here rather than stored. None while dying and for animals, which have no condition (C1).
    [[nodiscard]] inline UnitThought shownThought(const Unit& unit, const data::UnitRules& rules) noexcept {
        if (isAnimal(unit) || isDeadOrDying(unit)) {
            return UnitThought::None;
        }
        if (unit.condition <= rules.deathThoughtAtMost) {
            return UnitThought::Death;
        }
        if (unit.condition < rules.hungryBelow &&
            (unit.thought == UnitThought::None || unit.thought == UnitThought::Quest)) {
            return UnitThought::Eat;
        }
        return unit.thought;
    }

    // C2: maxCondition * (startPermille +- startSpreadPermille) / 1000, rounded, drawn from the
    // StartCondition stream of (seed, subject, nonce). Pure, so the mission importer draws it before any unit
    // exists; the school and barracks pass the unit slot and the tick.
    [[nodiscard]] std::int32_t startCondition(std::uint64_t seed, std::uint32_t subject, std::uint32_t nonce,
                                              const data::UnitRules& rules) noexcept;

}
