#pragma once

#include <kr/sim/direction.hpp>
#include <kr/sim/entity_id.hpp>
#include <kr/sim/house.hpp>
#include <kr/sim/plan_kind.hpp>
#include <kr/sim/terrain_kind.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <variant>

namespace kr::sim {

    struct Group;
    struct House;
    struct Unit;

    // Terrain-edit commands (ADR-0002, point 3: the only way to change sim state from outside). Coordinates
    // are vertex coordinates. A command with a vertex outside the map or a value outside its range is
    // ignored.

    struct SetVertexHeight {
        std::int32_t x = 0;
        std::int32_t y = 0;
        std::uint8_t height = 0; // 0..Terrain::kMaxHeight
    };

    // The result is clamped to 0..Terrain::kMaxHeight.
    struct AdjustVertexHeight {
        std::int32_t x = 0;
        std::int32_t y = 0;
        std::int32_t delta = 0;
    };

    struct SetVertexKind {
        std::int32_t x = 0;
        std::int32_t y = 0;
        TerrainKind kind = TerrainKind::Grass;
    };

    // Group orders of a player or AI hand (ADR-0009 pkt 6-7, movement review §9.3), run as
    // World::orderGroupWalk, orderGroupHalt and orderGroupFormation. The issuing hand comes with the command
    // (World::enqueue), and the order source from that hand's controller, never from the command.
    struct OrderGroupWalk {
        EntityId<Group> group;
        TilePos tile;                       // a vertex of the map
        std::optional<Direction> direction; // none: keep the group's direction

        friend bool operator==(const OrderGroupWalk&, const OrderGroupWalk&) = default;
    };

    struct OrderGroupHalt {
        EntityId<Group> group;
    };

    struct OrderGroupFormation {
        EntityId<Group> group;
        std::int8_t turnSteps = 0; // x 45 degrees clockwise
        std::int16_t rowDelta = 0; // change of units per row
    };

    // Attack of an enemy unit (ADR-0011 pkt 12, 15), run as World::orderGroupAttackUnit.
    struct OrderGroupAttackUnit {
        EntityId<Group> group;
        EntityId<Unit> target;
    };

    // Attack of an enemy house (ADR-0011 pkt 13), run as World::orderGroupAttackHouse.
    struct OrderGroupAttackHouse {
        EntityId<Group> group;
        EntityId<House> house;
    };

    // Storm of a melee group straight ahead (ADR-0011 pkt 14), run as World::orderGroupStorm.
    struct OrderGroupStorm {
        EntityId<Group> group;
    };

    // Plan commands of a hand (ADR-0018 points 3, 13; economy-g2-construction.md P12, P14), run as
    // World::placeHousePlan, removeHousePlan, addFieldPlan and removeFieldPlan with the issuing hand.
    struct PlaceHousePlan {
        std::uint8_t type = 0; // house type id
        std::int32_t x = 0;    // the house position, as House's
        std::int32_t y = 0;
    };

    // Removes the hand's house plan whose footprint covers `tile`.
    struct RemoveHousePlan {
        TilePos tile;
    };

    // Road, Corn or Wine.
    struct AddFieldPlan {
        PlanKind kind = PlanKind::Road;
        TilePos tile;
    };

    struct RemoveFieldPlan {
        TilePos tile;
    };

    // Turns the repair of the hand's house on or off (economy-g2-construction.md R1, X1), run as
    // World::setRepair; another hand's or a dead house drops it.
    struct SetRepair {
        EntityId<House> house;
        bool on = false;
    };

    // Destroys the hand's house or site (economy-g2-construction.md R3, P14), run as World::demolishHouse;
    // another hand's or a dead house drops it.
    struct DemolishHouse {
        EntityId<House> house;
    };

    // Adds `delta` to the order of output slot `slot` of the hand's house, clamped to 0..kMaxWareOrder
    // (ADR-0019 §5, economy-g3-production.md O7), run as World::setWareOrder; another hand's or a dead
    // house, a type without orders or a slot past its outputs drops it.
    struct SetWareOrder {
        EntityId<House> house;
        std::uint8_t slot = 0;
        std::int16_t delta = 0;
    };
    // economy-g4-people.md S2: `count` units of `unitType` into the school's first free waiting slots.
    // `moveTo` (0 none, 1 slot 0, 2 slot 1) then moves the added unit as SchoolMove does, only with
    // `count` 1.
    struct SchoolEnqueue {
        EntityId<House> house;
        std::uint8_t unitType = 0;
        std::uint8_t count = 0;
        std::uint8_t moveTo = 0;
    };
    // economy-g4-people.md S3: empties school queue slot `slot` (0 cancels the training), with `andFollowing`
    // every slot after it too; the waiting slots above close the gap. An empty slot drops it.
    struct SchoolRemove {
        EntityId<House> house;
        std::uint8_t slot = 0;
        bool andFollowing = false;
    };
    // economy-g4-people.md S5: moves waiting slot `from` (1..5) to the lower slot `to`. Slot 0 cancels the
    // current training and starts the moved unit, unless slot 0 is empty or holds the same type: then slot 1.
    struct SchoolMove {
        EntityId<House> house;
        std::uint8_t from = 0;
        std::uint8_t to = 0;
    };

    enum class UnitType : std::uint8_t; // unit.hpp

    // The page whose chosen unit type SetUnitChoice sets; one choice of each per hand.
    enum class UnitChooser : std::uint8_t { School, Barracks };
    inline constexpr std::size_t kUnitChooserCount = 2;

    // economy-g4-people.md X1: the unit type the hand's school or barracks page shows, run as
    // World::apply; a type outside the school type's `trains` (School) or the barracks type's `equips`
    // (Barracks) list drops it. Per hand, so no house is named.
    struct SetUnitChoice {
        UnitChooser building = UnitChooser::School;
        UnitType unitType{};
    };

    // economy-g4-people.md B5: the barracks equips up to `count` (clamped to 100) warriors of `unitType`,
    // each from its first recruit and one of every cost ware, stopping at the first that cannot be paid.
    struct EquipWarriors {
        EntityId<House> house;
        std::uint8_t unitType = 0;
        std::uint8_t count = 0;
    };

    // economy-g4-people.md B7: the barracks' new groups walk to `tile`; the tile below the entrance unsets
    // the point. Refused unless a walk from the door reaches the tile.
    struct SetRallyPoint {
        EntityId<House> house;
        TilePos tile;
    };

    // ADR-0020 F2: every member below the feed threshold without a pending request asks for one piece of
    // food; a repeat adds nothing for members still waiting. `hungryOnly` narrows it to the members at or
    // below the hunger threshold (KaM Remake's OrderFood aHungryOnly, which its AI sends while it builds).
    // A player order clears the group's offenders, an AI hand's does not (KM_AIGeneral: it may be
    // following an attacker).
    struct OrderGroupFeed {
        EntityId<Group> group;
        bool hungryOnly = false;
    };

    // The side of a market trade SetMarketWares sets: the ware traded away or the ware bought.
    enum class MarketSide : std::uint8_t { From, To };

    // economy-g5-market-panel.md M6: sets side `side` of the hand's complete market to `ware` (a ware id, or
    // kNoWare to unset it) and unsets the same ware on the other side. Dropped while trades are left.
    struct SetMarketWares {
        EntityId<House> house;
        MarketSide side = MarketSide::From;
        std::uint8_t ware = 0;
    };
    // economy-g5-market-panel.md M7, M9: adds `delta` to the trades the market has still to do, clamped to
    // 0..kMaxMarketAmount, then trades what its stock pays for. Dropped unless both wares are set.
    struct SetMarketAmount {
        EntityId<House> house;
        std::int16_t delta = 0;
    };
    // economy-g5-market-panel.md D2: the hand's complete house of a type that accepts wares changes to
    // `mode` kDeliveryModeDelay ticks later; a second command restarts the wait.
    struct SetDeliveryMode {
        EntityId<House> house;
        DeliveryMode mode = DeliveryMode::Delivery;
    };
    // economy-g5-market-panel.md D8: the hand's complete store or barracks accepts `ware` (or every ware it
    // takes with `all`) from the command's tick on, or refuses it. A barracks takes only arms wares. The
    // hand's complete armor workshop (a type with inputToggle) flags one of its inputs, never `all`.
    // Absolute, not a toggle, so a stale panel cannot invert it.
    struct SetHouseAccept {
        EntityId<House> house;
        std::uint8_t ware = 0;
        bool accept = true;
        bool all = false;
    };
    // economy-g5-market-panel.md D7, D8: the hand's complete barracks lets recruits in from the command's
    // tick on, or turns them away (recruits already inside stay). Absolute, like SetHouseAccept.
    struct SetBarracksRecruitAccept {
        EntityId<House> house;
        bool accept = true;
    };
    // economy-g5-market-panel.md R2: the hand's distribution value of slot `house` of row `ware` of
    // World::wareDistribution() becomes `value`; a slot outside the table or a value above
    // data::kMaxDistribution is dropped. Every house of the hand asks anew in the same call.
    struct SetWareDistribution {
        std::uint8_t ware = 0;
        std::uint8_t house = 0;
        std::uint8_t value = 0;
    };
    // economy-g5-market-panel.md D9: toggles House::closedForWorker of the hand's complete house whose type
    // has a worker (not the barracks); the worker search skips a closed house.
    struct SetClosedForWorker {
        EntityId<House> house;
    };
    // economy-g5-market-panel.md D5, D8: the hand's complete store or barracks lets `ware` (or every ware
    // it takes with `all`) out in a TakeOut evacuation from the command's tick on, or keeps it in. A
    // barracks takes only arms wares. Absolute, like SetHouseAccept.
    struct SetHouseTakeOut {
        EntityId<House> house;
        std::uint8_t ware = 0;
        bool allow = true;
        bool all = false;
    };
    // economy-g5-market-panel.md P10: the hand's complete woodcutter (field work with Chop and Plant) works
    // in `mode` from its worker's next plan on; a running action is not interrupted. A switch to FellOnly or
    // PlantOnly clears its exhausted state, so the message can come again.
    struct SetWoodcutterMode {
        EntityId<House> house;
        WoodcutterMode mode = WoodcutterMode::PlantAndFell;
    };
    // ui-gaps.md section 1: the group splits in two at once; `single` splits off its last member alone.
    struct OrderGroupSplit {
        EntityId<Group> group;
        bool single = false;
    };
    // ui-gaps.md section 1: `group` joins `target` at once, its members at the end of the target's list.
    struct OrderGroupLink {
        EntityId<Group> group;
        EntityId<Group> target;
    };
    // docs/design/multiplayer.md: the player of `target` left the match. It only reports the departure
    // (HandDropped in this command's tick, so every machine shows it on the same tick); the hand keeps its
    // outcome, houses and units, because the network never decides an outcome. Only the match's host
    // issues it, with kNoHand; a target outside kMaxPlayers is dropped.
    struct HandLeft {
        std::uint8_t target = 0;
    };
    // The issuing hand gives up: a Playing hand is Lost from this command's tick on (HandLost), its houses
    // and units left in place; a hand already Won or Lost keeps its outcome. The only outcome a player
    // decides himself; it names no hand, so a peer can surrender only the hand the host stamps on it.
    struct Surrender {};
    // A loaded multiplayer save started without a player for `target`, a saved human hand. The hand stays
    // as saved, with its houses, units and outcome, and nobody gives it orders; from this command's tick on
    // every goal of another hand whose condition names `target` counts as satisfied, so the others neither
    // need to defeat an opponent who is not there nor lose through them (World::handAbsent). Only the
    // match's host issues it, with kNoHand, when the resumed match starts; a target outside kMaxPlayers or
    // an AI hand is dropped.
    struct HandAbsent {
        std::uint8_t target = 0;
    };

    // The alternative index is part of the command codec (command_codec.hpp), so alternatives are only ever
    // appended.
    using Command =
        std::variant<SetVertexHeight, AdjustVertexHeight, SetVertexKind, OrderGroupWalk, OrderGroupHalt,
                     OrderGroupFormation, OrderGroupAttackUnit, OrderGroupAttackHouse, OrderGroupStorm,
                     PlaceHousePlan, RemoveHousePlan, AddFieldPlan, RemoveFieldPlan, SetRepair, DemolishHouse,
                     SetWareOrder, SchoolEnqueue, SetUnitChoice, SchoolRemove, SchoolMove, EquipWarriors,
                     SetRallyPoint, OrderGroupFeed, SetMarketWares, SetMarketAmount, SetDeliveryMode,
                     SetHouseAccept, SetBarracksRecruitAccept, SetWareDistribution, SetClosedForWorker,
                     SetHouseTakeOut, SetWoodcutterMode, OrderGroupSplit, OrderGroupLink, HandLeft, Surrender,
                     HandAbsent>;

    // The hand of a command enqueued without one (terrain edits, the host's HandLeft and HandAbsent); no
    // player has it.
    inline constexpr std::uint8_t kNoHand = 255;

    // A command with the hand that issued it, as queued, replayed and sent in lockstep.
    struct IssuedCommand {
        std::uint8_t hand = kNoHand;
        Command command;
    };

}
