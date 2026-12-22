#pragma once

#include <kr/data/house_types.hpp>
#include <kr/data/market_ratios.hpp>
#include <kr/data/ware_distribution.hpp>
#include <kr/data/ware_types.hpp>
#include <kr/data/work_plans.hpp>
#include <kr/sim/combat_policy.hpp>
#include <kr/sim/command.hpp>
#include <kr/sim/delivery.hpp>
#include <kr/sim/direction.hpp>
#include <kr/sim/entity_id.hpp>
#include <kr/sim/event_state.hpp>
#include <kr/sim/fog.hpp>
#include <kr/sim/goal.hpp>
#include <kr/sim/group.hpp>
#include <kr/sim/group_order_gate.hpp>
#include <kr/sim/hand_stats.hpp>
#include <kr/sim/house.hpp>
#include <kr/sim/jam_meter.hpp>
#include <kr/sim/occupancy.hpp>
#include <kr/sim/passability.hpp>
#include <kr/sim/pathfinder.hpp>
#include <kr/sim/plan.hpp>
#include <kr/sim/pool.hpp>
#include <kr/sim/projectile.hpp>
#include <kr/sim/rng_domain.hpp>
#include <kr/sim/snapshot.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/terrain_dirty.hpp>
#include <kr/sim/terrain_state.hpp>
#include <kr/sim/tree_growth.hpp>
#include <kr/sim/unit.hpp>
#include <kr/sim/walk_connect.hpp>
#include <kr/sim/world_event.hpp>

#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace kr::core {
    class RandomStream;
    class StateHasher;
}

namespace kr::sim {

    enum class FieldKind : std::uint8_t { Corn, Wine };

    // One entry of the field registry (ADR-0018 point 10, economy-g2-construction.md F7): tile index
    // (row-major), the age (economy-g3-production.md F1; 255 ripe) and whether a cut corn field lies as
    // stubble. The visual stage derives from them (data::fieldStageIndex in its kind's table).
    struct FieldEntry {
        std::uint32_t tile = 0;
        FieldKind kind = FieldKind::Corn;
        std::uint8_t age = 0;
        bool stubble = false;

        friend bool operator==(const FieldEntry&, const FieldEntry&) = default;
    };

    // A growing field on tile index `tile` (economy-g3-production.md F2) ages once every kFieldGrowthPeriod
    // ticks, in the tick whose number mod the period equals tile mod the period, like a tree.
    inline constexpr std::uint32_t kFieldGrowthPeriod = 200;

    // Owns the simulation state and advances it one tick at a time. Commands enqueued between ticks are
    // applied at the end of the next tick, in enqueue order (ADR-0002, point 3); their effect is visible
    // right after tick().
    class World {
    public:
        // Far above any KaM map: a house covers at least 2 tiles plus a free ring.
        static constexpr std::uint32_t kMaxHouses = 65535;
        // Above one unit per tile of the largest map.
        static constexpr std::uint32_t kMaxUnits = 1U << 18U;
        static constexpr std::uint32_t kMaxGroups = 65535;
        // Far above the shots in flight at once: a shot lands within seconds (ADR-0011 pkt 1).
        static constexpr std::uint32_t kMaxProjectiles = 65535;
        // Above the wares that can wait in every output slot and store at once on a full map.
        static constexpr std::uint32_t kMaxDeliveries = 1U << 18U;
        // Like kMaxHouses; a field plan per tile of the largest map.
        static constexpr std::uint32_t kMaxHousePlans = 65535;
        static constexpr std::uint32_t kMaxFieldPlans = 1U << 20U;
        // The demand of a store: any ware, without a limit (economy-g1-logistics.md L6).
        static constexpr std::uint16_t kUnlimitedDemand = 0xFFFF;

        // One unit of a group for insertGroup(); members face the group's direction.
        struct MemberPlacement {
            UnitType type{};
            TilePos tile;
            std::int32_t condition = 0;
        };

        // Definitions, not state (neither saved nor hashed): `houseTypes` defines every house type this world
        // can hold, `units` every unit type, `passabilityRules` the terrain kinds and objects behind the
        // passability cache. Without them the world holds no houses or units and no tile is passable.
        // `seed` is the match seed of every random stream (ADR-0002 point 5); it is state, saved and hashed.
        // It has no default, so no caller plays every match with the same seed by omission. `treeRules`
        // (definitions) turn the tree objects of `terrain` into trees, aged by their stage (T8).
        // `houseEconomy` (definitions, by house type id) holds the slots, worker and work plan of each type;
        // a type past its end has no slots and no worker. `fieldStages` (definitions) are the corn and wine
        // stage tables the field registry's stages index; without them no field can be inserted or loaded.
        // `wares` (definitions) name the build wares, `timber` and `stone`; without them no site takes wares.
        // `marketRatios` (definitions) are the market's trade ratios; a pair with a 0 ratio (the default
        // table) does not trade, so its market commands are ignored.
        // `wareDistribution` (definitions, resolved: data::resolveWareDistribution) are the rationed (ware,
        // house type) pairs and their starting values (economy-g5-market-panel.md R1); every other pair
        // reads data::kMaxDistribution.
        World(Terrain terrain, std::uint64_t seed, data::HouseTypeTable houseTypes = {},
              UnitDefinitions units = {}, PassabilityRules passabilityRules = {}, TreeRules treeRules = {},
              std::vector<data::HouseEconomy> houseEconomy = {}, data::FieldStages fieldStages = {},
              const data::WareTable& wares = {}, data::MarketRatios marketRatios = {},
              data::WareDistribution wareDistribution = {});

        // Collected for the next tick() without an issuing hand (kNoHand): terrain edits. A group order
        // enqueued this way is rejected.
        void enqueue(const Command& command);
        // Collected for the next tick() as issued by `hand`; a command that needs a hand changes nothing when
        // `hand` is Lost as the tick runs (handOutcome). A group order runs only for a living group owned
        // by `hand` that acceptsGroupOrder() lets through for the source of the hand's controller (and with
        // the arguments orderGroupWalk() accepts); otherwise it changes nothing. Terrain edits ignore the
        // hand.
        void enqueue(std::uint8_t hand, const Command& command);

        // The commands the next tick() applies, in enqueue order: what a command log records before the tick.
        [[nodiscard]] std::span<const IssuedCommand> pendingCommands() const noexcept { return m_pending; }
        // Removes every queued HandLeft of `target` and returns whether there was one. It changes the state
        // hash, so peers in lockstep must all start from the world that results.
        bool dropPendingDepartures(std::uint8_t target);

        // Every hand starts Human. State: saved and hashed. Ignored for a hand >= kMaxPlayers or an unknown
        // controller.
        void setHandController(std::uint8_t hand, HandController controller) noexcept;
        // Human for a hand >= kMaxPlayers.
        [[nodiscard]] HandController handController(std::uint8_t hand) const noexcept;

        // Sets how `hand` sees `other`, one side only: KaM Remake's matrix may be asymmetric
        // (combat-alliances.md §3). Every pair of different hands starts Enemy, every hand Ally to itself.
        // State: saved and hashed. Ignored for hand == other (never its own enemy) or a hand >= kMaxPlayers.
        void setAlliance(std::uint8_t hand, std::uint8_t other, Alliance alliance) noexcept;
        // How `hand` sees `other`; Ally when either is not a hand below kMaxPlayers. Combat asks
        // isEnemy() (combat_policy.hpp), which also covers animals.
        [[nodiscard]] Alliance alliance(std::uint8_t hand, std::uint8_t other) const noexcept;

        // ADR-0029, before tick 1 once hands, alliances, houses and units are in place: clears the fog and
        // stamps the initial sources. Each hand keeps its own fog; hand Y also receives hand X's reveals
        // while alliance(X, Y) is Ally. State: saved and hashed.
        void startFog(FogMode mode);
        // After startFog, before tick 1: the mission's `!CLEAR_UP` (FogState::explore / exploreAll).
        void exploreFog(std::uint8_t hand, TilePos vertex, std::int32_t radius) {
            m_fog.explore(hand, vertex, radius);
        }
        void exploreFogAll(std::uint8_t hand) { m_fog.exploreAll(hand); }
        // After startFog, before tick 1: an imported AI hand's knowledge flag (FogState::setKnowsAll).
        void setFogKnowsAll(std::uint8_t hand, bool knowsAll) { m_fog.setKnowsAll(hand, knowsAll); }
        [[nodiscard]] const FogState& fog() const noexcept { return m_fog; }

        // Sets `hand`'s lock mode for house type `type` (economy-g2-construction.md K1, K4); every mode
        // starts Default. State: saved and hashed. Ignored for a hand >= kMaxPlayers, an unknown type or a
        // type >= kMaxLockableHouseTypes, or an unknown mode.
        void setHouseLock(std::uint8_t hand, std::uint8_t type, HouseLock mode) noexcept;
        // Granted for every house type of `hand` (KaM Remake ctReleaseAllHouses); ignored for a hand >=
        // kMaxPlayers.
        void releaseAllHouses(std::uint8_t hand) noexcept;
        // Whether `hand` may build house type `type` (K1): never when Blocked, always when Granted, else
        // whether it is unlocked. A type without releasedBy starts unlocked for every hand; creating a house
        // unlocks every type it releases for its owner, permanently (K3). False for a hand >= kMaxPlayers
        // or an unknown type.
        [[nodiscard]] bool houseUnlocked(std::uint8_t hand, std::uint8_t type) const noexcept;
        // `hand`'s lock mode for house type `type`, as setHouseLock and the unlock rules left it; Default for
        // a hand >= kMaxPlayers, an unknown type or a type >= kMaxLockableHouseTypes.
        [[nodiscard]] HouseLock houseLock(std::uint8_t hand, std::uint8_t type) const noexcept;
        // Adds a rule (ADR-0026): each time a house of type `when` of `hand` is completed, built or placed
        // complete, the lock of `type` becomes Granted for mode Granted, or Default if it is Blocked for mode
        // Default (a Granted lock stays). Rules only open: a Blocked mode is ignored, as is a hand >=
        // kMaxPlayers or a `when` or `type` that is unknown or >= kMaxLockableHouseTypes. A rule does not
        // look back at houses completed before it was set. State: saved and hashed.
        void setUnlockRule(std::uint8_t hand, std::uint8_t when, std::uint8_t type, HouseLock mode) noexcept;

        // Locks or allows unit type `type` for `hand`: a locked type is neither trained in the school nor
        // equipped in the barracks. Every type starts allowed. State: saved and hashed. Ignored for a hand
        // >= kMaxPlayers, an unknown type or a type >= kMaxLockableUnitTypes.
        void setUnitLock(std::uint8_t hand, std::uint8_t type, bool locked) noexcept;
        // Whether `type` is locked for `hand`; false wherever setUnitLock ignores its arguments.
        [[nodiscard]] bool unitLocked(std::uint8_t hand, std::uint8_t type) const noexcept;
        // Locks or allows the militia `hand` hires in the town hall, on top of the militia's unit lock,
        // which covers the town hall too. State: saved and hashed. Ignored for a hand >= kMaxPlayers.
        void setTownHallMilitiaLock(std::uint8_t hand, bool locked) noexcept;
        [[nodiscard]] bool townHallMilitiaLocked(std::uint8_t hand) const noexcept;
        // Locks or allows trade in ware id `ware` for `hand`: a market of the hand takes a locked ware on
        // neither side. Every ware starts allowed. State: saved and hashed. Ignored for a hand >=
        // kMaxPlayers or a ware >= kWareCount.
        void setTradeLock(std::uint8_t hand, std::uint8_t ware, bool locked) noexcept;
        // Whether trade in `ware` is locked for `hand`; false wherever setTradeLock ignores its arguments.
        [[nodiscard]] bool tradeLocked(std::uint8_t hand, std::uint8_t ware) const noexcept;

        // The unit type `hand`'s school or barracks page shows (economy-g4-people.md X1), set by
        // SetUnitChoice. Each starts as the first entry of the school type's `trains` or the barracks type's
        // `equips` list (serf, militia, as in KaM Remake), or type 0 without such a list; that start for a
        // hand >= kMaxPlayers, type 0 for an unknown chooser. State: saved and hashed.
        [[nodiscard]] UnitType unitChoice(std::uint8_t hand, UnitChooser chooser) const noexcept;

        // `hand`'s distribution value of slot `slot` of row `row` of wareDistribution() (economy-g5-market-
        // panel.md R1), set by SetWareDistribution; 0..data::kMaxDistribution, starting at the slot's
        // default. kMaxDistribution for a hand >= kMaxPlayers or a slot outside the table. State: saved and
        // hashed.
        [[nodiscard]] std::uint8_t wareDistribution(std::uint8_t hand, std::size_t row,
                                                    std::size_t slot) const noexcept;
        // R3: the most of `ware` (stock and en route together) `hand`'s house of `type` asks for: the table's
        // value for a listed pair, kMaxDistribution for any other.
        [[nodiscard]] std::uint8_t distributionCap(std::uint8_t hand, std::uint8_t ware,
                                                   std::uint8_t type) const noexcept;
        [[nodiscard]] const data::WareDistribution& wareDistribution() const noexcept {
            return m_wareDistribution;
        }

        // Replaces `hand`'s mission goals (ADR-0025), judged at the end of every tick until the hand is
        // decided. False and no change for a hand >= kMaxPlayers, more than kMaxGoalsPerHand goals or a goal
        // isValidGoal rejects for this world's type tables. State: saved and hashed.
        bool setGoals(std::uint8_t hand, std::vector<Goal> goals);
        // Empty for a hand >= kMaxPlayers.
        [[nodiscard]] std::span<const Goal> goals(std::uint8_t hand) const noexcept;
        // Playing until `hand`'s goals decide it, then Won or Lost for good (HandWon / HandLost in that
        // tick), or Lost by the hand's own Surrender command (HandLost); Playing for a hand >= kMaxPlayers.
        // A hand whose player left (HandLeft) keeps its outcome. A Lost hand's commands are refused from the
        // next tick on, after a Surrender from its next command on. State: saved and hashed.
        [[nodiscard]] HandOutcome handOutcome(std::uint8_t hand) const noexcept;
        // Whether a HandAbsent command named `hand`: a saved human hand whose player was not there when the
        // saved match resumed. It stays absent for the rest of the match. Its own goals are still judged;
        // a goal of any other hand that has a Count or Outcome node on it holds, Victory and Survive alike.
        // False for a hand >= kMaxPlayers. State: saved and hashed.
        [[nodiscard]] bool handAbsent(std::uint8_t hand) const noexcept;

        // Replaces the mission events (ADR-0031), judged in file order right after the goals every tick, and
        // clears the message logs. False and no change for a list EventState::isValid rejects for this
        // world's type tables. State: saved and hashed.
        bool setMissionEvents(std::vector<MissionEvent> events);
        // The messages events delivered to `hand`, in delivery order; empty for a hand >= kMaxPlayers.
        [[nodiscard]] std::span<const MessageLogEntry> messageLog(std::uint8_t hand) const noexcept;

        // `hand`'s statistics (economy-g5-market-panel.md ST1, ST2): one entry per house type and per unit
        // type of this world, changed in the tick of the event they follow (a plan placed or removed, a site
        // created, completed or destroyed, a completed house inserted or destroyed); a plan becoming a site
        // changes nothing. Unit counters stay 0 for now. State: saved and hashed. Precondition: hand <
        // kMaxPlayers.
        [[nodiscard]] const HandStats& handStats(std::uint8_t hand) const noexcept {
            return m_handStats[hand];
        }
        // `hand`'s serfs or builders of `type` waiting for a job: isFreeCarrier or isFreeBuilder holds, so
        // a unit walking to eat or eating counts as busy. 0 for any other type or a hand >= kMaxPlayers.
        // Read from the units, not saved.
        [[nodiscard]] std::uint32_t idleWorkers(std::uint8_t hand, UnitType type) const;

        // The results charts' sampling period in ticks (ADR-0025 G6): the mission mode decides it and sim
        // does not know the mode, so setup passes it. 0, a world's start, takes no samples. State: saved and
        // hashed. A no-op once a sample exists: the load check bounds the sample count by one period over
        // the whole run.
        void setChartPeriod(std::uint32_t period) noexcept {
            if (m_chartSampleCount == 0) {
                m_chartPeriod = period;
            }
        }
        [[nodiscard]] std::uint32_t chartPeriod() const noexcept { return m_chartPeriod; }
        // The samples taken so far, one on tick 1 and one on every tick divisible by chartPeriod(), after the
        // goals, until kMaxChartSamples; the same for every charted hand.
        [[nodiscard]] std::uint32_t chartSampleCount() const noexcept { return m_chartSampleCount; }
        // `hand`'s chart history, chartSampleCount() entries per series for a hand that had a house, a site
        // or a unit on tick 1, empty for any other. State: saved, hashed by its newest sample (append-only,
        // so each older one was hashed when it was new). Precondition: hand < kMaxPlayers.
        [[nodiscard]] const HandChart& handChart(std::uint8_t hand) const noexcept { return m_charts[hand]; }

        // The order gate's view of a group (ADR-0009 pkt 7), for command execution and UI; all false for a
        // group that is not alive. Ranged comes from the leader's units.json groupType.
        [[nodiscard]] GroupOrderContext groupOrderContext(EntityId<Group> id) const noexcept;

        void tick();
        // Takes the terrain and field writes made since the last tick() (mission setup, tests) into the
        // derived state: the passability cache covers them and the next logistics pass is due, as in a
        // world loaded from a save taken now. Call it after the last setup write when anything reads the
        // world before tick(); tick() runs it first, so no tick reads a cache older than the state. The
        // writes still count as changes of the next tick() in lastTerrainDirty(). Idempotent; deterministic.
        void finishSetup();

        // Number of completed ticks; ticks are numbered from 1, so this is also the number of the last tick.
        [[nodiscard]] std::uint32_t tickCount() const noexcept { return m_tick; }
        [[nodiscard]] std::uint64_t seed() const noexcept { return m_seed; }

        [[nodiscard]] const Terrain& terrain() const noexcept { return m_terrainState.terrain(); }
        [[nodiscard]] TerrainView terrainView() const noexcept { return m_terrainState.view(); }
        // The terrain's write access, for mission setup and the editor, between ticks.
        [[nodiscard]] TerrainState& terrainState() noexcept { return m_terrainState; }
        // Ends a batch of edits made without ticking: finishSetup(), drops the change journals and returns
        // the changed rect, which lastTerrainDirty() then holds too. Deterministic.
        TerrainDirty commitTerrainEdits();
        // Editor only: take back one placement, between ticks, on a world that is never ticked (no tasks,
        // deliveries or plans). Silent: no events, no lost, destroyed or demolished statistics, no ruin and
        // no random draw. The explored fog keeps what the erased entity saw; the caller restarts the fog.
        // False and no change where refused.
        // A living, finished house with the units inside it: its plan tiles unlocked, passability updated at
        // once, its residents outside left without a home, and the types its owner has unlocked worked out
        // from the houses left (lock modes changed by unlock rules stay). Refused for a site, and with a
        // group member or a stepping unit inside.
        bool eraseHouse(EntityId<House> id);
        // A living, standing unit. Refused for a group member.
        bool eraseUnit(EntityId<Unit> id);
        // A living group with all its members and its orders. Refused while a member is stepping or dying.
        bool eraseGroup(EntityId<Group> id);
        // The field on `tile`, whose object becomes `object`, what the tile holds without the field.
        // Passability follows at finishSetup(). Refused for a tile without a field.
        bool eraseField(TilePos tile, std::uint8_t object);
        // Every tree, growing or full, by ascending tile index. State: saved and hashed.
        [[nodiscard]] std::span<const TreeAge> trees() const noexcept { return m_trees; }
        // Fells the full tree on `tile` (economy-g1-production.md T6): its object becomes the species' stump
        // at once, the tile leaves trees() and a TreeFelled event is emitted. fallTicks later the stump
        // vanishes if it lies directly under a house entrance or SE of one; elsewhere it stays. False and no
        // change for a tile holding no full tree.
        // Planting puts `sapling` (an age1 object, TreeRules::isSapling) on `tile` and adds a tree of
        // plantAge() to trees(). False and no change for another object or a tile that holds a tree.
        // Both are for a unit's task in tick(); passability follows at the end of the tick, and for a call
        // between ticks at finishSetup().
        bool fellTree(TilePos tile);
        bool plantTree(TilePos tile, std::uint8_t sapling);
        // The tree type a sapling on `tile` takes from the terrain (TreeRules::treeTypeOf), kNoTreeType when
        // none. Precondition: `tile` is on the map.
        [[nodiscard]] TreeType treeTypeAt(TilePos tile) const noexcept;

        // The field registry (ADR-0018 point 10, F7), by strictly ascending tile: the source of truth for
        // "is a field". State: saved and hashed. The crop object and the saved look stay the visual stage;
        // every writer sets them too.
        [[nodiscard]] std::span<const FieldEntry> fields() const noexcept { return m_fields; }
        // The entry on `tile`; none for a tile without one or off the map.
        [[nodiscard]] std::optional<FieldEntry> fieldAt(TilePos tile) const noexcept;
        // What `hand` sees of `tile` (ADR-0029 seenTiles): its remembered look while it has an entry there,
        // else the live one; live for a hand >= kMaxPlayers. Precondition: `tile` is on the map.
        [[nodiscard]] SeenTile seenTile(std::uint8_t hand, TilePos tile) const noexcept;
        // What `hand` sees of the vertex at `vertex` (FogState::seenVertices): its remembered height and kind
        // while it has an entry there, else the live ones; live for a hand >= kMaxPlayers. Precondition:
        // `vertex` is a vertex of the map.
        [[nodiscard]] SeenVertex seenVertex(std::uint8_t hand, TilePos vertex) const noexcept;
        // What `hand` believes is on `tile` (ADR-0029 player view): seenTile on a tile it has explored, empty
        // ground (no object, overlay, lock, deposit or field) on one it has not, so nothing there leaks.
        // Precondition: `tile` is on the map.
        [[nodiscard]] SeenTile playerTile(std::uint8_t hand, TilePos tile) const noexcept;
        // A field a mission laid (SET_FIELD, SET_WINEFIELD and their _STAGED forms) after its houses; it
        // replaces an entry on the same tile; the mission stage becomes the stage's first age. False and no
        // change for a tile off the map or locked Fenced, Digged or House, a stage outside its kind's
        // table, or a Wine tile without a wine crop object (an object of the wine stage table); with an
        // age and stubble that show no stage, what a load checks. Then placeField; never writes the look.
        bool insertMissionField(TilePos tile, FieldKind kind, std::uint8_t stage);
        // A field of `age` and `stubble` on `tile`, replacing an entry on the same tile: the derived stage's
        // object is written unless the stage keeps the tile's object, and a growing field (F2) joins the
        // growth wheel. False and no change for a tile off the map, an age and stubble that show no stage,
        // or a tile insertMissionField refuses with that object in place (locks).
        bool placeField(TilePos tile, FieldKind kind, std::uint8_t age, bool stubble);
        [[nodiscard]] const data::FieldStages& fieldStages() const noexcept { return m_fieldStages; }
        [[nodiscard]] const data::WareTable& wares() const noexcept { return m_wares; }
        // A woodcutter in walk area `area` may plant on `tile` (economy-g1-production.md T5, economy-trees
        // §1.5): soil, gentle, clean, no tree or stump around, a tree type, reachable. Reads the passability
        // cache, so a change of this tick counts from the next one.
        [[nodiscard]] bool canPlantAt(TilePos tile, AreaId area) const noexcept;
        // The sapling unit `id` plants on a tile of `type` in this tick (C7: the Work stream of the unit).
        [[nodiscard]] std::uint8_t pickSapling(EntityId<Unit> id, TreeType type) const noexcept;

        [[nodiscard]] const data::HouseTypeTable& houseTypes() const noexcept { return m_houseTypes; }
        [[nodiscard]] const data::MarketRatios& marketRatios() const noexcept { return m_marketRatios; }
        // Iterated by slot (Pool::forEach), so the order never depends on addresses.
        [[nodiscard]] const Pool<House>& houses() const noexcept { return m_houses; }
        // The living house whose plan covers `tile`; empty for any other tile, including one off the map.
        [[nodiscard]] EntityId<House> houseAt(TilePos tile) const noexcept;
        // Whether SetRallyPoint{house, tile} would pass the route check, whoever issues it: a complete
        // barracks and a walkable tile on the map that the door, or the tile beside it, reaches; never a tile
        // the owner has not explored (FogState::isExplored, the plan rule). The input asks it too.
        [[nodiscard]] bool canSetRallyPoint(EntityId<House> house, TilePos tile) const noexcept;
        // The house-panel commands as a rule on a House value (command-feedback recon CF2, in git history),
        // so a caller folding pendingCommands() into a copy holds no rules of its own: World::apply runs
        // these through the same call and adds only the world's side (logistics, statistics). `house` is the
        // state of living house `id`, the house itself or a copy; true and changed as World::apply changes it
        // when `hand` issues `command`, false and no change when the sim would drop it, for another house, or
        // for a command outside SetRepair, SetWareOrder, SetRallyPoint, SetMarketWares, SetDeliveryMode,
        // SetHouseAccept, SetHouseTakeOut, SetBarracksRecruitAccept, SetClosedForWorker, SetWoodcutterMode.
        // SetMarketAmount is not one: it trades at once, which needs the world.
        [[nodiscard]] bool applyToHouse(std::uint8_t hand, EntityId<House> id, House& house,
                                        const Command& command) const;
        // Whether World::apply runs these from `hand`; each then sets the one value it names.
        [[nodiscard]] bool accepts(std::uint8_t hand, const SetUnitChoice& command) const noexcept;
        [[nodiscard]] bool accepts(std::uint8_t hand, const SetWareDistribution& command) const noexcept;

        // House and field plans (ADR-0018 point 3, P1, P2), iterated by slot. State: saved and hashed.
        [[nodiscard]] const Pool<HousePlan>& housePlans() const noexcept { return m_housePlans; }
        [[nodiscard]] const Pool<FieldPlan>& fieldPlans() const noexcept { return m_fieldPlans; }
        // Every plan on `tile`, of any hand (P3): the house plans with a footprint tile there, then the field
        // plans, each by slot; empty off the map. Valid until the next change of a plan.
        [[nodiscard]] std::span<const PlanOnTile> plansAt(TilePos tile) const noexcept;
        // The plan commands (P12, P14, X2). placeHousePlan and addFieldPlan add a plan of `hand` where the
        // placement query accepts it (checkHousePlan's valid, canPlanField) with PlanPlaced; a refused place,
        // a kind other than Road, Corn or Wine, or a full pool gives PlanRejected, the empty id and no
        // change. removeHousePlan erases the plan of `hand` with a footprint tile on `tile`, removeFieldPlan
        // its field plan on `tile`, with PlanRemoved; false, no event and no change for none. A hand >=
        // kMaxPlayers changes nothing and gets no event. Another hand's plan, allied or not, is never
        // touched.
        EntityId<HousePlan> placeHousePlan(std::uint8_t hand, std::uint8_t type, std::int32_t x,
                                           std::int32_t y);
        EntityId<FieldPlan> addFieldPlan(std::uint8_t hand, TilePos tile, PlanKind kind);
        bool removeHousePlan(std::uint8_t hand, TilePos tile);
        bool removeFieldPlan(std::uint8_t hand, TilePos tile);
        // R1, X1: sets the repair flag of the living house of `hand`, Done or a site; false and no change
        // for a dead house or another hand's.
        bool setRepair(std::uint8_t hand, EntityId<House> house, bool on);
        // R3, P14: the living house of `hand`, Done or a site, goes the way of destroyHouse with `hand` as
        // the destroyer, its repair off first; false and no change for a dead house or another hand's.
        bool demolishHouse(std::uint8_t hand, EntityId<House> house);
        // O7: adds `delta` to the order of output slot `slot` of the living house of `hand`, in any build
        // state, clamped to 0..kMaxWareOrder, and clears orderCompletedShown (O6); false and no change for a
        // dead house, another hand's, a type without orders or a slot past the type's outputs.
        bool setWareOrder(std::uint8_t hand, EntityId<House> house, std::uint8_t slot, std::int16_t delta);
        // F9: a carrier hands `ware` to the builder working a road tile. Accepted only while the builder's
        // demand for that ware is open and its next phase is the wait (from the start of phase 3, a
        // faithful quirk): the ware is used, the demand closes and the work goes on at the next update.
        // False and no change otherwise; the carrier retries later.
        bool handOverBuildWare(EntityId<Unit> builder, std::uint8_t ware);

        // The only way a finished house enters the world (ADR-0007 point 2): locks its plan tiles inside the
        // map as House and adds it, keeping "tile locked House <=> a house covers it". Does not check the
        // place, change heights or overlays: callers (mission import, later construction) do. Returns the
        // empty id for an unknown type or a full pool, and then changes nothing. The house starts finished
        // and empty: no wares or worker, the demand of an empty house (L5), the unstaffed counter at
        // kHouseUnstaffedTicks (H5). Unlocks the types it releases for its owner (K3).
        EntityId<House> insertBuiltHouse(std::uint8_t type, std::uint8_t owner, std::int32_t x,
                                         std::int32_t y);
        // Adds `count` of ware id `ware` to the stock of a living house whose type accepts any ware (a
        // store) or, for an arms ware, a barracks, saturating at 65535 as KaM Remake's Word counter; false
        // and no change for another house or ware. For mission start (ADD_WARE); later deliveries go through
        // logistics.
        bool addStoreWares(EntityId<House> house, std::size_t ware, std::uint16_t count);
        // Adds `count` of ware id `ware` to the input slot that holds it in a living house, saturating at
        // 65535; false and no change for a ware that is not one of the house type's inputs. Until logistics
        // delivers (economy-g1-production.md, G1-8).
        bool addInputWares(EntityId<House> house, std::size_t ware, std::uint16_t count);
        // The same for the output slot that holds `ware`: a house that starts with made wares (scenario
        // setup, e.g. a full farm output).
        bool addOutputWares(EntityId<House> house, std::size_t ware, std::uint16_t count);
        // Sets the beast slot ages of a living, finished house whose type breeds beasts
        // (economy-g3-production.md B1); false and no change for another house or an age above 3. Scenario
        // setup; missions start at 0.
        bool setBeastAges(EntityId<House> house, const std::array<std::uint8_t, 5>& ages);
        // Puts one recruit of the house's hand inside a living, finished barracks as a finished entry leaves
        // it (economy-g4-people.md B2): home set, on the recruit list, resting, with a drawn start condition.
        // False and no change for another house or a full unit pool. Scenario setup.
        bool placeRecruit(EntityId<House> house);
        // Puts a free serf standing on the map (no task, home or group) inside a living, finished house of
        // its hand that is not its home, as a finished entry leaves it: its tile freed, resting. Its own
        // update then steps it out as for any free unit inside a house not its home. False and no change for
        // another unit or house. Scenario setup.
        bool placeInside(EntityId<Unit> unit, EntityId<House> house);
        // Sets a living house's starting delivery terms as plain state, real and pending mode alike with no
        // flip timer, and the accept flags (economy-g5-market-panel.md D2, D7, D8); the caller checks that
        // the house type fits them. False and no change for a dead house. Scenario setup, since a command
        // takes effect only after its delay.
        bool setHouseTerms(EntityId<House> house, DeliveryMode mode,
                           const std::array<bool, kWareCount>& notAccept, bool notAcceptRecruit) {
            House* target = m_houses.isAlive(house) ? m_houses.get(house) : nullptr;
            if (target == nullptr) {
                return false;
            }
            target->deliveryMode = mode;
            target->pendingMode = mode;
            target->modeAt = 0;
            target->notAccept = notAccept;
            target->notAcceptRecruit = notAcceptRecruit;
            markLogisticsDirty();
            return true;
        }
        // Sets a living, finished house's starting hit points lost, without events or alert; the value stops
        // 1 short of the type's maximum (UnitDefinitions::houseMaxHealth), so the house stands. False and
        // no change for another house. Scenario and mission setup.
        bool setHouseDamage(EntityId<House> house, std::uint16_t damage);
        // Closes a house to its worker as SetClosedForWorker does, leaving a closed one closed. False and no
        // change where that command is dropped (no worker's post, a barracks, a site). Scenario and mission
        // setup.
        bool closeForWorker(EntityId<House> house);
        // Sets a finished barracks' flag point as plain state; the tile below the entrance unsets it. Not
        // the route and exploration test of SetRallyPoint, since setup comes before the fog: a tile no group
        // can walk to is kept and ignored by new warriors. False and no change for another house or a tile
        // off the map. Scenario and mission setup.
        bool setStartRallyPoint(EntityId<House> house, TilePos tile);
        // Sets the trade of a finished market as the commands would leave it, without the exchange
        // SetMarketAmount runs: wares are ids or kNoWare, never the same and none with a trade lock of the
        // market's owner, the amount is at most kMaxMarketAmount and above 0 only for a pair with ratios.
        // False and no change otherwise. Scenario setup.
        bool setMarketTrade(EntityId<House> house, std::uint8_t from, std::uint8_t to, std::uint16_t amount);
        // Adds `count` of ware id `ware` to a finished market's Out (`out`) or In (`stock`), saturating at
        // 65535. In holds only the From ware of a running trade (M11 moves it to Out otherwise); false and no
        // change for another house or ware. Scenario setup, after setMarketTrade.
        bool addMarketWares(EntityId<House> house, std::uint8_t ware, std::uint16_t count, bool out);

        // economy-g1-logistics.md L4: the pieces of `ware` a living house offers, wareOut - reservedOut of
        // the output slot holding it, or for a store or barracks stock - reserved (at least 0); 0 for any
        // other house or ware. A house's input is no offer but in TakeOut (D5).
        [[nodiscard]] std::uint16_t offeredWares(EntityId<House> house, std::uint8_t ware) const noexcept;
        // L5, L6: the open demand of a living house for `ware`, openDemand of the input slot holding it, or
        // kUnlimitedDemand for a store and for a complete barracks' arms ware; 0 for any other house or ware
        // and for a ware the house refuses (D8).
        [[nodiscard]] std::uint16_t openDemand(EntityId<House> house, std::uint8_t ware) const noexcept;
        // Iterated by slot, like houses().
        [[nodiscard]] const Pool<Delivery>& deliveries() const noexcept { return m_deliveries; }
        // ADR-0020 §10: the warriors waiting for food with no delivery booked yet, in unit id order. A
        // warrior with foodRequested is here or named by exactly one delivery record.
        [[nodiscard]] const std::vector<EntityId<Unit>>& foodDemands() const noexcept {
            return m_foodDemands;
        }
        // L21, the only writers of the reservations: openDelivery reserves one offered piece of `ware` at
        // `source` and, at a house target, moves one of its open demand to inTransitDemand. Empty id and no
        // change unless both houses live, differ and are not both stores, the source offers the ware and the
        // target demands it, or for a full pool. closeDelivery releases what the record reserved, the
        // target's demand back to open (L5), and kills the record, freed at the end of the tick; false and
        // no change for a record that is not alive.
        EntityId<Delivery> openDelivery(EntityId<House> source, std::uint8_t ware, EntityId<House> target);
        // Also frees the record's carrier: its DeliverTask becomes NoTask where it stands (L17).
        bool closeDelivery(EntityId<Delivery> id);
        // L14: the logistics pass runs only after a change that can alter its result; on, it runs every
        // tick, so a test can check the pass gives the same result either way. Not state: neither saved nor
        // hashed, and kept by a load.
        void setLogisticsEveryTick(bool on) noexcept { m_logisticsEveryTick = on; }

        // The only writers of the worker link (economy-g1-production.md W6), which keep house.worker == u
        // <=> u.home == house. assignWorker links a living, not dying unit without a home to a living house
        // of its owner that has no worker and whose type's worker type is the unit's type; false and no
        // change otherwise. releaseWorker clears the unit's link, if any, and leaves insideHouse as it is; a
        // barracks' recruit (B2, no worker link) loses its home and leaves the recruit list.
        bool assignWorker(EntityId<Unit> unit, EntityId<House> house);
        void releaseWorker(EntityId<Unit> unit);
        // The only writer of the builder link (ADR-0018 point 3, A7), which keeps plan.builder == u <=> u's
        // BuildTask targets the plan: a free builder of the plan's hand takes a living plan without one, its
        // stay ends and it walks to the plan (A5); false and no change otherwise. Plan removal and the
        // builder's death or removal end the link and leave the plan Open (S4).
        bool assignBuilder(EntityId<Unit> unit, EntityId<HousePlan> plan);
        bool assignBuilder(EntityId<Unit> unit, EntityId<FieldPlan> plan);
        // S12, S18: a free builder of the site's hand starts hitting a living Wood or Stone site that fewer
        // than its type's maxBuilders builders hit, or digging a Fenced site no builder digs or walks out
        // of at its first tile not Digged (S5); false and no change otherwise. The task ends when the site
        // is gone (S19).
        bool assignBuilder(EntityId<Unit> unit, EntityId<House> site);
        // A1: a unit of the builder type of a player, outside any group, without a task.
        [[nodiscard]] bool isFreeBuilder(const Unit& unit) const noexcept;
        // W6 (economy-house-go-in-out.md Q1): a living, not dying unit standing on the tile below the
        // entrance of a living house, any house, starts a straight step N onto the free entrance tile,
        // which it holds, and names the house in insideOf; in the tick the step ends it is inside: it holds
        // no tile, stays idle and is neither drawn nor seen by combat. False and no change otherwise. The
        // walk to the door is the caller's.
        bool enterHouse(EntityId<Unit> unit, EntityId<House> house);
        // W6 (Q1 row 8): a unit inside a house (insideOf) starts a step from the entrance tile to the
        // walkable, free tile below it, else to a free side of that tile (both free: a Work draw), and
        // clears insideOf; the house's worker stepping out sets its workState to Empty. False and no
        // change when none is.
        bool leaveHouse(EntityId<Unit> unit);

        [[nodiscard]] const UnitDefinitions& unitDefinitions() const noexcept { return m_unitDefinitions; }
        // B5: the ware ids one warrior of `unitType` costs; empty for an unknown type.
        [[nodiscard]] std::span<const std::uint8_t> equipCost(std::uint8_t unitType) const noexcept {
            return unitType < m_equipCosts.size() ? std::span<const std::uint8_t>(m_equipCosts[unitType])
                                                  : std::span<const std::uint8_t>();
        }
        [[nodiscard]] const PassabilityRules& passabilityRules() const noexcept {
            return m_terrainState.rules();
        }
        [[nodiscard]] const TreeRules& treeRules() const noexcept { return m_treeRules; }
        [[nodiscard]] const std::vector<data::HouseEconomy>& houseEconomy() const noexcept {
            return m_houseEconomy;
        }
        // Iterated by slot, like houses().
        [[nodiscard]] const Pool<Unit>& units() const noexcept { return m_units; }
        [[nodiscard]] const Pool<Group>& groups() const noexcept { return m_groups; }
        [[nodiscard]] const Pool<Projectile>& projectiles() const noexcept { return m_projectiles; }
        [[nodiscard]] const UnitOccupancy& occupancy() const noexcept { return m_occupancy; }
        [[nodiscard]] const VertexOccupancy& vertexOccupancy() const noexcept { return m_vertexOccupancy; }
        // The unit holding `tile` (standing on it or stepping onto it); empty for a free tile or one outside
        // the map.
        [[nodiscard]] EntityId<Unit> unitAt(TilePos tile) const noexcept;

        // Gives a living unit a WalkAction along `route`, one direction per step, from the tile it stands
        // on, or the one it is stepping onto. The unit decides its first step in its next update, so the
        // walk starts moving in the next tick(). The route is not checked against passability (the caller
        // plans it); a step off the map ends the walk. Returns false and changes nothing for an id that is
        // not alive or a route longer than WalkAction::kMaxRouteLength.
        bool walkUnit(EntityId<Unit> id, std::span<const Direction> route);
        // Gives a living unit a WalkAction to `goal` along the Pathfinder's route from the same tile as
        // walkUnit(), for its type's passability and UnitDefinitions::pathCost. The walk ends on the first
        // node that meets walkGoalReached(), so a unit already there gets a walk that ends in its next
        // update. Returns false and changes nothing for an id that is not alive, a distance outside
        // [0, WalkAction::kMaxDistance100], a target outside WalkAction::targetInBounds() or a goal with no
        // route (no path costs, another WalkConnect area).
        // A goal with house cells only through the house overload, which keeps the house in the walk.
        // `mode` is the task's choice for a civilian (RouteMode); the walk keeps it for its new routes.
        bool walkUnitTo(EntityId<Unit> id, RouteGoal goal, RouteMode mode = RouteMode::Free);
        // walkUnitTo() the house goal of houseGoal(); false also for a house that does not resolve.
        bool walkUnitTo(EntityId<Unit> id, EntityId<House> house, std::int32_t distance100,
                        RouteMode mode = RouteMode::Free);
        // Whether two tiles of the map lie in one road network (WalkRoad area), in O(1) (R7). False for a
        // tile without road or off the map.
        [[nodiscard]] bool roadConnected(TilePos a, TilePos b) const noexcept;
        // KaM Remake's AbandonWalk (ADR-0011 pkt 13): replaces a living unit's walk with an
        // AbandonWalkAction, which finishes the current step and stands on its tile, at once when on a node.
        // Returns false and changes nothing for a unit that does not walk, has an agreed exchange or is
        // pushed, the last unless `evenIfPushed` (a storm order, KaM Remake).
        bool abandonWalk(EntityId<Unit> id, bool evenIfPushed = false);
        // The route goal of a walk to `house` within distance100 / 100 of its nearest cell (ADR-0011 pkt
        // 13); none for an id that does not resolve.
        [[nodiscard]] std::optional<RouteGoal> houseGoal(EntityId<House> house,
                                                         std::int32_t distance100) const;
        // The WalkConnect area a unit standing on `tile` can reach: the tile's own, or for a tile it cannot
        // walk (mined or dug under it) that of the first neighbour it can step to, as such a unit may always
        // step off. kNoArea off the map, with no way off and for a house cell, whose occupant leaves by the
        // door.
        [[nodiscard]] AreaId standArea(TilePos tile, Passability passability) const noexcept;
        // KaM Remake GetClosestTile, where an order to an unwalkable or taken tile leads (ADR-0009 pkt 6):
        // the first of UnitDefinitions::walk.closestTileDepth spiral tiles around `target` that is passable
        // for the unit's type, in the WalkConnect area of the tile walkUnitTo() starts from and free of other
        // units. When there is none, that start tile, so the unit stays. Empty for an id that is not alive.
        [[nodiscard]] std::optional<TilePos> closestTile(EntityId<Unit> id, TilePos target) const;

        // Where getOutOfTheWay sends a pushed unit; `badExchange` when the tile is the pusher's and the
        // pusher was pushed itself.
        struct OutOfTheWay {
            TilePos tile;
            bool badExchange = false;
        };
        // KaM Remake GetOutOfTheWay (ADR-0009 pkt 3, unit-walk.md §Q2): the neighbour of `unit` with the
        // largest weight from UnitDefinitions::outOfTheWay, free * [no unit holds it] + pushable * [an idle
        // person stands there, or it is `pusher`'s tile and the pusher was not pushed] - jam * jamAt() + one
        // draw below `random`. A strictly larger weight wins, so a tie keeps the first in the order NW, N,
        // NE, W, E, SW, S, SE. Candidates are inside the map, unlocked, passable for the unit's type and, if
        // diagonal, steppable (canStepDiagonal); each takes one draw. The unit's own tile when there is none.
        [[nodiscard]] OutOfTheWay getOutOfTheWay(const Unit& unit, std::optional<TilePos> pusher,
                                                 bool pusherWasPushed, core::RandomStream& random) const;
        // S9, S22 (economy-g2-construction.md): the neighbour a unit takes off a dug site tile. Candidates
        // as getOutOfTheWay's, in its order, but lock None or Fenced; the largest 4000 * [no unit holds it]
        // + 100 * [an idle person stands there] + one draw below 200 each from the Work stream of `id` with
        // `salt`, a tie keeping the first. None without a candidate.
        [[nodiscard]] std::optional<TilePos> siteExitTile(EntityId<Unit> id, const Unit& unit,
                                                          WorkSalt salt) const;
        // S22: a non-builder holding `tile`, just Digged by `builder`, steps off it when idle; it stays
        // without a candidate (planRoute then starts from the impassable tile).
        void pushOffDugTile(TilePos tile, EntityId<Unit> builder);
        // The tile's JamMeter in the current tick; 0 outside the map.
        [[nodiscard]] std::uint8_t jamAt(TilePos tile) const noexcept;

        // KaM Remake OrderWalk (ADR-0009 pkt 6): the group marches to `tile` and forms up there facing
        // `direction` (none: the group's current direction). Nothing happens when every member already stands
        // idle on its slot facing that way. Otherwise every member gets its slot at once, the leader slot 0
        // on `tile`; the others are reassigned to the slots nearest them (assignMembersToSlots). A member
        // takes its order in the group phase of the next tick() (or this one's, before it) and walks in the
        // same tick; a slot off the map, impassable or in another WalkConnect area sends the member to the
        // closest free tile around it (closestTile). Every UnitDefinitions::group.orderDoneEvery ticks from
        // bornTick the group turns arrived members to the direction, sends idle stragglers back to their
        // slots (at most pushbackLimit() times per order) and ends the order once all are idle and done.
        // Returns false and changes nothing for a group that is not alive or a `tile` that is not a vertex of
        // the map (KaM Remake's map includes the vertex column and row past the last tile). A `tile` the
        // leader cannot reach (canGroupWalkTo) is replaced by reachableWalkTarget(), for every source; none
        // found: false, no change. The order gate (acceptsGroupOrder) is the caller's.
        bool orderGroupWalk(EntityId<Group> id, TilePos tile, std::optional<Direction> direction,
                            OrderSource source);
        // KaM Remake TKMUnitGroup.CanWalkTo with distance 0 (ADR-0010 pkt 10), the UI's test before a walk
        // order: the group is alive, `tile` is a tile of the map, and both `tile` and the tile the leader's
        // walk starts from (walkUnitTo()) are passable for the leader's type and in one WalkConnect area.
        // Units never block, whoever stands on `tile`. True implies orderGroupWalk() takes
        // `tile`.
        [[nodiscard]] bool canGroupWalkTo(EntityId<Group> id, TilePos tile) const noexcept;
        // ADR-0029 S11, the UI's test before a walk order, by what the group's owner knows: never a tile it
        // has not explored (FogState::isExplored, the plan rule; a player's walk command there is dropped
        // too), canGroupWalkTo() on a visible tile, and on a grey one whether the owner believes it passable
        // for the leader's type (no route check, the remembered ground may be stale; orderGroupWalk() then
        // picks the nearest reachable tile). Classic fog: canGroupWalkTo() when explored.
        [[nodiscard]] bool canOrderWalk(EntityId<Group> id, TilePos tile) const noexcept;
        // KaM Remake OrderHalt: a walk to the leader's next tile while the group walks, else to the last
        // order tile, in the current direction. False for a group that is not alive.
        bool orderGroupHalt(EntityId<Group> id);
        // KaM Remake OrderFormation: turns the formation by `turnSteps` x 45 degrees clockwise, changes the
        // units per row by `rowChange` (clamped to 1..min(members, 255)), marks it manual and repeats the
        // order around the same tile. False for a group that is not alive.
        bool orderGroupFormation(EntityId<Group> id, std::int32_t turnSteps, std::int32_t rowChange);
        // ADR-0011 pkt 12 (KaM Remake OrderAttackUnit): the group clears its offenders and marches in
        // formation, facing its order direction or, after an attack, the leader's: a melee group to the
        // target's next tile, a ranged one around its station (rangedAttackStation()). False and no change
        // for a group that is not alive or a target that is not a living, not dying enemy of the group's
        // owner, or, from any source but Mission, one the owner does not see (ADR-0029 S7). False for a
        // ranged group without a route to its station, whose order ends.
        bool orderGroupAttackUnit(EntityId<Group> id, EntityId<Unit> target, OrderSource source);
        // ADR-0011 pkt 13 (KaM Remake OrderAttackHouse): the group clears its offenders and attacks `house`
        // without a formation (combat.md E14). False and no change for a group that is not alive, a ranged
        // group (until its house attack exists) or a house that is not a living enemy of the group's owner,
        // or, from any source but Mission, one the owner does not know (FogState::knowsHouse, ADR-0029 S7).
        // From any source but Mission, a house that is gone but still in the owner's seenHouses records is
        // walked to instead: orderGroupWalk to its entrance tile.
        bool orderGroupAttackHouse(EntityId<Group> id, EntityId<House> house, OrderSource source);

        // ADR-0011 pkt 14 (KaM Remake OrderStorm): the group clears its offenders and targets and every
        // member runs straight on in its direction, row by row (combat.md E15). False and no change for a
        // group that is not alive or that acceptsStorm refuses (a type that may not storm, a fight).
        bool orderGroupStorm(EntityId<Group> id, OrderSource source);
        // ui-gaps.md section 1 (KaM Remake OrderSplit): a group of one unit type gives its last
        // floor(members / 2) to a new group led by the member in the middle of their first row; a mixed one
        // gives every member of the first type unlike the leader's, led by the last of them; `single` gives
        // the last member alone. Both keep the units per row (clamped), the old group repeats its order and
        // the new one takes it over, both not forced; reports GroupSplit. The empty id and no change for a
        // group that is not alive, has fewer than 2 members or whose leader storms, or a full group pool.
        // The order gate is the caller's.
        EntityId<Group> orderGroupSplit(EntityId<Group> id, bool single);

        // Passability and WalkConnect of the current terrain, Terrain height scale.
        [[nodiscard]] const PassabilityCache& passability() const noexcept {
            return m_terrainState.passability();
        }

        // The only ways units enter the world (ADR-0008 point 2). They keep "occupancy <=> unit pool" and
        // "unit.group <=> group.members" and do not judge the place: a known type, an owner below kMaxPlayers
        // (or kNatureOwner for a single unit), a tile inside the map and free of units, else the empty id
        // and no change. A unit starts with the Stay action, no task, the still frame of its direction and
        // the type's hit points; it is flagged kNoInterpolate in the current snapshot. An animal's Stay is
        // locked and lasts UnitDefinitions::animal.initialStay ticks, then it steers (ADR-0009 pkt 9).
        // Passability is not
        // checked: KaM Remake keeps mission units whose tile a later road made impassable (ADR-0008 point 4).
        // `fishCount` is the shoal size of a fish, 0 for other types; group members always have 0.
        EntityId<Unit> insertUnit(UnitType type, std::uint8_t owner, TilePos tile, Direction direction,
                                  std::int32_t condition, std::uint8_t fishCount = 0);
        // All or nothing: also refuses an empty member list, unitsPerRow 0, two members on one tile and a
        // full pool. members[0] carries the flag; bornTick = tickCount(), so a group placed before the first
        // tick shows flag frame 1 after it.
        EntityId<Group> insertGroup(std::uint8_t owner, Direction direction, std::uint8_t unitsPerRow,
                                    std::span<const MemberPlacement> members);
        // economy-g4-people.md "Spawn in a house": a unit of a known type and a player's owner inside a
        // living house, on its entrance with no tile held, facing S, as a finished entry leaves a unit. Free
        // and idle, it steps out in its next update (updateUnit's exit rule), so in the next tick whatever
        // the phase it was created in. The empty id and no change otherwise.
        EntityId<Unit> spawnInHouse(UnitType type, std::uint8_t owner, EntityId<House> house,
                                    std::int32_t condition);

        // ADR-0011 pkt 9: takes `amount` hit points from a living unit, down to 0, which kills it. A hit at
        // full hit points restarts the regeneration phase. `hand` is the attacker's.
        void hit(EntityId<Unit> id, std::uint16_t amount, std::uint8_t hand);
        // ADR-0011 pkt 10: starts the death of a unit that is alive and not dying yet; nothing otherwise. A
        // member leaves its group at once. A person's corpse holds its tile Count(Die, direction) ticks
        // after the death starts, after the exchange step it may be in; an animal vanishes in its next
        // update. `hand` is the killer's.
        void kill(EntityId<Unit> id, std::uint8_t hand);
        // ADR-0011 pkt 8, 13: adds `amount` to a living house's damage, up to its max HP, and reports
        // HouseDamaged; reaching the max destroys the house. A Done house's max is the type's
        // UnitDefinitions::houseMaxHealth, a Wood or Stone site's its progress and a Fenced site's 0 (S16).
        // Nothing for a house that is not alive. `hand` is the attacker's.
        void damageHouse(EntityId<House> id, std::uint16_t amount, std::uint8_t hand);
        // S16: a living site's HP, max(progress - damage, 0); a Done house's houseMaxHealth - damage, or
        // int32 max for a type without houseMaxHealth, which damageHouse never destroys. 0 for a house that
        // is not alive.
        [[nodiscard]] std::int32_t houseHealth(EntityId<House> id) const noexcept;
        // ADR-0011 pkt 13 (combat.md E14): a living house disappears at once. Its tiles are unlocked and
        // their passability updated at once, walks to it end at once (the unit finishes the step it is on),
        // HouseDestroyed is reported and the slot is freed at the end of the tick. Nothing for a house that
        // is not alive. `hand` is the destroyer's. The worker loses its home at once (P1); each unit inside,
        // by slot, comes out on the first free tile of the house spiral around the entrance, without a task,
        // or dies with no animation and no killer when there is none (P2). A site's delivered wares are lost
        // and its builders are free without a task. A Fenced site leaves the Dig3 overlay and the road it was
        // placed over (S11); a Wood site leaves nothing but Dig3 in place of an entrance road its dig laid
        // (S21). A Stone site or a Done house leaves a ruin (S21, superseding E14's "no ruin"): Dig3 on every
        // tile, the entrance included, and rubble objects 68..73 (WorkSalt::Rubble) on each tile whose 2x2
        // block with its left, upper and upper-left neighbours is all footprint.
        void destroyHouse(EntityId<House> id, std::uint8_t hand);

        // ADR-0011 pkt 7 (combat.md E8): the only ways a projectile enters the world. Aims a `type` shot from
        // the shooter's PositionF and adds it as fired this tick, drawing from the new projectile's own
        // stream: 4 draws at a unit, 5 at a house. At a unit: the predicted, jittered point clamped to the
        // ranged range, or the target's PositionF when an ally of the shooter holds that tile. At a house: a
        // random plan tile, jittered, not clamped. The empty id and no projectile for a shooter or target
        // that does not resolve, a full pool, or no interception time.
        EntityId<Projectile> fireProjectile(EntityId<Unit> shooter, EntityId<Unit> target,
                                            data::ProjectileKind type);
        EntityId<Projectile> fireProjectile(EntityId<Unit> shooter, EntityId<House> target,
                                            data::ProjectileKind type);

        // Units before (previous) and after (current) the last tick(), for interpolation (ADR-0002 point 8).
        [[nodiscard]] UnitSnapshotView unitSnapshot() const noexcept {
            return {m_previousSnapshot, m_currentSnapshot};
        }
        // Projectiles after the last tick() (combat.md E16); drawn from their progress, not interpolated.
        [[nodiscard]] const ProjectileSnapshot& projectileSnapshot() const noexcept {
            return m_projectileSnapshot;
        }

        // Terrain changes of the last tick(); empty before the first tick and after a tick that changed
        // nothing.
        [[nodiscard]] const TerrainDirty& lastTerrainDirty() const noexcept {
            return m_terrainState.reported();
        }

        // Events in the order they happened (ADR-0011 pkt 15): those of the last tick(), then those of the
        // public calls made since (placeHousePlan, addFieldPlan, removeHousePlan, removeFieldPlan, kill, hit,
        // damageHouse, destroyHouse). tick() clears them as it starts, so a reader takes them before every
        // tick, catch-up ticks included. For the presentation only; not state: neither saved nor hashed.
        [[nodiscard]] std::span<const WorldEvent> lastEvents() const noexcept { return m_events; }

        // Archive description (core/archive.hpp), instantiated in world.cpp for SaveArchive, LoadArchive,
        // HashArchive and SchemaArchive: the tick count, the seed, the hand controllers, the alliances, the
        // house locks, the terrain, the JamMeter, the trees, the falling trees, the houses, the units, the
        // groups, the plans, the deliveries, the projectiles and the queued commands (a save between a
        // command's enqueue and its tick keeps it). The last dirty report and the caches are not state: a
        // successful load rebuilds the caches, starts a snapshot of kNoInterpolate units and reports the
        // whole map dirty (every vertex, every mask bit), so consumers rebuild through the usual dirty path.
        // A load whose units or groups break the insert invariants is rejected. A failed load leaves `self`
        // unchanged.
        template <class Ar, class Self> static void visit(Ar& ar, Self& self);

        // Same as visit() with a HashArchive.
        void hashState(core::StateHasher& hasher) const noexcept;

    private:
        template <class Ar, class Self> static void visitFields(Ar& ar, Self& self);
        // insertMissionField's rules for one registry entry, the order of entries aside, judged as if its
        // tile held `object`, the tile's own object when empty.
        [[nodiscard]] bool fieldAllowed(const FieldEntry& entry,
                                        std::optional<std::uint8_t> object = std::nullopt) const noexcept;
        // Puts the entry into the registry, replacing one on the same tile, and a growing one on the field
        // growth wheel; the caller checked it.
        void setField(const FieldEntry& entry);
        // Fog memory (ADR-0029 seenTiles): the live look of tile index `tile`, and the end-of-tick hand-over
        // of the tick's terrain and field journals to the fog.
        [[nodiscard]] SeenTile liveTile(std::uint32_t tile) const noexcept;
        void rememberChangedTiles();

        void apply(const SetVertexHeight& command) noexcept;
        void apply(const AdjustVertexHeight& command) noexcept;
        void apply(const SetVertexKind& command) noexcept;
        // goal.cpp, beside the goals that otherwise decide an outcome.
        void apply(const HandLeft& command);
        void apply(std::uint8_t hand, const Surrender& command);
        void apply(const HandAbsent& command);
        // Group orders (group_order.cpp): checked by mayOrderGroup, then run.
        void apply(std::uint8_t hand, const OrderGroupWalk& command);
        void apply(std::uint8_t hand, const OrderGroupHalt& command);
        void apply(std::uint8_t hand, const OrderGroupFormation& command);
        void apply(std::uint8_t hand, const OrderGroupAttackUnit& command);
        void apply(std::uint8_t hand, const OrderGroupAttackHouse& command);
        void apply(std::uint8_t hand, const OrderGroupStorm& command);
        void apply(std::uint8_t hand, const OrderGroupFeed& command);
        // Split (group_split.cpp).
        void apply(std::uint8_t hand, const OrderGroupSplit& command);
        // Group membership shared by split and link (group_split.cpp). Appends `id` to `to` and points the
        // unit at it; the caller takes it out of its old group.
        void moveMemberTo(Group& to, EntityId<Group> toId, EntityId<Unit> id);
        // A new group of `like`'s owner, direction and units per row, born now, with `members` in order (the
        // first carries the flag) moved in by moveMemberTo; no order yet. The empty id and no change when
        // the pool is full or `members` is empty.
        EntityId<Group> createGroupFrom(const Group& like, std::span<const EntityId<Unit>> members);
        // KaM Remake CopyOrderFrom, not forced: `to` takes `from`'s order, order point (unless `keepTile`)
        // and targets and repeats it; without an order it halts on its leader's tile in `from`'s direction.
        void copyOrderFrom(Group& to, const Group& from, bool keepTile);
        // unitsPerRow into 1..min(members, 255).
        static void clampUnitsPerRow(Group& group) noexcept;
        // Link (group_link.cpp, ui-gaps.md section 1, KaM Remake OrderLink): the group's members join the
        // end of a target of the hand and of its group type, which keeps its leader and units per row and
        // repeats its order, not forced; the emptied group dies (GroupDied).
        void apply(std::uint8_t hand, const OrderGroupLink& command);
        // Plan commands (plan.cpp).
        void apply(std::uint8_t hand, const PlaceHousePlan& command);
        void apply(std::uint8_t hand, const RemoveHousePlan& command);
        void apply(std::uint8_t hand, const AddFieldPlan& command);
        void apply(std::uint8_t hand, const RemoveFieldPlan& command);
        void apply(std::uint8_t hand, const SetRepair& command);
        void apply(std::uint8_t hand, const DemolishHouse& command);
        void apply(std::uint8_t hand, const SetWareOrder& command);
        void apply(std::uint8_t hand, const SchoolEnqueue& command);
        void apply(std::uint8_t hand, const SetUnitChoice& command);
        void apply(std::uint8_t hand, const SchoolRemove& command);
        void apply(std::uint8_t hand, const SchoolMove& command);
        // Barracks (barracks.cpp, economy-g4-people.md B4-B6).
        void apply(std::uint8_t hand, const EquipWarriors& command);
        // B7: a finished barracks of the hand takes a rally point a foot walk from its door reaches.
        void apply(std::uint8_t hand, const SetRallyPoint& command);
        // `unitType` allowed to the owner, a recruit on the list and one of every cost ware in stock.
        [[nodiscard]] bool canEquip(const House& house, std::uint8_t unitType) const noexcept;
        // Market (market.cpp, economy-g5-market-panel.md M6, M7, M9).
        void apply(std::uint8_t hand, const SetMarketWares& command);
        void apply(std::uint8_t hand, const SetMarketAmount& command);
        // D2: the hand's complete house of a type that accepts wares.
        void apply(std::uint8_t hand, const SetDeliveryMode& command);
        void apply(std::uint8_t hand, const SetHouseAccept& command);
        void apply(std::uint8_t hand, const SetHouseTakeOut& command);
        void apply(std::uint8_t hand, const SetBarracksRecruitAccept& command);
        // R2: sets the hand's value, then recomputes the demand of every house of the hand.
        void apply(std::uint8_t hand, const SetWareDistribution& command);
        void apply(std::uint8_t hand, const SetClosedForWorker& command);
        // P10: immediate, no RNG draw; the woodcutter's next plan reads the mode.
        void apply(std::uint8_t hand, const SetWoodcutterMode& command);
        // D3: a pending mode becomes real in the houses update of its tick; the pass pairs it at once (D4).
        void updateDeliveryMode(House& house) noexcept;
        // The House part of each applyToHouse command, with the owner check; World::apply adds the rest.
        bool changeHouse(std::uint8_t hand, House& house, const SetRepair& command) const noexcept;
        bool changeHouse(std::uint8_t hand, House& house, const SetWareOrder& command) const noexcept;
        bool changeHouse(std::uint8_t hand, House& house, const SetRallyPoint& command) const noexcept;
        bool changeHouse(std::uint8_t hand, House& house, const SetMarketWares& command) const noexcept;
        bool changeHouse(std::uint8_t hand, House& house, const SetDeliveryMode& command) const noexcept;
        bool changeHouse(std::uint8_t hand, House& house, const SetHouseAccept& command) const noexcept;
        bool changeHouse(std::uint8_t hand, House& house, const SetHouseTakeOut& command) const noexcept;
        bool changeHouse(std::uint8_t hand, House& house,
                         const SetBarracksRecruitAccept& command) const noexcept;
        bool changeHouse(std::uint8_t hand, House& house, const SetClosedForWorker& command) const noexcept;
        bool changeHouse(std::uint8_t hand, House& house, const SetWoodcutterMode& command) const noexcept;
        // The apply of a command whose House part is its changeHouse: run it on the living house it names.
        template <class T> bool applyHouseCommand(std::uint8_t hand, const T& command) {
            House* house = m_houses.isAlive(command.house) ? m_houses.get(command.house) : nullptr;
            return house != nullptr && changeHouse(hand, *house, command);
        }
        // canSetRallyPoint's test on a house value.
        [[nodiscard]] bool canSetRallyPoint(const House& house, TilePos tile) const noexcept;
        // X1: the hand's complete market `id` while the world has market ratios; null otherwise.
        [[nodiscard]] House* marketOf(std::uint8_t hand, EntityId<House> id) noexcept;
        // marketOf's test on a house value.
        [[nodiscard]] bool ownMarket(std::uint8_t hand, const House& house) const noexcept;
        // The ratio of trading `from` for `to`: null unless both are wares, they differ and neither side of
        // the ratio is 0.
        [[nodiscard]] const data::MarketRatio* marketRatio(std::uint8_t from, std::uint8_t to) const noexcept;
        // M9: runs as many trades of market `id` as its In of From pays for, up to its amount.
        void exchangeMarket(EntityId<House> id, House& house);
        // M8: the From wares market `house` still orders, live from its amount, stock and deliveries.
        [[nodiscard]] std::uint16_t marketDemand(const House& house, std::uint8_t ware) const noexcept;
        // The counter of `source` that an open delivery of `ware` out of it reserves (L21), or with `release`
        // the one it gives back. A market's Out and TakeOut In pieces are interchangeable: Out is reserved
        // first, In is given back first.
        [[nodiscard]] std::uint16_t& sourceReservation(House& source, std::uint8_t ware,
                                                       bool release = false) noexcept;
        // D5: the pieces of input `slot` a TakeOut pickup may take, reserved ones included.
        [[nodiscard]] std::int32_t takeOutInput(const House& house, std::size_t slot) const noexcept;
        // B6: a unit flagged joinsGroupOnExit, now on the street, joins the nearest group of his hand and
        // group type within radius 5 (nearestJoinableGroup); else he becomes a one-man group facing S whose
        // order tile is his tile, or with the group pool full stays group-less. Clears the flag. A new group
        // walks at once to the rally point of his living barracks if it can (B7).
        void joinGroupOnExit(EntityId<Unit> id, Unit& unit);
        // B6: the group of the nearest grouped warrior (squared tile distance <= 25, ties to the lower group
        // id by slot then generation) of the joiner's hand and group type, outside houses; empty if none.
        [[nodiscard]] EntityId<Group> nearestJoinableGroup(EntityId<Unit> id, const Unit& unit) const;
        // B6: appends the unit, re-squares an unmanual formation and repeats the order to bring him in.
        void addGroupMember(EntityId<Group> groupId, EntityId<Unit> id, Unit& unit);
        // The plan tile index (P3, plan.cpp): one key per plan and tile, by tile, house plans before field
        // plans, then slot; m_planOnTile holds the PlanOnTile of the key at the same position.
        struct PlanKey {
            std::uint32_t tile = 0;
            bool field = false; // a m_fieldPlans slot, else a m_housePlans one
            std::uint32_t slot = 0;

            friend auto operator<=>(const PlanKey&, const PlanKey&) = default;
        };
        void indexPlan(PlanKey key, PlanOnTile plan);
        void unindexPlan(PlanKey key);
        // Every key of the house plan in `slot`, one per footprint tile on the map.
        template <class Visit>
        void forEachHousePlanKey(std::uint32_t slot, const HousePlan& plan, Visit&& visit);
        void rebuildPlanIndex();
        // A loaded plan's own fields: hand, type, footprint or tile on the map; builderLinksHold.
        [[nodiscard]] bool plansMatchWorld() const;
        // A loaded hand's counters equal a recount of its houses, plans, units and school queues, so no later
        // decrement wraps.
        [[nodiscard]] bool handStatsHold() const;
        // The group is alive, owned by `hand` and the gate takes the order from the hand's controller.
        [[nodiscard]] bool mayOrderGroup(std::uint8_t hand, EntityId<Group> id) const noexcept;
        // A player's walk, halt, formation or link command forgets the group's offenders (KaM Remake does the
        // same); an AI hand's command keeps them. The group must be alive.
        void clearPlayerOffenders(std::uint8_t hand, EntityId<Group> id);

        void writeHeight(std::int32_t x, std::int32_t y, std::uint8_t height) noexcept;

        [[nodiscard]] bool canPlaceUnit(UnitType type, TilePos tile) const noexcept;
        // Precondition: canPlaceUnit(type, tile) and room in the pool. With `inside`, the unit is inside that
        // house on `tile`, its entrance, and holds no tile, as finishEntry leaves it.
        EntityId<Unit> createUnit(UnitType type, std::uint8_t owner, TilePos tile, Direction direction,
                                  std::int32_t condition, std::uint8_t fishCount, EntityId<Group> group,
                                  EntityId<House> inside = {});
        // School (school.cpp, economy-g4-people.md S1-S9): the gate of the school commands (the hand's
        // complete house whose type trains), SchoolEnqueue, the move of S5 shared by SchoolMove and
        // SchoolEnqueue::moveTo, the start check (S4) run on every change that can start a training, and the
        // graduation in the houses phase.
        [[nodiscard]] House* schoolOf(std::uint8_t hand, EntityId<House> id);
        bool schoolEnqueue(std::uint8_t hand, const SchoolEnqueue& command);
        void moveTrainee(House& house, std::size_t from, std::size_t to);
        void startTraining(House& house);
        // Adds (+1) or takes (-1) every queued trainee of `house` to its owner's training counters (ST3).
        void countTraining(const House& house, std::int32_t sign);
        void updateSchools();
        [[nodiscard]] bool schoolMatchesType(const House& house) const;
        // Whether `type` is on `chooser`'s list (X1); an empty list allows only the start, type 0.
        [[nodiscard]] bool isUnitChoice(UnitChooser chooser, UnitType type) const noexcept;
        // C2: sim::startCondition keyed by `unit`'s slot and this tick.
        [[nodiscard]] std::int32_t startCondition(EntityId<Unit> unit) const noexcept;
        void rebuildCaches();
        void matchSnapshotSizes();
        // K3 for a house of `type` created for `owner`: every house creation path calls it.
        void unlockReleasedHouses(std::uint8_t owner, std::uint8_t type) noexcept;
        // Tree growth: m_trees from the terrain's objects, the wheel from m_trees, and the growth phase of
        // tick(), which reports passability changes.
        void deriveTrees();
        void rebuildGrowthWheel();
        void growTrees();
        // Ends the falls due in this tick.
        void updateFallingTrees();
        // Field growth: the wheel from m_fields, a growing entry onto it, and the growth phase of tick()
        // right after the trees'.
        void rebuildFieldWheel();
        void queueFieldGrowth(const FieldEntry& entry);
        void growFields();
        // Writes the object of row-major `tile`, reporting the change only when the tile's passability
        // changes; field growth uses it too.
        void setTreeObject(std::uint32_t tile, std::uint8_t object) noexcept;
        // Every overlay write during play goes here, so the tick's dirty rectangle tells the renderer.
        void setTileOverlay(TilePos tile, TileOverlay overlay) noexcept;
        [[nodiscard]] bool occupancyMatchesUnits() const;
        // house.worker == u <=> u.home == house (W6), but for a barracks' recruits (B2), and the inn slots
        // agree with their eaters (I5), for the debug check in tick().
        [[nodiscard]] bool workerLinksHold() const;
        // The unit's home is empty, has it as the worker, or is a barracks of its hand hosting its type with
        // the unit on the recruit list while inside it (B2).
        [[nodiscard]] bool homeLinkHolds(EntityId<Unit> id, const Unit& unit) const;
        // Every id on the house's recruit list, if any, is a barracks' living resident inside it, once.
        [[nodiscard]] bool recruitsHold(EntityId<House> id, const House& house) const;
        // A barracks hosts any number of its hand's recruits (economy-g4-people.md B2): found by data, a
        // type that equips warriors; hostsRecruit adds that its resident type is `type`.
        [[nodiscard]] bool isBarracks(const House& house) const noexcept;
        [[nodiscard]] bool hostsRecruit(const House& house, UnitType type) const noexcept;
        // An arms `ware` goes to none of the hand's stores while a complete barracks of the hand is in
        // Delivery (its real mode) and accepts that ware; the source does not matter.
        [[nodiscard]] bool storeBarred(std::uint8_t owner, std::uint8_t ware) const;
        // D5, D8 (Remake ShouldAbandonDeliveryFromTo): a store gives to another store, and a barracks to a
        // store or barracks, only while `mode` is TakeOut and the ware is not notTakeOut; a barracks gives
        // to a market in any mode and to no other house. Always true for any other source.
        [[nodiscard]] bool stockPairAllowed(const House& source, const House& target, std::uint8_t ware,
                                            DeliveryMode mode) const noexcept;
        // Takes the unit off the house's recruit list, if it is there; no change for an empty id.
        void dropRecruit(EntityId<House> house, EntityId<Unit> unit);
        // L21: the living deliveries name houses of the pool, holding the ware at the source and the target,
        // and reservedOut, reserved and inTransitDemand are exactly what they reserve; for tick() and loads.
        [[nodiscard]] bool deliveriesMatchHouses() const;
        // L21: the one way a carrier takes a record. Precondition: isFreeCarrier(carrier), a living carrier
        // and a living record without one.
        void assignCarrier(EntityId<Unit> carrier, EntityId<Delivery> delivery);
        // L16: a living serf of a player, outside any group, without a task.
        [[nodiscard]] bool isFreeCarrier(const Unit& unit) const noexcept;
        // Closes the record of a carrier that dies or is removed, before its task is overwritten (L22).
        void dropDelivery(const Unit& unit);
        // S4: a builder's BuildTask becomes NoTask and its plan, if still there, Open; nothing for another
        // task. A digging builder's Fenced site is demolished (S11), a walking-out one's goes Wood (S10). The
        // caller stops a walk if it must.
        void dropBuild(EntityId<Unit> id);
        // P14: a removed plan frees its builder, if any, where it stands, its walk stopped.
        void releasePlanBuilder(EntityId<Unit> builder);
        // Links one builder to one plan of its own hand from both ends (ADR-0018 point 3); BuildTask's
        // ids and kind are checked by its visit. For loads and tick().
        [[nodiscard]] bool builderLinksHold() const;
        // A free builder's link to a plan of `hand` whose builder field is `builder`, or to a site (null).
        bool linkBuilder(EntityId<Unit> id, std::uint8_t hand, EntityId<Unit>* builder,
                         const BuildTask& task);
        // S12: the hit spot candidates of `site` walkable for `unit` (BuildTask::hitSpots).
        [[nodiscard]] std::uint64_t hitSpotsOf(const House& site, const Unit& unit) const;
        // S5 (build_dig.cpp): the first tile of a Fenced site's dig order not yet Digged, where a builder
        // resumes an ownerless site; none once every tile is.
        struct DigStep {
            std::uint8_t index = 0;
            TilePos tile;
        };
        [[nodiscard]] std::optional<DigStep> firstUndugStep(const House& site) const;
        // L19, L20: moves a record at or after pickup to `target`, empty for none until its carrier picks
        // one: the old house target's demand goes back to open (L5), the new one's open demand to
        // inTransitDemand; stores keep no counters. Precondition: a living record; `target` empty or alive
        // and demanding the ware. A non-empty `targetUnit` (with `target` empty) books that warrior's open
        // food demand instead (ADR-0020 F5).
        void retargetDelivery(EntityId<Delivery> id, EntityId<House> target, EntityId<Unit> targetUnit = {});
        // G2 L1, L3 (build_field.cpp): the ware a builder's task demands, none for a kind without one.
        [[nodiscard]] std::optional<std::uint8_t> buildDemandWare(const BuildTask& task) const noexcept;
        // The builder's FieldWork task demands `ware` and no delivery is booked for it yet.
        [[nodiscard]] bool builderDemandOpen(EntityId<Unit> builder, std::uint8_t ware) const noexcept;
        // G2 L3: openDelivery for a builder's open demand: the source's piece is reserved and the builder's
        // wareInTransit set; empty id and no change unless the source offers the ware and the demand is open.
        EntityId<Delivery> openBuilderDelivery(EntityId<House> source, std::uint8_t ware,
                                               EntityId<Unit> builder);
        // G2 L7: the builder's task ends, so its deliveries end as a destroyed house's do: a carrier holding
        // the piece keeps it without a target, any other record closes.
        void releaseBuilderDeliveries(EntityId<Unit> builder);
        // A record naming `builder` ends or moves: a demand still wanted is open again, a warrior's food
        // demand included.
        void releaseBuilderBooking(EntityId<Unit> builder);
        // ADR-0020 F3: the warrior is in foodDemands(); with `ware` a food ware for foodDemandOpen.
        [[nodiscard]] bool foodDemandListed(EntityId<Unit> warrior) const noexcept;
        [[nodiscard]] bool foodDemandOpen(EntityId<Unit> warrior, std::uint8_t ware) const noexcept;
        // Puts the requesting warrior into foodDemands() at its id's place.
        void openFoodDemand(EntityId<Unit> warrior);
        // ADR-0020 §10: a dying or removed warrior's request ends and its deliveries are released.
        void dropFoodDemand(EntityId<Unit> id);
        // Load check: foodDemands() is ascending and holds only living warriors with foodRequested.
        [[nodiscard]] bool foodDemandsHold() const;
        // A delivery's destination: a house, else a unit (a warrior's food demand); both empty for none.
        struct DeliveryTarget {
            EntityId<House> house;
            EntityId<Unit> unit;
        };
        // L20 (delivery_target.cpp): the new target for the piece `carrier` holds, costed from its tile: a
        // house of its owner demanding the ware, other than the record's target, or for food an open warrior
        // demand of its owner (High2, ADR-0020 F5), else a store in Delivery, else any store (D6, the
        // record's own target included); empty for none.
        [[nodiscard]] DeliveryTarget findNewTarget(EntityId<Unit> carrier, const Delivery& delivery);
        // L19 (delivery_target.cpp): at pickup, a demand for the ware rated strictly better than the record's
        // target, by the source-to-demand cost with fresh noise; empty to keep the target.
        [[nodiscard]] EntityId<House> findBetterTarget(const Delivery& delivery);
        // L17 (delivery_target.cpp): gives the free carrier `carrier`, inside `house` after its hand-over,
        // the best order out of that house, else a delivery out of it whose carrier still walks there, that
        // one left free where it stands. False and no change for neither.
        bool takeOrderFrom(EntityId<Unit> carrier, EntityId<House> house);
        // L14: whether the logistics pass has to run in this tick.
        [[nodiscard]] bool logisticsDue() const noexcept { return m_logisticsDirty || m_logisticsEveryTick; }
        // L15: the assignment pass of every player (logistics.cpp); changes state only by its assignments.
        void updateLogistics();
        // ADR-0025: decides the undecided hands from their goals (goal.cpp).
        void updateGoals();
        // ADR-0031: fires the events whose condition holds, in file order (event_state.cpp).
        void updateEvents();
        // ADR-0025 G6: appends a chart sample on a sampling tick (goal.cpp).
        void sampleCharts();
        // Whether the subtree of `nodes` rooted at `index` holds now; `nodes` passed isValidGoal.
        [[nodiscard]] bool conditionHolds(std::span<const ConditionNode> nodes,
                                          std::size_t index) const noexcept;
        // A2-A9 (build_assign.cpp): every hand's idle builders take its open jobs, every tick before the
        // logistics pass; changes state only through assignBuilder.
        void updateBuilderAssignment();
        // L5 with C = 0 and Z = 5, after every change of a house's inputs or open/in-transit demand; the
        // total is the distribution cap (R3) or a town hall's maxGold. A negative change cancels open demand
        // first; what it still lacks marks deliveries in transit as closing (R4): they leave inTransitDemand
        // but still complete. A town hall never marks one.
        void updateInputDemand(House& house) noexcept;
        // R4: marks up to `count` not yet closing deliveries of `ware` to `house` (input `slot`) as closing,
        // each taking one off the slot's inTransitDemand.
        void markClosing(House& house, std::uint8_t ware, std::size_t slot, std::int32_t count) noexcept;
        // A delivery to `house` slot `slot` ends without its piece: a site's demand reopens (L2: it is never
        // recomputed), a done house recomputes its own (L5).
        void releaseDemand(House& house, std::size_t slot) noexcept;
        // A delivery of `ware` now heads for house `id`: a market counts it in flight, an input slot moves
        // one open demand into transit, a stock target books nothing.
        void bookTarget(EntityId<House> id, std::uint8_t ware) noexcept;
        // `delivery` leaves its target: undoes bookTarget, a slot through releaseDemand with the record
        // closing.
        void releaseTarget(Delivery& delivery) noexcept;

        // Group phase of tick() and the group orders (group_order.cpp, ADR-0009 pkt 6).
        void updateGroups();
        // KaM Remake UpdateHungerMessage, every UnitDefinitions::group.hungerCheckEvery ticks: counts
        // Group::hungerTimer down while a living member is hungry without food ordered and emits TroopHungry
        // when it runs out (none for a Lost hand, whose timer runs all the same).
        void checkHunger(EntityId<Group> id, Group& group);
        void checkOrderDone(Group& group);
        // KaM Remake OrderRepeat: the group's current order once more, from where the members stand; a
        // `forced` one also takes ranged members out of a locked fight. `afterDeath` marks the repeat a
        // member's death triggers, whose slot claim follows the group's facing (assignGroupSlots).
        void orderRepeat(Group& group, bool forced, bool afterDeath = false);
        // ADR-0011 pkt 12, every orderDoneEvery ticks outside a fight: an AttackUnit order follows its moving
        // target, turns to the nearest member of the target's group once the target is gone, or ends.
        void followTarget(Group& group);
        // ADR-0011 pkt 13, every orderDoneEvery ticks outside a fight: an AttackHouse order ends (None, the
        // members stand) once its house is destroyed or no longer an enemy's (combat.md E14).
        void checkHouseAttack(Group& group);
        // KaM Remake's CheckForFight of a group every UnitDefinitions::group.fightCheckEvery ticks
        // (group_combat.cpp, ADR-0011 pkt 11): the prune of the offenders (deviation #22), OrderRepeat once
        // the last is gone, else the members' help. `combat` is the group's GroupCombat stream of the tick.
        void checkForFight(Group& group, core::RandomStream& combat);
        // KaM Remake Member_PickedFight: an enemy warrior `unit` picked a fight with joins the offenders of
        // `unit`'s group, once.
        void notePickedFight(const Unit& unit, EntityId<Unit> enemyId);
        // ADR-0011 pkt 4: a warrior (a unit in a group) whose action can be interrupted looks for an enemy
        // (findEnemy; a ranged one only under rangedMaySearch) and engages it. True when it found one, with
        // or without a fight (S10). `combat` is the Combat stream of the unit being updated, which may be
        // another one (ADR-0011 pkt 2).
        bool checkForEnemy(EntityId<Unit> id, Unit& unit, core::RandomStream& combat);
        // KaM Remake FightEnemy at detection (combat_fight.cpp, ADR-0011 pkt 5): the unit turns to the
        // enemy and starts a locked FightAction, then the victim answers at once (checkForEnemy), unless it
        // is the unit being updated, whose walk may be in use: that one answers at its next check.
        void fightEnemy(EntityId<Unit> id, Unit& unit, EntityId<Unit> enemyId, core::RandomStream& combat);
        // A FightAction's part of the unit's update: validation, the turn on step 0, the pause and the
        // strike (a ranged unit: updateRangedFight), then the next step of the Work loop. An opponent gone
        // out of the fight is replaced by findEnemy's, a ranged unit turning to it at once; without one, or
        // on a vertex used along the other diagonal, the fight ends.
        void updateFight(EntityId<Unit> id, Unit& unit, FightAction& fight, core::RandomStream& combat);
        // ADR-0011 pkt 6 on Work step `step`: the aim drawn on step 0, RangedAim on aimSoundStep and the
        // shot (fireProjectile) on firingStep.
        void updateRangedFight(EntityId<Unit> id, Unit& unit, FightAction& fight, std::uint32_t step,
                               core::RandomStream& combat);
        // Combat research §9: a melee fighter holds the vertex towards a diagonal `target` and lets go of it
        // otherwise. False, holding nothing new, when the vertex is in use along the other diagonal.
        [[nodiscard]] bool holdFightVertex(TilePos from, FightAction& fight, TilePos target) noexcept;
        // Before every replacement of a FightAction: frees the vertex the fighter holds.
        void releaseFightVertex(Unit& unit) noexcept;
        // ADR-0011 pkt 5: the unlocked Stay(afterFightStay) a fight ends with, on the still frame.
        void endFight(Unit& unit) noexcept;
        void issueGroupWalk(Group& group, TilePos tile, std::optional<Direction> direction,
                            GroupOrderKind kind, bool forced = true, bool afterDeath = false);
        // orderGroupWalk's target for `vertex`: itself when the leader reaches it (or has no area to
        // compare), else the nearest tile it reaches within a fixed radius; none when there is no such tile.
        [[nodiscard]] std::optional<TilePos> reachableWalkTarget(const Group& group,
                                                                 TilePos vertex) const noexcept;
        // canGroupWalkTo's test for the leader and an on-map `tile`.
        [[nodiscard]] bool leaderReaches(const Unit& leader, TilePos tile) const noexcept;
        // Whether `hand` believes the on-map `tile` passable for `passability`: computePassability over the
        // player view (playerSurroundings), so a grey tile reads as remembered.
        [[nodiscard]] bool believesPassable(std::uint8_t hand, TilePos tile,
                                            Passability passability) const noexcept;
        // The march of an AttackUnit order on the living `target`, for the command and its repeat. False
        // when a ranged group finds no station: its order ends (None).
        bool issueGroupAttack(Group& group, EntityId<Unit> target, GroupOrderKind kind, bool forced);
        // KaM Remake OrderAttackUnit and CheckOrderDone, ranged: member `index` on its slot or in range of
        // `target` does not walk (false: it should). Its order is its own node; standing, it turns to the
        // target and its order faces there, so it searches there (rangedMaySearch); busy, it gives up its
        // action for a stay facing the formation's way, unless `aiming`. The attack tests the shot's
        // `minimum` range too, its repeat only the maximum.
        bool holdForShot(const Group& group, std::size_t index, const Unit& target, bool minimum, bool aiming,
                         bool forced = true);
        // The AttackHouse order on the living enemy `house`, for the command and its repeat: no walk, no
        // formation, the order tile unset.
        void issueGroupAttackHouse(Group& group, EntityId<House> house, GroupOrderKind kind);
        // ADR-0011 pkt 12 (group_ranged.cpp): the tile a ranged group shoots `target` from, the leader's
        // next tile when the target is within its ranged range, else the last node of the leader's route
        // to within maxRange100 of the target's next tile. None without a route.
        [[nodiscard]] std::optional<TilePos> rangedAttackStation(const Group& group, const Unit& target);
        // Whether `target`'s next tile is still within maxRange100 of `station` by either measure a station
        // is chosen with, so a target that did not move never makes the group re-station.
        [[nodiscard]] bool rangedStationReaches(TilePos station, const Unit& target) const noexcept;
        // Reorders group.members onto the slots of the order by the slot claim (assignMembersToSlots) from
        // each member's logicalTile() and returns the target of each slot. The leader keeps slot 0. After a
        // member's death (`afterDeath`) the claim follows group.direction instead of the approach to
        // group.orderTile, which may be stale or unset then.
        std::vector<TilePos> assignGroupSlots(Group& group, bool afterDeath);
        // Gives member `index` the walk to its formation slot.
        void orderMember(const Group& group, std::size_t index, bool forced = true);
        // `combat` is the group's GroupCombat stream of the tick, for the victim's answer to a Fight taken.
        void takeMemberOrder(EntityId<Unit> id, Unit& unit, core::RandomStream& combat);

        // Unit phase of tick() (unit_walk.cpp).
        void updateUnits();
        void updateUnit(EntityId<Unit> id, Unit& unit);
        // C1, C4: a person's condition drops by 1 at its phase of each decay period, not while it holds an
        // inn slot; at 0 or below it dies with no killer, also when it starts there. A unit inside a house
        // walks out first and dies once it stands outside, running no task meanwhile. True if it died.
        bool starve(EntityId<Unit> id, Unit& unit);
        // ADR-0011 pkt 13 (combat.md E14, house_attack.cpp): the next phase of a member's attack on a house,
        // once its action is over; in phase 0 the march to the house and its retry. `combat` is the update's
        // Combat stream, for a shooter's aim.
        void updateHouseAttack(EntityId<Unit> id, Unit& unit, core::RandomStream& combat);
        // economy-g1-production.md W1-W8 (citizen_home.cpp): a citizen some house type employs, outside a
        // group, finds a vacant house, walks to it and goes in, once its action is over.
        void updateGoHome(EntityId<Unit> id, Unit& unit);
        // economy-g5-market-panel.md D10, D12 (citizen_home.cpp): the worker of a house closed for worker
        // drops the home and its task, unless it is eating; a walk is abandoned first, and on a refused
        // abandon (pushed, exchanging) the worker tries again next tick.
        void leaveClosedHome(EntityId<Unit> id, Unit& unit);
        // economy-g4-people.md I1-I9 (inn.cpp): runs a unit's EatTask, and a hungry citizen or recruit idle
        // outside or resting in its barracks starts one; before updateGoHome, so the inn comes first.
        void updateEat(EntityId<Unit> id, Unit& unit);
        // I2, I4: a hungry citizen, recruit, serf or builder between tasks takes the nearest fitting inn and
        // sets out for it; false, with nothing changed, when it is not hungry or no inn fits.
        bool startEat(EntityId<Unit> id, Unit& unit);
        // I8 (inn.cpp): a hungry citizen or recruit inside its home with no inn in reach (startEat failed)
        // starts the walk-out loop; false, with nothing changed, otherwise.
        bool startHungryWalk(Unit& unit);
        // I8: runs a unit's HungryWalkTask; before updateEat, so a loop restarted or ended this tick runs
        // only from the next.
        void updateHungryWalk(EntityId<Unit> id, Unit& unit);
        // I2: startEat for a free serf or builder before the logistics or builder pass gives it work; a
        // success ends its idle stay.
        bool sendToEat(EntityId<Unit> id, Unit& unit);
        // I4: a Done inn with food in an input slot and a free eater slot.
        [[nodiscard]] bool innSeats(const House& house) const;
        // I9: a dying unit gives its inn slot back.
        void releaseInnSlot(EntityId<Unit> id, const Unit& unit);
        // Load check: an EatTask's inn, phase and slot agree with the unit and the inn.
        [[nodiscard]] bool eatTaskHolds(EntityId<Unit> id, const Unit& unit) const;
        // Load check: every held slot of a house is an inn slot of a living unit whose EatTask holds it.
        [[nodiscard]] bool innSlotsHold(EntityId<House> id, const House& house) const;
        // C1, C2 (house_work.cpp): a worker inside its home with no task or a WorkTask runs its house's
        // indoor cycle, after updateGoHome; a house with field work makes a plan instead.
        void updateWork(EntityId<Unit> id, Unit& unit);
        // L18 (deliver.cpp): the next phase of a carrier's DeliverTask, after updateWork; a free serf left
        // inside a house steps out (L23).
        void updateDeliver(EntityId<Unit> id, Unit& unit);
        // ADR-0018 point 8 (build_task.cpp): a builder's BuildTask after updateDeliver, the walk to its
        // plan's target tile (A5); at a house plan's entrance openSite, then updateDig.
        void updateBuild(EntityId<Unit> id, Unit& unit);
        // S4 (build_dig.cpp): the builder on the plan's entrance tile. P5 still holding, the plan closes into
        // a Fenced site the task then holds, and the builder stays 2 ticks; else the plan is removed
        // (PlanRemoved) and the task ends. No event for the site.
        void openSite(EntityId<Unit> id, Unit& unit, BuildTask& task);
        // Whether the plan still passes P5-P7 without its own keys blocking its tiles, on the live ground or
        // through its hand's view; the index ends as it began (plan.cpp).
        [[nodiscard]] bool housePlanHolds(EntityId<HousePlan> id, bool live);
        // Whether the field or road plan still passes P9/P10 through its hand's view, the plan itself left
        // out (build_task.cpp).
        [[nodiscard]] bool fieldPlanHolds(const FieldPlan& plan) const;
        // S5-S7 (build_dig.cpp): walk to the next footprint tile, kDigTicks of work with the flattens, then
        // the tile is Digged. An unreachable tile ends the task and leaves the site Fenced; after the last
        // one updateWalkOut.
        void updateDig(EntityId<Unit> id, Unit& unit, BuildTask& task);
        // S9 (build_dig.cpp): the builder walks to siteExitTile, else below the entrance; when the walk
        // ends, or none starts, dropBuild turns the site Wood and ends the task.
        void updateWalkOut(EntityId<Unit> id, Unit& unit, BuildTask& task, const House& site);
        // S12, S13 (build_hit.cpp): pick a hit spot and walk to it, then hit the site kHitsPerSpot times
        // facing it, and pick again; each hit builds the site in (S14, S15). A site gone, no longer Wood or
        // Stone or dry at a cycle's start (S17), no spot left, a walk that ends away from the spot or the
        // last hit ends the task.
        void updateHit(EntityId<Unit> id, Unit& unit, BuildTask& task);
        // F1, F2, F3, F6 (build_field.cpp): the builder on a road or corn plan's tile closes the plan and
        // runs the kind's phases, each effect at its start and then a locked stay; the task ends after the
        // last phase.
        void startFieldWork(EntityId<Unit> id, Unit& unit, BuildTask& task);
        void updateFieldWork(EntityId<Unit> id, Unit& unit, BuildTask& task);
        void updateCornWork(Unit& unit, BuildTask& task);
        void updateWineWork(Unit& unit, BuildTask& task);
        // The tile's lock, overlay or objects changed under a field's work.
        void refreshFieldWork(TilePos tile);
        // F8: a field task ending early releases the tile's lock; the dig overlay stays.
        void dropFieldWork(const BuildTask& task);
        // F2, TER:3309-3339: the objects the new road on `road` removes, by their KillByRoad rule.
        void killObjectsByRoad(TilePos road);
        // S2, S22 (world.cpp): at the first hit in Stone, the footprint of `site` turns House, once; units
        // standing on it move below the entrance or to the nearest free tile there, keeping their task.
        void lockSiteFootprint(const House& site);
        // S20 (world.cpp): the site turns Done, its footprint House (S2), its inputs demanded and the types
        // it releases unlocked; the objects blocking the diagonal steps off the entrance go (research 2.13)
        // and every builder hitting it is free (S19).
        void completeSite(House& site);
        // One flatten of a dug tile's terrain (terrain_flatten.cpp).
        void flattenSiteTile(TilePos tile);
        // S6: the Digged tiles of the site a digging builder holds, which only it may walk on; none for any
        // other unit.
        [[nodiscard]] std::optional<TileMask> digWalkMask(const Unit& unit) const;
        [[nodiscard]] bool digWalkable(const Unit& unit, TilePos tile) const;
        // C3, C4 (house_work.cpp): one step of a Field plan, inside or outside. A failure hands the worker
        // to updateGoHome without the ware.
        void updateFieldWork(EntityId<Unit> id, Unit& unit, WorkTask& task);
        // (house_work.cpp) Worker `id`'s field work plan as a Field task, a Rest task without one, from the
        // planner of the house's field kinds. With `lost`, C5's other target of the same action instead,
        // `lost`'s target skipped.
        [[nodiscard]] WorkTask planFieldWork(EntityId<Unit> id, House& house,
                                             const data::HouseEconomy& economy,
                                             const WorkTask* lost = nullptr);
        // E1-E3 (economy-g3-production.md): sets house `home`'s exhaustion reason and reports it when it goes
        // from none to a value; a set reason stays until `reason` is None.
        void setExhaustion(EntityId<House> home, House& house, HouseExhaustion reason);
        // T1-T4: the woodcutter's chop or plant plan; it sets or clears the house's "no trees" reason (H6),
        // except with `lost`.
        [[nodiscard]] WorkTask planWoodcutterWork(EntityId<Unit> id, House& house,
                                                  const data::HouseEconomy& economy, const WorkTask* lost);
        // W1-W3, W8 (economy-g3-production.md §4): the stonemason's dig plan, a stand in the search area
        // under a stone tile drawn uniformly; none while the stone output is full. With `lost`, a retarget
        // that skips its stand and the output gate. A fresh search sets or clears the stone reason (E2).
        [[nodiscard]] WorkTask planStoneWork(EntityId<Unit> id, House& house,
                                             const data::HouseEconomy& economy, const WorkTask* lost);
        // W1-W4 (economy-g3-production.md §4): the fisherman's catch plan, a free stand in the search area
        // and a direction to a neighbour in water holding a shoal with fish, drawn uniformly over the pairs;
        // the target is that neighbour. None while the fish output is full. With `lost`, a retarget that
        // skips its stand and target pair and the output gate. A fresh search sets or clears the "too far"
        // or "cannot catch" reason (E2).
        [[nodiscard]] WorkTask planFishWork(EntityId<Unit> id, House& house,
                                            const data::HouseEconomy& economy, const WorkTask* lost);
        // S1, S2: the shoal with the most fish in the water body of `tile`, the lower slot on a tie; none
        // without water there or fish in it.
        [[nodiscard]] EntityId<Unit> fishShoal(TilePos tile) const noexcept;
        // W1-W3, W7 (economy-g3-production.md §4): the farmer's cut or sow plan, a corn field without an
        // overlay in the search area, ripe to cut or cut to sow, drawn uniformly from the near ones first;
        // only sowing while the corn output is full. With `lost`, a retarget that skips its target.
        [[nodiscard]] WorkTask planFarmWork(EntityId<Unit> id, const House& house,
                                            const data::HouseEconomy& economy, const WorkTask* lost);
        // W1-W3, W8: the vintner's harvest plan, a ripe wine field without an overlay in the search area,
        // drawn as planFarmWork's; none while the wine output is full. With `lost`, a new search that skips
        // its target and the output gate.
        [[nodiscard]] WorkTask planWineWork(EntityId<Unit> id, const House& house,
                                            const data::HouseEconomy& economy, const WorkTask* lost);
        // W1-W3: a `kind` field without an overlay in the search area, cut (age 0) when `cut`, ripe when
        // `ripe`, not under a person in a locked action nor `lost`'s target, drawn uniformly from those
        // within 5 tiles of the door first.
        [[nodiscard]] std::optional<TilePos> drawField(EntityId<Unit> id, const House& house,
                                                       const data::HouseEconomy& economy,
                                                       const WorkTask* lost, FieldKind kind, bool cut,
                                                       bool ripe);
        // The effect of a Field plan at the end of its swing, in walk area `area` (C3-C5).
        void fieldEffect(WorkTask& task, AreaId area);
        // T2: the tile a woodcutter in walk area `area` fells the tree on `tree` from, if any; none while a
        // person in a locked action stands on one of the four tiles round its vertex the woodcutter reaches.
        [[nodiscard]] std::optional<TilePos> cuttingPoint(TilePos tree, AreaId area) const noexcept;
        // T2 with a full tree of a felled species on `tree`: cuttingPoint() then.
        [[nodiscard]] std::optional<TilePos> fellingStand(TilePos tree, AreaId area) const noexcept;
        // C5: whether a Field plan's target still holds, for a worker in walk area `area` (T2, T5, the
        // planting spot free of a locked person).
        [[nodiscard]] bool canWorkAt(const WorkTask& task, AreaId area) const noexcept;
        // H5 (citizen_home.cpp): the house phase of tick(), after the units, counts down the unstaffed
        // houses with a worker post and reports HouseUnstaffed.
        void updateHouses();
        // W6, P2: a unit inside a house stands, idle, on the free tile `tile`, which it then holds.
        void standOutside(EntityId<Unit> id, Unit& unit, TilePos tile);
        // P2: a unit inside a house destroyed this tick, with its entrance tile.
        void evictWorker(EntityId<Unit> id, TilePos entrance);
        // W1-W3: the nearest vacant house the unit can walk to becomes its home, then walkHome().
        void seekHome(EntityId<Unit> id, Unit& unit, GoHomeTask& task);
        // W4, W6: enters on the tile below the entrance, else walks there or waits for a route.
        void walkHome(EntityId<Unit> id, Unit& unit, GoHomeTask& task);
        // I5: the food checks from the one after the slot's last meal; the next meal, or the slot freed and
        // the Leave phase.
        void serveEater(EntityId<Unit> id, Unit& unit, EatTask& task, House& inn);
        // A shooter's phases of it, the house alive and the previous action over.
        void updateRangedHouseAttack(EntityId<Unit> id, Unit& unit, MemberOrderTask& order,
                                     const House& house, core::RandomStream& combat);

        // ADR-0011 pkt 14 (combat.md E15, storm.cpp): the row's wait, then a step straight on in the unit's
        // direction on every node, the last tile of the stamina walked. On a node after a step an enemy
        // within the storm's range starts a fight; the run's end, a tile it cannot step to or the stamina
        // spent, leaves the unit idle. `combat` is the update's Combat stream.
        void updateStorm(EntityId<Unit> id, Unit& unit, StormAction& storm, core::RandomStream& combat);

        void completeStep(Unit& unit) noexcept;
        // After the step advance: an entry step (enterHouse) that has just ended takes the unit inside, and
        // onto its barracks' recruit list when that is its home.
        bool finishEntry(EntityId<Unit> id, Unit& unit);
        // False when the walk is over: the route is done or its next step cannot be taken at all. `combat`
        // is the update's Combat stream, for the interactions.
        [[nodiscard]] bool updateWalk(EntityId<Unit> id, Unit& unit, WalkAction& walk,
                                      core::RandomStream& combat);
        // Without `enterVertex` a diagonal step leaves its vertex to updateUnit's step-0 branch.
        void startStep(EntityId<Unit> id, Unit& unit, Direction direction, std::uint16_t ticks,
                       bool enterVertex = true) noexcept;
        void stand(Unit& unit) const noexcept;
        [[nodiscard]] Passability passabilityOf(UnitType type) const noexcept;
        // The Pathfinder's route from `from` to `goal` for the unit's type, as WalkAction::route codes; empty
        // when `from` meets the goal, none without a route or for one too long to save. `avoidLocked` is
        // RouteQuery's avoid mode, which takes a road walk off the road at a cost (R5).
        [[nodiscard]] std::optional<std::vector<std::uint8_t>> planRoute(const Unit& unit, TilePos from,
                                                                         RouteGoal goal,
                                                                         bool avoidLocked = false,
                                                                         RouteMode mode = RouteMode::Free);
        // L11: the geometric length x 100 (straight step 100, diagonal 141) of the Pathfinder's route from
        // `from` to the tile `to` on foot (Free) or by road only (any other mode); none without a route.
        [[nodiscard]] std::optional<std::int32_t> routeLength100(TilePos from, TilePos to, RouteMode mode);
        [[nodiscard]] PathView pathView() const noexcept;
        // Replaces the walk's route with one from the unit's tile to its new goal; false without a route.
        [[nodiscard]] bool takeNewGoal(const Unit& unit, WalkAction& walk);
        // walkUnitTo() without the goal checks; `house` is the walk's house, empty for a tile goal.
        [[nodiscard]] bool startWalkTo(EntityId<Unit> id, const RouteGoal& goal, EntityId<House> house,
                                       RouteMode mode);
        // The walk's goal for a new route or the end test: the house's cells for a walk to a house that
        // still resolves, else the target, or the route's end for a walk without a goal.
        [[nodiscard]] RouteGoal routeGoalOf(const Unit& unit, const WalkAction& walk) const;

        // Interactions at a held tile (unit_interaction.cpp, ADR-0009 pkt 3, movement review §5.1).
        struct InteractionContext;
        enum class InteractionResult : std::uint8_t;
        // A walker on a node whose next tile or crossed vertex is held: the rows in their fixed order
        // (kInteractionRows), until one decides.
        void interact(EntityId<Unit> id, Unit& unit, WalkAction& walk, Direction direction,
                      core::RandomStream& random, core::RandomStream& combat);
        // The one UnitMove stream of a walker's update (movement review §5.4).
        [[nodiscard]] core::RandomStream moveRandom(EntityId<Unit> id) const noexcept;
        // The one Combat stream of a unit's update (ADR-0011 pkt 2).
        [[nodiscard]] core::RandomStream combatRandom(EntityId<Unit> id) const noexcept;
        // KaM Remake CheckForObstacle, on a node before its step: the next tile became impassable for the
        // unit's type, or the diagonal step blocked. A side step around it, else a new route from the
        // unit's tile to the same goal (a fresh walk, from the next tick), else the walk ends.
        enum class ObstacleCheck : std::uint8_t { Clear, ReRouted, NoRoute };
        [[nodiscard]] ObstacleCheck checkForObstacle(Unit& unit, WalkAction& walk,
                                                     core::RandomStream& random);
        // Row 7's step aside around `blocked`, the next node, also for an obstacle there; false when there
        // is no tile to take.
        [[nodiscard]] bool sideStep(Unit& unit, WalkAction& walk, TilePos blocked,
                                    core::RandomStream& random) const;
        InteractionResult waitVertex(InteractionContext& context);
        InteractionResult waitReserved(InteractionContext& context);
        InteractionResult waitAnimal(InteractionContext& context);
        InteractionResult waitDoorway(InteractionContext& context);
        InteractionResult checkPushing(InteractionContext& context);
        InteractionResult tryPush(InteractionContext& context);
        InteractionResult tryExchange(InteractionContext& context);
        InteractionResult checkPushed(InteractionContext& context);
        InteractionResult tryDodge(InteractionContext& context);
        InteractionResult tryAvoid(InteractionContext& context);
        InteractionResult trySideStep(InteractionContext& context);
        InteractionResult markWaiting(InteractionContext& context);
        // KaM Remake SmoothDiagSideStep, on a node before its step: two diagonal steps that make one
        // straight line of two tiles become two straight steps when the tile between is passable and free.
        void smoothDiagSideStep(const Unit& unit, WalkAction& walk) const;
        // KaM Remake SetActionWalkPushed: a Pushed walk of one step to `tile`, a neighbour of the unit's
        // tile; JamMeter +perPush on both tiles.
        [[nodiscard]] WalkAction walkAside(const Unit& unit, TilePos tile);
        void addJam(TilePos tile, std::uint32_t amount) noexcept;
        // A walker that agreed on an exchange: true when it starts or keeps waiting for it, false when its
        // partner no longer agrees and the flag is dropped.
        [[nodiscard]] bool updateExchange(EntityId<Unit> id, Unit& unit, WalkAction& walk,
                                          Direction direction, std::uint16_t ticks);
        // Starts both steps of an agreed exchange, `unit` going `direction` onto the partner's tile and back,
        // the occupancy swapped in one go; a diagonal takes the vertex for both.
        void beginExchange(EntityId<Unit> id, Unit& unit, WalkAction& walk, std::uint16_t ticks,
                           EntityId<Unit> partnerId, Unit& partner, WalkAction& theirs,
                           std::uint16_t partnerTicks, Direction direction) noexcept;
        // Combat hook (ADR-0011 pkt 4, combat.md E4): an opponent fighting an enemy is not exchanged with.
        // False until C3a brings the fight it asks about.
        [[nodiscard]] bool fightBlocksExchange(const Unit& unit, const Unit& opponent) const noexcept;
        // ADR-0011 pkt 4 (combat.md E4): an enemy warrior that sees an enemy (its checkForEnemy, drawing from
        // the walker's `combat` stream) is not pushed.
        [[nodiscard]] bool enemyBlocksPush(const Unit& unit, EntityId<Unit> opponentId, Unit& opponent,
                                           core::RandomStream& combat);

        // Animals (animal_steer.cpp, ADR-0009 pkt 9).
        // A finished Stay or an aborted Steer: the stuck test, then a new Steer or the VanishTask.
        void onAnimalActionDone(Unit& unit) const;
        // False when the step does not advance this tick: a U-turn along the diagonal just walked (`arrived`
        // in this update) only reserves its tile, and takes the crossed vertex in a later update.
        [[nodiscard]] bool updateSteer(EntityId<Unit> id, Unit& unit, SteerAction& steer, bool arrived);
        [[nodiscard]] bool canStepTo(const Unit& unit, Direction direction) const noexcept;
        [[nodiscard]] bool isStuck(const Unit& unit) const noexcept;
        [[nodiscard]] bool canSteer(UnitType type) const noexcept;
        // Kills the unit and frees its tiles at once, so a unit updated later in the same tick may take them.
        void vanish(EntityId<Unit> id, const Unit& unit) noexcept;
        // Frees the slots of the units, groups, projectiles, houses and deliveries killed this tick (ADR-0002
        // point 6).
        void sweepUnits();
        // Projectile phase of tick() (projectile.cpp, ADR-0011 pkt 2, 8).
        void updateProjectiles();
        // Step 10a (ADR-0029): the fog sources diffed against the units and houses.
        void updateFog();
        // Step 10a, after updateFog (ADR-0029 "plans rechecked when they become visible"): a plan whose plan
        // grid (a house's area and ring) or tile changed in its hand's view this tick is checked again
        // through the view; failing ones are removed (PlanRemoved), house plans then field plans, in slot
        // order.
        void recheckPlans();
        // Per hand X, the hands Y with alliance(X, Y) == Ally, from m_enemies.
        [[nodiscard]] FogReceivers fogReceivers() const noexcept;
        // The landing's effect (ADR-0011 pkt 8): hit-test, proximity roll, a unit's damage or a house's.
        void landProjectile(EntityId<Projectile> id, const Projectile& projectile);

        // Hit points and death (unit_death.cpp, ADR-0011 pkt 9-10).
        // Step 0 of the tick: +1 hit point on the regeneration phase, for every unit not dying.
        void regenerateHitPoints() noexcept;
        // Count(Die, direction) of the unit; 0 without data.
        [[nodiscard]] std::uint32_t dieTicks(const Unit& unit) const noexcept;
        // The locked stay and the Animating DieTask from this tick; with no die animation the corpse is
        // removed at once.
        void startDying(EntityId<Unit> id, Unit& unit);
        // A DieTask's part of the unit's update; false when the update ends here.
        [[nodiscard]] bool updateDying(EntityId<Unit> id, Unit& unit);
        // vanish() with the UnitRemoved event, for a corpse closing or an animal vanishing.
        void removeUnit(EntityId<Unit> id, const Unit& unit);
        // Takes the unit out of its group: a new flag bearer, the units per row, the slots, the repeat of
        // the order (S21); an empty group dies.
        void leaveGroup(EntityId<Unit> id, Unit& unit);

        TerrainState m_terrainState;
        // Definitions, not state: neither saved nor hashed.
        data::HouseTypeTable m_houseTypes;
        UnitDefinitions m_unitDefinitions;
        TreeRules m_treeRules;
        std::vector<data::HouseEconomy> m_houseEconomy;
        data::FieldStages m_fieldStages;
        data::WareTable m_wares;
        data::MarketRatios m_marketRatios;
        data::WareDistribution m_wareDistribution;
        // The type keyed `serf`, the only carrier (L16); none, no logistics.
        std::optional<UnitType> m_serfType;
        // The type keyed `builder` (A1); none, no builders.
        std::optional<UnitType> m_builderType;
        // By UnitChooser, the types of the first house type with `trains` (School) or `equips` (Barracks),
        // in UI order; empty without one.
        std::array<std::vector<UnitType>, kUnitChooserCount> m_unitChoiceTypes;
        BuildWares m_buildWares;
        // By unit type id, the ware ids of its equip cost, one piece each (B5); kWareCount for a key that
        // names no ware.
        std::vector<std::vector<std::uint8_t>> m_equipCosts;

        Pool<House> m_houses{kMaxHouses};
        Pool<Unit> m_units{kMaxUnits};
        Pool<Group> m_groups{kMaxGroups};
        Pool<Projectile> m_projectiles{kMaxProjectiles};
        Pool<Delivery> m_deliveries{kMaxDeliveries};
        std::vector<EntityId<Unit>> m_foodDemands; // foodDemands()
        Pool<HousePlan> m_housePlans{kMaxHousePlans};
        Pool<FieldPlan> m_fieldPlans{kMaxFieldPlans};
        std::uint32_t m_tick = 0;
        std::uint64_t m_seed = 0;
        std::array<HandController, kMaxPlayers> m_handControllers{};
        // Per hand, bit `other` set when the hand sees hand `other` as an enemy; never its own bit.
        std::array<std::uint32_t, kMaxPlayers> m_enemies;
        // Per hand, bit `type` set once the type is unlocked (K1, K3); no bit at or past the type count.
        std::array<std::uint32_t, kMaxPlayers> m_houseUnlocked{};
        std::array<std::array<HouseLock, kMaxLockableHouseTypes>, kMaxPlayers> m_houseLocks{};
        // The unlock rules of one completed type (ADR-0026): bit `type` set for each type they grant or turn
        // from Blocked to Default. No bit at or past the type count.
        struct UnlockRuleMasks {
            std::uint32_t granted = 0;
            std::uint32_t toDefault = 0;
        };
        // Per hand, by completed type: setUnlockRule, applied in unlockReleasedHouses.
        std::array<std::array<UnlockRuleMasks, kMaxLockableHouseTypes>, kMaxPlayers> m_unlockRules{};
        // Per hand, bit `type` set while the unit type is locked; no bit at or past the type count.
        std::array<std::uint64_t, kMaxPlayers> m_unitLocks{};
        std::array<bool, kMaxPlayers> m_townHallMilitiaLocks{};
        // Per hand, bit `ware` set while trade in the ware is locked.
        std::array<std::uint32_t, kMaxPlayers> m_tradeLocks{};
        // Per hand, by UnitChooser (X1).
        std::array<std::array<UnitType, kUnitChooserCount>, kMaxPlayers> m_unitChoices{};
        // Per hand, [row][slot] of m_wareDistribution (R1); 0 past the table.
        using DistributionValues =
            std::array<std::array<std::uint8_t, data::kDistributionSlots>, data::kDistributionRows>;
        std::array<DistributionValues, kMaxPlayers> m_distribution{};
        // handStats()
        std::array<HandStats, kMaxPlayers> m_handStats;
        // The chart history is not recountable from the entities, so it is state of its own; one period and
        // one count for all hands keep their series aligned on a shared time axis.
        std::uint32_t m_chartPeriod = 0;
        std::uint32_t m_chartSampleCount = 0;
        std::array<HandChart, kMaxPlayers> m_charts;
        // Per hand (ADR-0025): the mission's goals, set once at setup, and what they decided.
        std::array<std::vector<Goal>, kMaxPlayers> m_goals;
        std::array<HandOutcome, kMaxPlayers> m_outcomes{};
        // Bit `hand` set once HandAbsent named the hand (handAbsent()); no bit at or past kMaxPlayers.
        std::uint32_t m_absentHands = 0;
        EventState m_missionEvents;   // ADR-0031: the mission's events and the message logs they wrote
        JamMeter m_jam;               // per tile of the terrain
        FogState m_fog;               // per tile of the terrain; its viewers are derived
        std::vector<TreeAge> m_trees; // by strictly ascending tile
        std::vector<FallingTree> m_fallingTrees; // in felling order
        std::vector<FieldEntry> m_fields;        // by strictly ascending tile
        // The field registry's change journal, as Terrain::tileWrites: per changing write the tile and its
        // entry before it, in write order. Transient: cleared at the start and drained at the end of a tick.
        std::vector<std::pair<std::uint32_t, std::optional<FieldEntry>>> m_fieldWrites;
        std::vector<IssuedCommand> m_pending; // in enqueue order; saved and hashed
        std::vector<WorldEvent> m_events;     // of the current or last tick(); output, never saved or hashed
        // The unit updateUnits() is updating, empty outside it; never saved or hashed.
        EntityId<Unit> m_updating;
        // The unit whose update has passed its step-0 rule but not yet advanced its step, empty elsewhere:
        // only there may a step started from a standstill take its vertex at step 0 (leaveHouse, F-164).
        // Never saved or hashed.
        EntityId<Unit> m_advancing;
        // L14: a change since the last logistics pass may give it a new result; a new world starts dirty.
        // Saved and hashed, as the pass also sends a hungry free serf to eat; the schedule mode is neither.
        bool m_logisticsDirty = true;
        bool m_logisticsEveryTick = false;
        // Logistics owns the flag; the one place to hook once it moves into the logistics state struct.
        void markLogisticsDirty() noexcept { m_logisticsDirty = true; }
        // Settles the pending terrain changes and marks the logistics dirty when there were any.
        void applyTerrainDirty();

        // Derived from the state above, never saved or hashed.
        UnitOccupancy m_occupancy;
        VertexOccupancy m_vertexOccupancy;
        UnitSnapshot m_previousSnapshot;
        UnitSnapshot m_currentSnapshot;
        ProjectileSnapshot m_projectileSnapshot;
        // Bucket tick mod kTreeGrowthPeriod: the tiles of the trees younger than full that grow in that tick,
        // ascending.
        std::array<std::vector<std::uint32_t>, kTreeGrowthPeriod> m_growthWheel;
        // Bucket tick mod kFieldGrowthPeriod: tiles of growing fields, ascending and unique. An entry whose
        // field is gone or no longer grows is dropped when its bucket comes up.
        std::array<std::vector<std::uint32_t>, kFieldGrowthPeriod> m_fieldWheel;
        // Work buffers only: a route never depends on an earlier search.
        Pathfinder m_pathfinder;
        std::vector<PlanKey> m_planKeys;
        std::vector<PlanOnTile> m_planOnTile;
    };

}
