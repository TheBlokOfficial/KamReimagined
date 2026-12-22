#pragma once

#include <kr/content/original_map.hpp>
#include <kr/data/deposit_table.hpp>
#include <kr/data/json.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/sim/fog.hpp>
#include <kr/sim/terrain_kind.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace kr::content {

    // Scenario test file (tests/data/scenarios/<name>.json, ADR-0016 pkt 1, design note scenario-tests.md
    // E2): a small world written as text. The parser only checks shape and cross references between the
    // file's own ids; it never resolves names (terrain palette, house and unit type keys) and knows nothing
    // of `sim`, which is left to the translation in `game`. All coordinates are 0-based tiles; the parser
    // does not check them against the grid, the importer rejects what does not fit. Errors carry the file,
    // the JSON line and column, and in the message the JSON path ("groups[2].type") or the grid row and
    // column.

    inline constexpr int kScenarioFormat = 1;

    // A tile or object given by palette name or by original number (tile id, `mapelem.dat` record).
    struct ScenarioRef {
        std::string name;        // palette name; empty when the file gave a number
        std::uint8_t number = 0; // valid only when isNumber
        bool isNumber = false;
    };

    // What one grid character stands for. A bare palette name in the file is a legend entry with only `tile`.
    struct ScenarioLegendEntry {
        char symbol = 0;
        ScenarioRef tile;
        std::optional<std::uint8_t> height; // Remake height units, as in a .map; none: the palette's default
        std::optional<ScenarioRef> object;  // none: no object
    };

    struct ScenarioTerrain {
        std::vector<ScenarioLegendEntry> legend;
        std::vector<std::string> rows; // top to bottom, all of one length, every character is in the legend

        [[nodiscard]] std::size_t width() const noexcept { return rows.empty() ? 0 : rows.front().size(); }
        [[nodiscard]] std::size_t height() const noexcept { return rows.size(); }
        [[nodiscard]] const ScenarioLegendEntry* find(char symbol) const noexcept;
    };

    struct ScenarioPoint {
        std::uint16_t x = 0;
        std::uint16_t y = 0;
    };

    // A start lock of one house type, like BLOCK_HOUSE / RELEASE_HOUSE; `type` is a houses.json key, or
    // kAllHouses (granted only) for RELEASE_ALL_HOUSES.
    inline constexpr std::string_view kAllHouses = "all";
    enum class ScenarioLockMode : std::uint8_t { Blocked, Granted };

    struct ScenarioHouseLock {
        std::string type;
        ScenarioLockMode mode = ScenarioLockMode::Blocked;
    };

    // "Completing a house `when` sets the lock of `type`" (ADR-0026); both are houses.json keys.
    enum class ScenarioRuleMode : std::uint8_t { Default, Granted };

    struct ScenarioUnlockRule {
        std::string when;
        std::string type;
        ScenarioRuleMode mode = ScenarioRuleMode::Granted;
    };

    // A mission goal of the player, like ADD_GOAL (Victory) or ADD_LOST_GOAL (Survive): `condition` is a
    // Remake condition number of goal_sets.json, `target` the hand it is about.
    enum class ScenarioGoalKind : std::uint8_t { Victory, Survive };

    struct ScenarioGoal {
        ScenarioGoalKind kind = ScenarioGoalKind::Victory;
        std::uint8_t condition = 0;
        std::uint8_t target = 0;
    };

    struct ScenarioPlayer {
        std::uint8_t hand = 0;
        std::vector<std::uint8_t> allyOf;           // one-sided alliance, like SET_ALLIANCE
        std::vector<ScenarioHouseLock> houseLock;   // in file order; a later one wins
        std::vector<std::string> unitLock;          // unit keys the hand may not train or equip
        std::vector<std::string> tradeLock;         // ware keys the hand may not trade
        std::vector<ScenarioUnlockRule> unlockRule; // in file order
        std::vector<ScenarioGoal> goals;            // in file order
        std::optional<data::AiSetup> ai;            // a computer hand (ADR-0030), like SET_AI_PLAYER
    };

    // A house or a unit: `type` is the `key` of houses.json or units.json.
    struct ScenarioPlacement {
        std::string id; // empty: no id
        std::string type;
        std::uint8_t owner = 0;
        ScenarioPoint at; // house: entrance tile (SET_HOUSE); unit: its tile
    };

    // A ware of wares.json by `key` and an amount. The parser leaves `id` at 0; the translation in `game`
    // resolves the key and fills it, so the evaluator needs no ware table.
    struct ScenarioWareCount {
        std::string ware;
        std::uint16_t count = 0;
        std::uint8_t id = 0;
    };

    // The five age slots of a swine farm or stables, each 0..3.
    using ScenarioBeastAges = std::array<std::uint8_t, 5>;

    // A marketplace's trade: ware keys (empty: unset) and the trades left, 0..999.
    struct ScenarioMarket {
        std::string from;
        std::string to;
        std::uint16_t amount = 0;
    };

    // A house's delivery mode (economy-g5-market-panel.md D2); `game` maps it to the sim enum.
    enum class ScenarioDeliveryMode : std::uint8_t { Delivery, Closed, TakeOut };

    // A woodcutter's mode (economy-g5-market-panel.md P10); `game` maps it to the sim enum.
    enum class ScenarioWoodcutterMode : std::uint8_t { PlantAndFell, FellOnly, PlantOnly };

    struct ScenarioHouse : ScenarioPlacement {
        // Put into the house at setup: a store takes them into its stock, any other house into its input
        // slots. Never empty when given; every ware once, count >= 1.
        std::vector<ScenarioWareCount> wares;
        // Swine farm and stables only (the translation in `game` rejects it elsewhere): the initial slot
        // ages.
        std::optional<ScenarioBeastAges> beastAges;
        // Barracks only (the translation in `game` rejects it elsewhere): recruits placed inside, 1..255.
        std::optional<std::uint8_t> recruits;
        // Marketplace only (the translation in `game` rejects it elsewhere): the trade as set and the wares
        // in its In and Out.
        std::optional<ScenarioMarket> market;
        std::vector<ScenarioWareCount> marketIn;
        std::vector<ScenarioWareCount> marketOut;
        // Store and barracks only for refuse and refuseRecruits (the translation in `game` rejects them
        // elsewhere; deliveryMode needs a house that accepts wares): the starting state at placement, as if
        // the orders had run long before tick 1. deliveryMode sets the real and the pending mode.
        std::optional<ScenarioDeliveryMode> deliveryMode;
        std::vector<std::string> refuse; // ware keys put in House::notAccept
        bool refuseRecruits = false;     // House::notAcceptRecruit
    };

    struct ScenarioUnit : ScenarioPlacement {
        // Fish only (the translation in `game` rejects it on another type): the shoal size, 1..255; none: the
        // type's default, as for SET_UNIT without a fourth parameter.
        std::optional<std::uint8_t> fishCount;
        // Start condition (ticks until hunger), >= 0; the translation in `game` rejects one above the type's
        // maximum. none: the drawn default of a placed unit.
        std::optional<std::int32_t> condition;
        // The id of a house of `houses` the unit starts inside (World::placeInside: a free serf, a finished
        // house of its owner), placed at `at` first; empty: on the map.
        std::string insideHouse;
    };

    struct ScenarioGroup : ScenarioPlacement { // `at` is the leader's flag tile (SET_GROUP)
        std::uint16_t count = 1;
        std::uint16_t columns = 1;
        data::UnitDirection facing = data::UnitDirection::N;
        // All members, or one per member in placement order (then exactly `count` of them); never both. Range
        // as ScenarioUnit::condition; none and empty: the group's drawn default.
        std::optional<std::int32_t> condition;
        std::vector<std::int32_t> conditions;
    };

    // The first seven, Split and Link are group orders (`group`). Kill, HandLeft, HandAbsent and the
    // vertex edits are scenario actions (neither `group` nor `hand`). Other orders require `hand`.
    enum class ScenarioOrderKind : std::uint8_t {
        Walk,
        Halt,
        Formation,
        AttackUnit,
        AttackHouse,
        Storm,
        Feed,
        PlaceHousePlan,
        AddFieldPlan,
        RemoveHousePlan,
        RemoveFieldPlan,
        Repair,
        Demolish,
        SchoolEnqueue,
        SchoolRemove,
        SchoolMove,
        EquipWarriors,
        RallyPoint,
        SetMarketWares,
        SetMarketAmount,
        SetDeliveryMode,
        SetHouseAccept,
        SetRecruitAccept,
        SetWareDistribution,
        SetClosedForWorker,
        SetHouseTakeOut,
        SetWoodcutterMode,
        Split,
        Link,
        Kill,
        HandLeft,
        Surrender,
        HandAbsent,
        SetVertexHeight,
        AdjustVertexHeight,
        SetVertexKind
    };

    // Names in sim::PlanKind order after House.
    enum class ScenarioFieldKind : std::uint8_t { Road, Corn, Wine };

    // One order; only the fields of its kind are meaningful, the others keep their defaults.
    struct ScenarioOrder {
        std::uint32_t tick = 0;
        std::string group; // id of the issuing group, empty when the order has no group
        std::optional<std::uint8_t>
            hand; // the issuing hand of a hand order (checked against players in game)
        ScenarioOrderKind kind = ScenarioOrderKind::Halt;
        // A vertex for terrain edits, a house position for PlaceHousePlan, or a tile for the other plans
        // and RallyPoint.
        ScenarioPoint at;
        std::string houseType; // PlaceHousePlan: key of houses.json
        std::uint8_t houseTypeId =
            0; // PlaceHousePlan: the parser leaves 0, the translation in `game` fills it
        ScenarioFieldKind field = ScenarioFieldKind::Road; // AddFieldPlan
        bool on = false;                                   // Repair
        bool single = false;                               // Split: only the last member leaves
        bool hungryOnly = false;                           // Feed: only members at or below hungryBelow
        ScenarioPoint walkTo;                              // Walk
        std::optional<data::UnitDirection> facing;         // Walk: none keeps the group's direction
        std::int8_t turn = 0;                              // Formation: 45-degree steps clockwise
        std::int16_t rows = 0;                             // Formation: change of units per row
        std::string target;   // AttackUnit: id of a unit or group; Kill: id of a unit; Link: id of a group;
                              // AttackHouse, Repair, Demolish (empty when `at` names a tile) and the school
                              // orders: id of a house
        std::string unitType; // SchoolEnqueue, EquipWarriors: key of units.json
        std::uint8_t unitTypeId = 0; // SchoolEnqueue, EquipWarriors: the parser leaves 0, `game` fills it
        std::uint8_t count = 1;      // SchoolEnqueue: 1..6; EquipWarriors: 1..100
        std::optional<std::uint8_t>
            moveTo;             // SchoolEnqueue: the slot (0 or 1) the unit then moves to; needs count 1
        std::uint8_t slot = 0;  // SchoolRemove: 0..5
        bool following = false; // SchoolRemove: and every slot after it
        std::uint8_t from = 1;  // SchoolMove: waiting slot, 1..5
        std::uint8_t to = 0;    // SchoolMove: a lower slot, 0..4
        // SetMarketWares: ware keys of the sides to set, at least one (empty: that side unchanged); the
        // parser leaves the ids 0, `game` fills them.
        std::string fromWare;
        std::string toWare;
        std::uint8_t fromWareId = 0;
        std::uint8_t toWareId = 0;
        std::int16_t delta = 0; // SetMarketAmount: change of the trades left, -999..999
        ScenarioDeliveryMode mode = ScenarioDeliveryMode::Delivery;                   // SetDeliveryMode
        ScenarioWoodcutterMode woodcutterMode = ScenarioWoodcutterMode::PlantAndFell; // SetWoodcutterMode
        // SetHouseAccept: the ware is fromWare (key) and fromWareId (`game` fills it); `all` applies the flag
        // to every ware the house takes. SetRecruitAccept: accept only.
        bool accept = true;
        bool all = false;
        // SetHouseTakeOut: the ware as for SetHouseAccept; `allow` false keeps it in a TakeOut evacuation;
        // `all` as above.
        bool allow = true;
        // SetWareDistribution: the ware is fromWare and the house type houseType (keys); `game` fills `row`
        // and `slot` from the distribution table. `value` is not range-checked here, so a scenario can pin
        // the command's drop of values above the cap.
        std::uint8_t row = 0;
        std::uint8_t value = 0;
        // HandLeft: the hand whose player leaves; HandAbsent: the hand whose player is not there. 0..255, not
        // checked against players, so a scenario can pin the command's drop of a hand outside the match.
        std::uint8_t leftTarget = 0;
        std::uint8_t vertexHeight = 0;      // SetVertexHeight: absolute height in terrain units, 0..255
        std::int32_t vertexHeightDelta = 0; // AdjustVertexHeight: signed change in terrain units
        std::string vertexKind; // SetVertexKind: terrain kind name, resolved when building the scenario
        sim::TerrainKind vertexKindId = sim::TerrainKind::Grass;
    };

    // Pass conditions (ADR-0017, design note scenario-tests.md E7). The parser checks shape and that the
    // ids exist and have the kind their key names; it does not evaluate anything. A condition left as
    // none (or an empty string) was not given in the file.

    // Tiles x0..x1, y0..y1, both ends included; x0 <= x1 and y0 <= y1.
    struct ScenarioRect {
        std::uint16_t x0 = 0;
        std::uint16_t y0 = 0;
        std::uint16_t x1 = 0;
        std::uint16_t y1 = 0;
    };

    // Distance in hundredths of a tile (the sim's `*100` unit, as in combat_rules.hpp), always Euclidean
    // and compared exactly in squares, like the sim's houseGoalReached: from a house the distance of the
    // nearest of its cells, from a tile the distance to that tile. Member passes when
    // min100 <= distance <= max100; at least one bound is given.
    struct ScenarioDistance {
        std::string house; // id of a house; empty: the distance is to `tile`
        ScenarioPoint tile;
        std::optional<std::uint32_t> min100;
        std::optional<std::uint32_t> max100;
    };

    // World::canOrderWalk(group, tile) equals `allowed`: the UI's walk test by what the owner knows
    // (ADR-0029).
    struct ScenarioWalkCheck {
        ScenarioPoint tile;
        bool allowed = true;
    };

    // Conditions on every living member of a group. `alive` is the exact count of living members;
    // aliveMin / aliveMax bound it (not together with `alive`; min <= max).
    struct ScenarioGroupExpect {
        std::optional<std::uint16_t> alive;
        std::optional<std::uint16_t> aliveMin;
        std::optional<std::uint16_t> aliveMax;
        std::optional<bool> orderDone; // the group has no order running
        std::optional<bool> onSlots;   // every member stands on its formation slot and is idle
        // Group::pushbackCount (formation corrections of the current order, saturating, reset by each order)
        // is at most this.
        std::optional<std::uint16_t> pushbacksMax;
        std::optional<ScenarioRect> inside;
        std::optional<ScenarioDistance> distance;
        // Every living member has changed tile at least once since this tick (tracked from it on; at most
        // the entry's last tick).
        std::optional<std::uint32_t> movedSince;
        // At least n projectiles shot by members of the group (living or dead) are in flight.
        std::optional<std::uint16_t> projectilesMin;
        // Exactly n living members have an order they have not started yet (MemberOrderTask::pending is not
        // None); the others have started it, or have none.
        std::optional<std::uint16_t> pendingOrders;
        // Every living member's condition lies within the bounds (min <= max).
        std::optional<std::int32_t> conditionMin;
        std::optional<std::int32_t> conditionMax;
        // Every living member's foodRequested flag equals it (the Feed order asked food, none handed over
        // yet).
        std::optional<bool> foodRequested;
        std::optional<ScenarioWalkCheck> canOrderWalk;
        std::optional<std::uint8_t> unitsPerRow; // the group's formation width
        // Id of a unit or a group: the group's order is an attack on that unit, or on a member of that group.
        std::optional<std::string> attacking;
    };

    // A barracks' rally point: `set` false means none is set.
    struct ScenarioRallyExpect {
        bool set = false;
        ScenarioPoint tile;
    };

    // The thought a unit shows (sim::shownThought), in sim::UnitThought order; `game` maps it by cast.
    enum class ScenarioThought : std::uint8_t { None, Quest, Home, Build, Stone, Wood, Eat, Death };

    struct ScenarioUnitExpect {
        std::optional<bool> alive;              // false: dead or removed
        std::optional<ScenarioThought> thought; // the shown thought, a dead unit has none to show
        // The unit's condition: `condition` is exact (not together with the bounds), min <= max.
        std::optional<std::int32_t> condition;
        std::optional<std::int32_t> conditionMin;
        std::optional<std::int32_t> conditionMax;
        std::optional<ScenarioPoint> onTile;
        // The drawn position along the step in hundredths of a tile, rounded to the nearest (sim
        // unitPositionX/Y), exact; read from a corpse too, so a dying unit's body can be followed.
        std::optional<ScenarioPoint> position;
        std::optional<ScenarioRect> inside;
        std::optional<bool> insideHouse;       // the unit is inside a house (it has gone in and not come out)
        std::optional<bool> hasHome;           // the unit has a home house assigned
        std::optional<std::uint8_t> fishCount; // a shoal's exact fish count, 1..255 (a shoal at 0 is removed)
        std::optional<std::string> eatingIn;   // id of an inn; the unit occupies a seat of it
        std::optional<std::string> carrying;   // ware key the unit carries, or "none"
        std::uint8_t carryingId = 0xFF;        // filled at load; 0xFF for "none"
    };

    // The four ware conditions compare per ware; each list is non-empty when given (counts >= 0, every ware
    // once). For a house with slots they read the output or input slot that holds the ware; for a store all
    // four read its stock. Min: count >= n, Max: count <= n.
    // A house's exhaustion reason (economy-g3-production.md E1); `game` maps it to the sim enum.
    enum class ScenarioExhaustion : std::uint8_t {
        None,
        NoTrees,
        Stone,
        Coal,
        Iron,
        Gold,
        FishTooFar,
        CannotCatch
    };

    // The animation state a house shows, in sim::HouseWorkState order; `game` maps it by cast.
    enum class ScenarioWorkState : std::uint8_t { Empty, Idle, Work };

    struct ScenarioHouseExpect {
        std::optional<bool> destroyed;
        std::optional<bool> closedForWorker; // the house is closed for its worker
        std::optional<bool> hasWorker;       // a worker is assigned to the house
        std::optional<ScenarioWorkState> workState;
        // Store and barracks: the wares flagged "no take-out", exact set (an empty list: none flagged).
        std::optional<std::vector<std::string>> noTakeOut;
        std::vector<std::uint8_t> noTakeOutIds;      // filled at load from `noTakeOut`
        std::optional<ScenarioExhaustion> exhausted; // the reason the house has reported, none: none
        std::optional<std::int32_t> damageAtLeast;   // damage >= n
        std::optional<std::int32_t> damageAtMost;    // damage <= n; with damageAtLeast: min <= max
        std::vector<ScenarioWareCount> outputMin;
        std::vector<ScenarioWareCount> outputMax;
        std::vector<ScenarioWareCount> inputMin;
        std::vector<ScenarioWareCount> inputMax;
        std::optional<ScenarioBeastAges> beastAges; // swine farm and stables: the slot ages, exact match
        // School: the unit types in the waiting slots 1..5 in order, exact match (an empty list: none wait).
        std::optional<std::vector<std::string>> schoolQueue;
        std::vector<std::uint8_t> schoolQueueIds; // filled at load from `schoolQueue`
        // School: the unit type in slot 0 ("none": the slot is empty, stored as an empty key).
        std::optional<std::string> training;
        std::uint8_t trainingId = 0xFF;        // filled at load; 0xFF (sim::kNoTrainee) for none
        std::optional<std::uint16_t> recruits; // barracks: the recruits inside (House::recruits.size())
        std::optional<std::uint8_t> eaters;    // inn: the occupied seats (0 for any other house)
        // Marketplace: the count of each ware in In (stock) and Out, exact match.
        std::vector<ScenarioWareCount> marketIn;
        std::vector<ScenarioWareCount> marketOut;
        std::optional<ScenarioDeliveryMode> deliveryMode;     // the real mode
        std::optional<ScenarioDeliveryMode> pendingMode;      // the mode waiting for its flip
        std::optional<ScenarioWoodcutterMode> woodcutterMode; // House::woodcutterMode
        std::optional<ScenarioRallyExpect> rallyPoint;        // barracks: House::rallyPoint, exact
    };

    // Counts over the tiles of `rect`. A tree is a tile holding a growing or full tree, a sapling included
    // and a stump not; a sapling is a tile holding a freshly planted tree. Min <= Max for each pair.
    struct ScenarioAreaExpect {
        ScenarioRect rect;
        std::optional<std::uint32_t> treesMin;
        std::optional<std::uint32_t> treesMax;
        std::optional<std::uint32_t> saplingsMin;
        std::optional<std::uint32_t> saplingsMax;
    };

    // The names of the tile conditions' values; `game` maps them to the sim enums (data does not see sim).
    enum class ScenarioOverlay : std::uint8_t { None, Dig1, Dig2, Dig3, Dig4, Road, WineSoil };
    enum class ScenarioLock : std::uint8_t { None, House, Fenced, Digged, RoadWork, FieldWork };
    enum class ScenarioField : std::uint8_t { None, Corn, Wine };
    enum class ScenarioHouseState : std::uint8_t { None, Fenced, Wood, Stone, Done };
    enum class ScenarioPlan : std::uint8_t { None, House, Road, Corn, Wine };
    // The mines the tile is good for; the values are the sim mine-site bits.
    enum class ScenarioMineSite : std::uint8_t { None, Iron, Gold, Both };

    // The state of one tile. houseState and the progress and health bounds read the house covering the tile
    // (none, or a failure for the bounds, when no house stands there); fieldStage fails without a field;
    // plan: Plan::None means no plan of any kind, another value that a plan of that kind is on the tile.
    // Min <= Max for each pair. deposit: none, or a deposit (an exhausted one has stage 0). kind: the terrain
    // kind name of the tile's top-left vertex (terrain_kinds.json, e.g. "tkStone"); the file parser keeps the
    // name and `game` resolves it to kindId at load, as for ware ids.
    struct ScenarioDepositExpect {
        bool none = true;
        data::Deposit deposit; // meaningful only when !none
    };

    struct ScenarioTileExpect {
        ScenarioPoint tile;
        std::optional<ScenarioDepositExpect> deposit;
        std::optional<std::string> kind;
        std::uint8_t kindId = 0; // filled at load from `kind`
        std::optional<ScenarioOverlay> overlay;
        std::optional<ScenarioLock> lock;
        std::optional<ScenarioMineSite> mineSite;
        std::optional<ScenarioField> field;
        std::optional<std::uint8_t> fieldStage;
        std::optional<std::uint8_t> fieldAge; // fails without a field, like fieldStage
        std::optional<std::uint8_t> object;
        std::optional<ScenarioHouseState> houseState;
        std::optional<std::int32_t> progressMin;
        std::optional<std::int32_t> progressMax;
        std::optional<std::int32_t> healthMin;
        std::optional<std::int32_t> healthMax;
        std::optional<ScenarioPlan> plan;
        // Whether the tile is passable for walk, wolf, fish and crab, indexed by sim::Passability.
        std::array<std::optional<bool>, 4> passable{};
        // Fog (ADR-0029), read through the fog of `forHand` (default 0); `hand` names the hand subject.
        std::uint8_t forHand = 0;
        std::optional<bool> explored;
        std::optional<bool> visible;
        // Whether `forHand` remembers another hand's house covering the tile (FogState::seenHouses).
        std::optional<bool> seenHouse;
        // Memory of tile looks (FogState::seenTiles) for `forHand`: whether it holds an entry for the tile,
        // and the object and overlay it reads there (World::seenTile: the entry, else the live look).
        std::optional<bool> remembered;
        std::optional<std::uint8_t> seenObject;
        std::optional<ScenarioOverlay> seenOverlay;
        // The height (0..255) and terrain kind name `forHand` reads at the tile's top-left vertex
        // (World::seenVertex: its remembered entry, else the live vertex); the kind resolves like `kind`.
        std::optional<std::uint8_t> seenHeight;
        std::optional<std::string> seenVertexKind;
        std::uint8_t seenVertexKindId = 0; // filled at load from `seenVertexKind`
    };

    enum class ScenarioTimeKind : std::uint8_t {
        At,    // the condition holds at tick `tick`
        By,    // it holds at some tick <= `tick` (a deadline)
        During // it holds at every tick of [tick, lastTick]
    };

    // Counts of the living units (subject `units`) or groups (subject `groups`) of one unit type, by owner
    // and area when given. A group is of the type of its first living member, lies in `in` when that member's
    // tile does, and is counted while it has a living member. At least one of min and max; min <= max.
    // conditionMin/conditionMax and thought narrow the count further (for a group: its first living member).
    struct ScenarioCountExpect {
        std::string type;        // key of units.json
        std::uint8_t typeId = 0; // filled at load from `type`
        std::optional<std::uint8_t> owner;
        std::optional<ScenarioRect> in;
        std::optional<std::int32_t> conditionMin;
        std::optional<std::int32_t> conditionMax;
        std::optional<ScenarioThought> thought;
        std::optional<std::uint32_t> min;
        std::optional<std::uint32_t> max;
    };

    // One type's statistics counters (subject `hand`); only the given ones are compared, exactly. Houses
    // read quantity, wip and open, units quantity and training. `game` fills typeId from `type`.
    struct ScenarioStatCount {
        std::string type; // key of houses.json or units.json
        std::uint8_t typeId = 0;
        std::optional<std::uint16_t> quantity;
        std::optional<std::uint16_t> wip;
        std::optional<std::uint16_t> open;
        std::optional<std::uint16_t> training;
    };

    // Whether a house type may be built (sim::World::houseUnlocked); `type` is a houses.json key.
    struct ScenarioUnlockedExpect {
        std::string type;
        std::uint8_t typeId = 0;
        bool unlocked = false;
    };

    // The outcome of a hand (sim::HandOutcome, in the same order); None is still playing.
    enum class ScenarioOutcome : std::uint8_t { None, Won, Lost };

    // The counters of one hand (sim::HandStats): statsHouses and statsUnits, in file order; houseUnlocked;
    // outcome; and the result-row counters under their HandStats names (citizensLost .. warfareProduced),
    // each an exact number.
    struct ScenarioHandExpect {
        std::uint8_t hand = 0;
        std::optional<ScenarioOutcome> outcome;
        std::optional<std::uint32_t> citizensLost;
        std::optional<std::uint32_t> warriorsLost;
        std::optional<std::uint32_t> unitsKilled;
        std::optional<std::uint32_t> citizensTrained;
        std::optional<std::uint32_t> warriorsEquipped;
        std::optional<std::uint32_t> housesBuilt;
        std::optional<std::uint32_t> housesLost;
        std::optional<std::uint32_t> housesDestroyed;
        std::optional<std::uint32_t> housesSelfDemolished;
        std::optional<std::uint32_t> warfareProduced;
        std::optional<std::uint32_t>
            chartSamples; // samples in the hand's chart history, 0 for an uncharted hand
        // The hand's message log (ADR-0031): `messageCount` its length; `message` a text index delivered at
        // or before the check tick (the log keeps every delivery, so "by" holds for any later check too).
        std::optional<std::uint32_t> messageCount;
        std::optional<std::uint16_t> message;
        // sim::TroopHungry events told to the hand from tick 0 to the check tick, an exact number.
        std::optional<std::uint32_t> troopHungryCount;
        std::vector<ScenarioStatCount> houses;
        std::vector<ScenarioStatCount> units;
        std::vector<ScenarioUnlockedExpect> unlocked;
    };

    enum class ScenarioSubjectKind : std::uint8_t { Group, Unit, House, Area, Tile, Units, Groups, Hand };

    // One `expect` entry; only the conditions of its subject kind are meaningful.
    struct ScenarioExpect {
        ScenarioTimeKind time = ScenarioTimeKind::At;
        std::uint32_t tick = 0;
        std::uint32_t lastTick = 0; // During: end of the interval, tick <= lastTick; otherwise equal to tick
        ScenarioSubjectKind subject = ScenarioSubjectKind::Group;
        std::string id; // of a group, unit or house, matching `subject`; empty for an area or a tile
        ScenarioGroupExpect group;
        ScenarioUnitExpect unit;
        ScenarioHouseExpect house;
        ScenarioAreaExpect area;
        ScenarioTileExpect tile;
        ScenarioCountExpect count; // subjects Units and Groups
        ScenarioHandExpect hand;   // subject Hand
    };

    // A bound on stand episodes: a walker that keeps its tile, next tile and step for `ticks` ticks in a
    // row has one episode, counted once when it reaches `ticks`. `ticks` >= 1, `count` >= 0.
    struct ScenarioMaxStalls {
        std::uint32_t ticks = 0;
        std::uint32_t count = 0;
    };

    // Overrides for the checks every scenario passes (E8); the defaults belong to the evaluator.
    struct ScenarioChecks {
        std::optional<std::uint32_t> stallTicks; // > 0; none: the evaluator's default
        bool stall = true;                       // false: the stall check is off (excludes stallTicks)
        // At most `count` stand episodes of at least `ticks` ticks in the whole run, over all walkers; it is
        // independent of the stall check and works with it off.
        std::optional<ScenarioMaxStalls> maxStalls;
    };

    // A field placed at setup, before tick 1, with its look derived from `age`; a tile that cannot hold the
    // field is a setup error of the importer. `kind` is Corn or Wine, never None.
    struct ScenarioFieldSetup {
        ScenarioPoint at;
        ScenarioField kind = ScenarioField::Corn;
        std::uint8_t age = 0;
        bool stubble = false;
    };

    struct ScenarioFile {
        std::string description;
        std::uint64_t seed = 0;
        std::uint8_t localHand = 0;
        DefaultGoals defaultGoals = DefaultGoals::None; // the mission flags' default goals (OriginalMap)
        sim::FogMode fog = sim::FogMode::Classic;       // ADR-0029; a file without the header is classic
        bool exploredAll =
            false; // "explored": "all", every player's `!CLEAR_UP` of the whole map (ADR-0029 S7)
        ScenarioTerrain terrain;
        std::vector<ScenarioPoint> roads;       // tiles laid with a road before the houses are placed
        std::vector<ScenarioFieldSetup> fields; // in file order
        std::vector<ScenarioPlayer> players;
        std::vector<ScenarioHouse> houses;
        std::vector<ScenarioUnit> units;
        std::vector<ScenarioGroup> groups;
        std::vector<data::MissionEvent> events; // "events": the mission events file's rules (ADR-0031)
        std::vector<ScenarioOrder> orders;      // in file order, ticks never decrease
        std::vector<ScenarioExpect> expect;     // in file order
        ScenarioChecks checks;
        bool slow = false;    // runs longer than about a second: the evaluator tags it [slow]
        std::string knownBug; // non-empty: the scenario reproduces this open bug
        // Ticks (strictly increasing, each at least 1) at which the test saves the world, loads it and checks
        // that the loaded run ends as the continuous one.
        std::vector<std::uint32_t> saveAt;
    };

    struct ScenarioResult {
        ScenarioFile scenario; // meaningful only when ok()
        data::JsonError error;

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    [[nodiscard]] ScenarioResult parseScenario(std::string_view json);

    // Reads `path` from disk and parses it; the error's `file` is set to the path.
    [[nodiscard]] ScenarioResult readScenario(const std::filesystem::path& path);

}
