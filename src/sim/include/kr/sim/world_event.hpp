#pragma once

#include <kr/data/combat_rules.hpp>
#include <kr/sim/direction.hpp>
#include <kr/sim/entity_id.hpp>
#include <kr/sim/house.hpp>
#include <kr/sim/plan_kind.hpp>
#include <kr/sim/unit.hpp>
#include <kr/sim/walk_connect.hpp>

#include <cstdint>
#include <variant>

namespace kr::sim {

    struct Group;

    // Events of one tick for the presentation (ADR-0011 pkt 15): output, not state, so never saved or hashed.
    // Alternatives are only appended, so consumers keep their indices.

    // A unit started dying, animals included; `tile` is the one its corpse holds.
    struct UnitDied {
        EntityId<Unit> unit;
        UnitType type{};
        std::uint8_t owner = 0;
        std::uint8_t killerHand = 0;
        TilePos tile;

        friend bool operator==(const UnitDied&, const UnitDied&) = default;
    };
    // A unit released its slot and tile: a corpse closed or an animal vanished.
    struct UnitRemoved {
        EntityId<Unit> unit;
        UnitType type{};
        std::uint8_t owner = 0;
        TilePos tile;

        friend bool operator==(const UnitRemoved&, const UnitRemoved&) = default;
    };
    // The last member of a group died or the group linked into another; the id still resolves until the end
    // of the tick.
    struct GroupDied {
        EntityId<Group> group;
        std::uint8_t owner = 0;

        friend bool operator==(const GroupDied&, const GroupDied&) = default;
    };
    // A melee strike, hit or miss (ADR-0011 pkt 5); `tile` is the attacker's.
    struct MeleeStrike {
        EntityId<Unit> attacker;
        bool hit = false;
        TilePos tile;

        friend bool operator==(const MeleeStrike&, const MeleeStrike&) = default;
    };
    // A ranged unit reached the aim sound step of its cycle (ADR-0011 pkt 6).
    struct RangedAim {
        EntityId<Unit> unit;
        UnitType type{};

        friend bool operator==(const RangedAim&, const RangedAim&) = default;
    };
    // A living house took damage (ADR-0011 pkt 13); `damage` is its total after the hit.
    struct HouseDamaged {
        EntityId<House> house;
        std::uint8_t owner = 0;
        std::uint8_t byHand = 0;
        std::int32_t damage = 0;

        friend bool operator==(const HouseDamaged&, const HouseDamaged&) = default;
    };
    // A house was destroyed and left no ruin (ADR-0011 pkt 13); the id still resolves until the end of the
    // tick. `tiles` is its plan rectangle, x1 and y1 exclusive, possibly reaching past the map.
    struct HouseDestroyed {
        EntityId<House> house;
        std::uint8_t type = 0;
        std::uint8_t owner = 0;
        std::uint8_t byHand = 0;
        TileRect tiles;

        friend bool operator==(const HouseDestroyed&, const HouseDestroyed&) = default;
    };
    // A melee warrior struck a house (ADR-0011 pkt 13, the strike's sound); `tile` is the attacker's.
    struct HouseStruck {
        EntityId<Unit> attacker;
        EntityId<House> house;
        TilePos tile;

        friend bool operator==(const HouseStruck&, const HouseStruck&) = default;
    };
    // A full tree was felled (economy-g1-production.md T6); `fall` is the falling animation object the
    // presentation plays over the stump.
    struct TreeFelled {
        TilePos tile;
        std::uint8_t fall = 0;

        friend bool operator==(const TreeFelled&, const TreeFelled&) = default;
    };
    // A house with a worker post had no worker for kHouseUnstaffedTicks ticks in a row
    // (economy-g1-production.md H5); repeats every kHouseUnstaffedTicks while it stays so.
    struct HouseUnstaffed {
        EntityId<House> house;
        std::uint8_t type = 0;
        std::uint8_t owner = 0;

        friend bool operator==(const HouseUnstaffed&, const HouseUnstaffed&) = default;
    };
    // A house's search found nothing, for `reason` (economy-g3-production.md E1-E3, H6 for the woodcutter).
    // Once, when its reason goes from none to a value, until a search finds the resource again.
    struct HouseExhausted {
        EntityId<House> house;
        std::uint8_t type = 0;
        std::uint8_t owner = 0;
        HouseExhaustion reason = HouseExhaustion::None;

        friend bool operator==(const HouseExhausted&, const HouseExhausted&) = default;
    };
    // An order house picked the last ordered piece: all its orders are 0 (economy-g3-production.md O6).
    // Once, until the player changes an order.
    struct WareOrderCompleted {
        EntityId<House> house;
        std::uint8_t type = 0;
        std::uint8_t owner = 0;

        friend bool operator==(const WareOrderCompleted&, const WareOrderCompleted&) = default;
    };
    // The plan commands' outcomes (ADR-0018 point 3, economy-g2-construction.md X2): a plan of `hand` was
    // placed, refused (by the placement query, P12, or a full pool) or removed. (x, y) is a house plan's
    // position or a field plan's tile; `type` is the house type id, 0 for a field plan.
    struct PlanPlaced {
        std::uint8_t hand = 0;
        PlanKind kind = PlanKind::House;
        std::int32_t x = 0;
        std::int32_t y = 0;
        std::uint8_t type = 0;

        friend bool operator==(const PlanPlaced&, const PlanPlaced&) = default;
    };
    struct PlanRejected {
        std::uint8_t hand = 0;
        PlanKind kind = PlanKind::House;
        std::int32_t x = 0;
        std::int32_t y = 0;
        std::uint8_t type = 0;

        friend bool operator==(const PlanRejected&, const PlanRejected&) = default;
    };
    struct PlanRemoved {
        std::uint8_t hand = 0;
        PlanKind kind = PlanKind::House;
        std::int32_t x = 0;
        std::int32_t y = 0;
        std::uint8_t type = 0;

        friend bool operator==(const PlanRemoved&, const PlanRemoved&) = default;
    };
    // economy-g4-people.md S2 tick E: a school's trainee came out as `unit`, inside the school.
    struct UnitTrained {
        EntityId<Unit> unit;
        EntityId<House> house;

        friend bool operator==(const UnitTrained&, const UnitTrained&) = default;
    };
    // economy-g5-market-panel.md M9: market `house` ran at least one trade (the game plays its sound).
    struct MarketTraded {
        EntityId<House> house;

        friend bool operator==(const MarketTraded&, const MarketTraded&) = default;
    };
    // ui-gaps.md section 1: `created` split off `source`, so a UI holding `source` may follow a single split.
    struct GroupSplit {
        EntityId<Group> source;
        EntityId<Group> created;
        std::uint8_t owner = 0;
        bool single = false; // a Ctrl split: one member alone in `created`

        friend bool operator==(const GroupSplit&, const GroupSplit&) = default;
    };
    // ADR-0025: `hand`'s goals decided it, in the tick the deciding condition was met; it is never judged
    // again. sim only reports it: stopping the match is the game's.
    struct HandWon {
        std::uint8_t hand = 0;

        friend bool operator==(const HandWon&, const HandWon&) = default;
    };
    struct HandLost {
        std::uint8_t hand = 0;

        friend bool operator==(const HandLost&, const HandLost&) = default;
    };
    // A DefeatHand command named `hand`: its player left the match. `defeated` when it was still Playing
    // and is Lost from this tick on; false when it had already Won or Lost and keeps that outcome.
    struct HandDropped {
        std::uint8_t hand = 0;
        bool defeated = false;

        friend bool operator==(const HandDropped&, const HandDropped&) = default;
    };
    // A shot left its shooter (ADR-0028, the launch sound); `from` is the shooter's tile, `target` the
    // landing point's, both rounded.
    struct ProjectileFired {
        data::ProjectileKind type = data::ProjectileKind::Arrow;
        TilePos from;
        TilePos target;

        friend bool operator==(const ProjectileFired&, const ProjectileFired&) = default;
    };
    // A shot is ProjectileRules::hitSoundLead ticks from landing (ADR-0028, the hit sound), whether or not it
    // will hit; a shorter flight never raises it. `target` is the landing point's tile, rounded.
    struct ProjectileNear {
        data::ProjectileKind type = data::ProjectileKind::Arrow;
        TilePos target;

        friend bool operator==(const ProjectileNear&, const ProjectileNear&) = default;
    };
    // A finished house's work animation reached a step of data::HouseEconomy::soundSteps (ADR-0028, Remake
    // TKMHouse.MakeSound); `tile` is the entrance, `step` the step mod the animation's frame count.
    struct HouseWorkSound {
        EntityId<House> house;
        TilePos tile;
        std::uint8_t type = 0;
        data::HouseAction work = data::HouseAction::Work1;
        std::uint8_t step = 0;

        friend bool operator==(const HouseWorkSound&, const HouseWorkSound&) = default;
    };
    // A unit's animated stay reached a step of UnitDefinitions::soundSteps (ADR-0028, Remake
    // TKMUnitActionStay.MakeSound); `step` is the step mod the animation's frame count.
    struct WorkerStepSound {
        EntityId<Unit> unit;
        TilePos tile;
        UnitType type{};
        data::UnitAction anim = data::UnitAction::Work;
        std::uint8_t step = 0;
        Direction direction = Direction::N;

        friend bool operator==(const WorkerStepSound&, const WorkerStepSound&) = default;
    };
    // A beast in `slot` of a finished breeding house (data::HouseEconomy::beasts) makes its noise: once every
    // 100 ticks, slot s 20 * s ticks before slot 0 (ADR-0028, Remake TKMHouseSwineStable.MakeSound); `tile`
    // is the entrance.
    struct BeastNoise {
        EntityId<House> house;
        TilePos tile;
        std::uint8_t type = 0;
        std::uint8_t slot = 0;

        friend bool operator==(const BeastNoise&, const BeastNoise&) = default;
    };
    // What of a hand was attacked, as the attack alert names it (Remake's TAttackNotification).
    enum class AlertKind : std::uint8_t { Citizens, Town, Troops };
    // `owner`'s unit or house was attacked (ADR-0028, the attack alert; Remake's UnitAttackNotification and
    // HouseAttackNotification): a melee fight's step 1, told to the warrior attacker's hand too when the
    // victim is a warrior; a shot at a unit at launch; a house damaged by a unit. `tile` is the victim's.
    struct HandAttacked {
        std::uint8_t owner = 0;
        AlertKind kind = AlertKind::Citizens;
        TilePos tile;

        friend bool operator==(const HandAttacked&, const HandAttacked&) = default;
    };
    // A mission event's message action delivered `text` (an index into the mission's .libx, resolved at
    // display time) to `hand`, a Lost hand included (ADR-0031, Remake's script ShowMsg);
    // World::messageLog keeps the record.
    struct MissionMessage {
        std::uint8_t hand = 0;
        std::uint16_t text = 0;

        friend bool operator==(const MissionMessage&, const MissionMessage&) = default;
    };
    // A unit was attacked, at the instants of HandAttacked (Remake's UnitAttackNotification, ADR-0030 S2):
    // a melee fight's step 1 and a shot at a unit at launch. When a melee victim is a warrior, a second one
    // with `reciprocal` set tells the attacker's hand about its own unit, roles swapped: `victim` is the
    // striking unit and `attacker` its opponent (Remake does not notify the script for it, ADR-0031 E5b).
    // The warrior flags carry what the AI's answer tests: a recruit shooting from a tower is no warrior.
    // `victimHand` may be kNatureOwner (a shot animal).
    struct UnitAttacked {
        EntityId<Unit> victim;
        EntityId<Unit> attacker;
        std::uint8_t victimHand = 0;
        std::uint8_t attackerHand = 0;
        bool victimWarrior = false;
        bool attackerWarrior = false;
        bool reciprocal = false;

        friend bool operator==(const UnitAttacked&, const UnitAttacked&) = default;
    };
    // `hand`'s group has a member hungry without food ordered (Remake's UpdateHungerMessage and its
    // TX_MSG_TROOP_HUNGRY): at the first hunger check that finds one, then every
    // GroupRules::hungerRepeat ticks while one stays so. Every hand gets it, a computer's too; none once
    // `hand` has Lost.
    struct TroopHungry {
        std::uint8_t hand = 0;
        EntityId<Group> group;

        friend bool operator==(const TroopHungry&, const TroopHungry&) = default;
    };
    using WorldEvent =
        std::variant<UnitDied, UnitRemoved, GroupDied, MeleeStrike, RangedAim, HouseDamaged, HouseDestroyed,
                     HouseStruck, TreeFelled, HouseUnstaffed, HouseExhausted, PlanPlaced, PlanRejected,
                     PlanRemoved, WareOrderCompleted, UnitTrained, MarketTraded, GroupSplit, HandWon,
                     HandLost, ProjectileFired, ProjectileNear, HouseWorkSound, WorkerStepSound, HandAttacked,
                     BeastNoise, MissionMessage, UnitAttacked, TroopHungry, HandDropped>;

}
