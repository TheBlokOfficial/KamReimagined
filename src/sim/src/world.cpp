#include "footprint_pos.hpp"
#include "ware_slot.hpp"

#include <kr/core/archive.hpp>
#include <kr/core/random.hpp>
#include <kr/sim/placement.hpp>
#include <kr/sim/rng_domain.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace kr::sim {

    namespace {

        [[maybe_unused]] constexpr std::uint32_t kOccupancyCheckInterval = 64;

        // Commands that need the issuing hand.
        template <class T>
        constexpr bool kNeedsHand =
            std::is_same_v<T, OrderGroupWalk> || std::is_same_v<T, OrderGroupHalt> ||
            std::is_same_v<T, OrderGroupFormation> || std::is_same_v<T, OrderGroupAttackUnit> ||
            std::is_same_v<T, OrderGroupAttackHouse> || std::is_same_v<T, OrderGroupStorm> ||
            std::is_same_v<T, PlaceHousePlan> || std::is_same_v<T, RemoveHousePlan> ||
            std::is_same_v<T, AddFieldPlan> || std::is_same_v<T, RemoveFieldPlan> ||
            std::is_same_v<T, SetRepair> || std::is_same_v<T, DemolishHouse> ||
            std::is_same_v<T, SetWareOrder> || std::is_same_v<T, SchoolEnqueue> ||
            std::is_same_v<T, SetUnitChoice> || std::is_same_v<T, SchoolRemove> ||
            std::is_same_v<T, SchoolMove> || std::is_same_v<T, EquipWarriors> ||
            std::is_same_v<T, SetRallyPoint> || std::is_same_v<T, OrderGroupFeed> ||
            std::is_same_v<T, SetMarketWares> || std::is_same_v<T, SetMarketAmount> ||
            std::is_same_v<T, SetDeliveryMode> || std::is_same_v<T, SetHouseAccept> ||
            std::is_same_v<T, SetBarracksRecruitAccept> || std::is_same_v<T, SetWareDistribution> ||
            std::is_same_v<T, SetClosedForWorker> || std::is_same_v<T, SetHouseTakeOut> ||
            std::is_same_v<T, SetWoodcutterMode>;

        // Calls `visit(x, y)` for every tile of `plan` at house position (x, y) that lies inside `terrain`.
        template <class Visit>
        void forEachPlanTile(const Terrain& terrain, const data::HousePlan& plan, std::int32_t x,
                             std::int32_t y, Visit&& visit) {
            for (std::size_t row = 0; row < data::kHousePlanSize; ++row) {
                for (std::size_t column = 0; column < data::kHousePlanSize; ++column) {
                    const std::int32_t tileX = x + static_cast<std::int32_t>(column) -
                                               static_cast<std::int32_t>(data::kHousePlanPositionColumn);
                    const std::int32_t tileY = y + static_cast<std::int32_t>(row) -
                                               static_cast<std::int32_t>(data::kHousePlanPositionRow);
                    if (plan[row][column] != data::HousePlanTile::None &&
                        terrain.containsTile(tileX, tileY)) {
                        visit(tileX, tileY);
                    }
                }
            }
        }

        // S21: a ruin's rubble objects, kRubbleObject + random(kRubbleVariants) (KaM Remake r16397).
        constexpr std::uint8_t kRubbleObject = 68;
        constexpr std::int32_t kRubbleVariants = 6;

        // S21: rubble lies on a plan tile whose 2x2 block with its left, upper and upper-left neighbours
        // is all footprint, so it stays inside the house outline.
        bool rubbleTile(const data::HousePlan& plan, std::size_t row, std::size_t column) noexcept {
            const auto footprint = [&plan](std::size_t r, std::size_t c) {
                return plan[r][c] != data::HousePlanTile::None;
            };
            return row > 0 && column > 0 && footprint(row, column) && footprint(row, column - 1) &&
                   footprint(row - 1, column) && footprint(row - 1, column - 1);
        }

        constexpr std::uint8_t lockBit(TileLock lock) noexcept {
            return static_cast<std::uint8_t>(1U << static_cast<unsigned>(lock));
        }

        // The locks a house's plan tiles may carry in `state` (ADR-0018 point 5), a lockBit each.
        constexpr std::uint8_t footprintLocks(BuildState state) noexcept {
            switch (state) {
            case BuildState::Fenced:
                return static_cast<std::uint8_t>(lockBit(TileLock::Fenced) | lockBit(TileLock::Digged));
            case BuildState::Wood:
                return lockBit(TileLock::Digged);
            case BuildState::Stone:
                // The tiles turn House at the first hit in Stone, not at the switch to Stone (S2, S15).
                return static_cast<std::uint8_t>(lockBit(TileLock::Digged) | lockBit(TileLock::House));
            case BuildState::Done:
                return lockBit(TileLock::House);
            }
            return 0;
        }

        constexpr std::uint8_t kFootprintLocks =
            footprintLocks(BuildState::Fenced) | lockBit(TileLock::House);

        // The invariants insertBuiltHouse and the build steps keep, for a loaded world: known types, owners
        // below kMaxPlayers, and Fenced, Digged and House locks on exactly the plan tiles of the houses, each
        // a lock its build state allows (where plans overlap, one both allow). Wares and demand only in the
        // slots the type has, stock only in a house that accepts wares without a recipe or a market, market
        // state only in a market, no more reserved
        // than stored (L21), a worker only in a type with one (the worker itself is checked once the units
        // are loaded), ware orders only in the output slots of a type with orders (O2).
        bool housesMatchTerrain(const Terrain& terrain, const Pool<House>& houses,
                                const data::HouseTypeTable& types,
                                std::span<const data::HouseEconomy> economy) {
            bool valid = true;
            std::vector<std::uint8_t> planned(terrain.locks().size(), 0);
            houses.forEach([&](EntityId<House>, const House& house) {
                // A house may stand partly off the map (a mission's SET_STOCK at an edge), so only the anchor
                // is bounded, by a plan's size; that also keeps the plan tile arithmetic from overflowing.
                constexpr auto margin = static_cast<std::int32_t>(data::kHousePlanSize);
                if (house.type >= types.types.size() || house.owner >= kMaxPlayers || house.x < -margin ||
                    house.x > terrain.width() + margin || house.y < -margin ||
                    house.y > terrain.height() + margin) {
                    valid = false;
                    return;
                }
                const data::HouseEconomy* row = house.type < economy.size() ? &economy[house.type] : nullptr;
                const std::size_t inputs = row != nullptr ? row->inputs.size() : 0;
                const std::size_t outputs = row != nullptr ? row->outputs.size() : 0;
                // L2: a Wood or Stone site of any type holds wood and stone in slots 0 and 1, a Fenced none.
                const std::size_t held = house.buildState == BuildState::Done     ? inputs
                                         : house.buildState == BuildState::Fenced ? 0
                                                                                  : 2;
                for (std::size_t slot = 0; slot < data::kHouseWareSlots; ++slot) {
                    valid =
                        valid && (slot < held || (house.wareIn[slot] == 0 && house.openDemand[slot] == 0 &&
                                                  house.inTransitDemand[slot] == 0));
                    valid = valid && (slot < outputs || house.wareOut[slot] == 0) &&
                            house.reservedOut[slot] <= house.wareOut[slot];
                }
                const auto none = [](const auto& counts) {
                    return std::ranges::all_of(counts, [](auto n) { return n == 0; });
                };
                valid = valid && (types.types[house.type].accepts != data::HouseAccepts::None ||
                                  types.types[house.type].market || none(house.stock));
                valid = valid && (types.types[house.type].market ||
                                  (house.marketFrom == kNoWare && house.marketTo == kNoWare &&
                                   house.marketAmount == 0 && none(house.marketOut)));
                valid = valid &&
                        ((house.buildState == BuildState::Done && types.types[house.type].acceptsWares()) ||
                         (house.deliveryMode == DeliveryMode::Delivery &&
                          house.pendingMode == DeliveryMode::Delivery && house.modeAt == 0));
                // An armor workshop refuses only its own inputs (D8).
                const auto refusesOnlyInputs = [&] {
                    for (std::size_t ware = 0; ware < kWareCount; ++ware) {
                        if (house.notAccept[ware] &&
                            (!refusesInputs(types, house) ||
                             wareSlot(economy, house.type, true, static_cast<std::uint8_t>(ware)) >=
                                 data::kHouseWareSlots)) {
                            return false;
                        }
                    }
                    return true;
                };
                valid = valid &&
                        (isStockTarget(types, house) || (refusesOnlyInputs() && none(house.notTakeOut))) &&
                        (isBarracks(types, house) || !house.notAcceptRecruit);
                // Equipping may use a barracks' reserved pieces (House::reserved).
                for (std::size_t ware = 0; ware < kWareCount; ++ware) {
                    valid = valid && (isBarracks(types, house) || house.reserved[ware] <= house.stock[ware]);
                }
                valid = valid && (house.worker.empty() || (row != nullptr && row->worker.has_value()));
                const data::HouseTypeDefinition& type = types.types[house.type];
                for (std::size_t slot = 0; slot < data::kHouseWareSlots; ++slot) {
                    valid = valid && (house.order[slot] == 0 || (type.orders && slot < type.outputs.size()));
                }
                valid =
                    valid && ((row != nullptr && row->beasts) ||
                              std::ranges::all_of(house.beastAge, [](std::uint8_t age) { return age == 0; }));
                const std::uint8_t allowed = footprintLocks(house.buildState);
                bool onMap = false;
                forEachPlanTile(terrain, types.types[house.type].plan, house.x, house.y,
                                [&](std::int32_t x, std::int32_t y) {
                                    std::uint8_t& tile = planned[terrain.tileIndex(x, y)];
                                    tile = tile == 0 ? allowed : static_cast<std::uint8_t>(tile & allowed);
                                    valid = valid && tile != 0;
                                    onMap = true;
                                });
                valid = valid && onMap;
            });
            // planned is 0 off every plan, else the locks allowed there; RoadWork and FieldWork are not
            // checked here.
            const std::span<const std::uint8_t> locks = terrain.locks();
            for (std::size_t i = 0; valid && i < locks.size(); ++i) {
                const std::uint8_t bit =
                    locks[i] <= kTileLockMax ? lockBit(static_cast<TileLock>(locks[i])) : 0;
                valid = planned[i] == 0 ? (bit & kFootprintLocks) == 0 : (bit & planned[i]) != 0;
            }
            return valid;
        }

        // L5: Z, the pieces of an input a house wants in stock, queued and on their way together.
        constexpr std::int32_t kInputDemandCap = 5;
        // D8: the town hall's limit of gold asked for and not yet in stock; its total is its maxGold.
        constexpr std::int32_t kTownHallQueuedCap = 30;

        // A bit per hand in a World::m_enemies row.
        constexpr std::uint32_t kAllHands = (1U << kMaxPlayers) - 1U;

        // KaM Remake AddPlayers: every other hand an enemy, the hand itself an ally.
        std::array<std::uint32_t, kMaxPlayers> defaultEnemies() noexcept {
            std::array<std::uint32_t, kMaxPlayers> enemies{};
            for (std::uint32_t hand = 0; hand < kMaxPlayers; ++hand) {
                enemies[hand] = kAllHands & ~(1U << hand);
            }
            return enemies;
        }

        // The bits of the house types a World::m_houseUnlocked row can hold.
        std::uint32_t houseTypeBits(const data::HouseTypeTable& types) noexcept {
            const std::size_t count = std::min(types.types.size(), kMaxLockableHouseTypes);
            return count == kMaxLockableHouseTypes ? ~0U : (1U << count) - 1U;
        }

        // K1: the types without releasedBy (in KaM, the Store) start unlocked for every hand.
        std::array<std::uint32_t, kMaxPlayers> startUnlocked(const data::HouseTypeTable& types) noexcept {
            std::uint32_t row = 0;
            for (std::size_t type = 0; type < types.types.size() && type < kMaxLockableHouseTypes; ++type) {
                if (!types.types[type].releasedBy) {
                    row |= 1U << type;
                }
            }
            std::array<std::uint32_t, kMaxPlayers> unlocked{};
            unlocked.fill(row);
            return unlocked;
        }

        // The unit types `keys` name, in order; a key that names no type is skipped.
        std::vector<UnitType> unitTypesOf(const std::vector<std::string>& keys,
                                          const data::UnitTypeTable& units) {
            std::vector<UnitType> types;
            for (const std::string& key : keys) {
                const auto found = std::ranges::find(units.types, key, &data::UnitTypeDefinition::key);
                if (found != units.types.end()) {
                    types.push_back(static_cast<UnitType>(found->id));
                }
            }
            return types;
        }

        [[nodiscard]] bool isUnitOwner(std::uint8_t owner) noexcept {
            return owner < kMaxPlayers || owner == kNatureOwner;
        }

        // A standing unit, or one stepping to a neighbour with 1 <= step <= stepTotal (Unit), inside the map.
        [[nodiscard]] bool isValidStep(const Terrain& terrain, const Unit& unit) noexcept {
            if (!terrain.containsTile(unit.tile.x, unit.tile.y) ||
                !terrain.containsTile(unit.next.x, unit.next.y)) {
                return false;
            }
            if (!unit.isStepping()) {
                return unit.step == 0 && unit.stepTotal == 0 && !unit.exchanging;
            }
            // Step 0 only for a diagonal U-turn of an animal: its tile is reserved, and it takes the vertex
            // when it advances (Unit). Any action, since a command may replace the Steer meanwhile.
            const bool reserved = unit.tile.x != unit.next.x && unit.tile.y != unit.next.y;
            return areNeighbours(unit.tile, unit.next) && (unit.step >= 1 || reserved) &&
                   unit.stepTotal >= 1 && unit.step <= unit.stepTotal;
        }

        // ADR-0012 pkt 10: the group's lane route runs on the map from its start.
        bool laneOnMap(const Terrain& terrain, const Group& group) {
            if (group.laneRoute.empty()) {
                return true;
            }
            TilePos tile = group.laneStart;
            bool onMap = terrain.containsTile(tile.x, tile.y);
            for (const std::uint8_t code : group.laneRoute) {
                tile = neighbour(tile, static_cast<Direction>(code));
                onMap = onMap && terrain.containsTile(tile.x, tile.y);
            }
            return onMap;
        }

        // The invariants insertUnit, insertGroup and the unit phase keep, for a loaded world: known types,
        // valid owners, valid steps, at most one unit per tile and per crossed vertex, every group non-empty,
        // with its order tile on a vertex of the map, its attack targets in existing slots and listing
        // exactly the units whose `group` names it, owned by the group's owner.
        bool unitsMatchGroups(const Terrain& terrain, const Pool<Unit>& units, const Pool<Group>& groups,
                              const Pool<House>& houses, const UnitDefinitions& definitions) {
            bool steps = true;
            units.forEach(
                [&](EntityId<Unit>, const Unit& unit) { steps = steps && isValidStep(terrain, unit); });
            UnitOccupancy occupancy(terrain.width(), terrain.height());
            VertexOccupancy vertices(terrain.width(), terrain.height());
            if (!steps || !occupancy.rebuild(units) || !vertices.rebuild(units)) {
                return false;
            }
            bool valid = true;
            std::vector<std::uint8_t> listed(units.slotCount(), 0);
            groups.forEach([&](EntityId<Group> id, const Group& group) {
                // A group that died this tick has no members until the sweep.
                valid = valid && group.owner < kMaxPlayers &&
                        (!group.members.empty() || !groups.isAlive(id)) &&
                        terrain.containsVertex(group.orderTile.x, group.orderTile.y) &&
                        laneOnMap(terrain, group) &&
                        // A target may have died since; its slot still exists.
                        (group.targetUnit.empty() || group.targetUnit.slot < units.slotCount()) &&
                        (group.targetGroup.empty() || group.targetGroup.slot < groups.slotCount()) &&
                        (group.targetHouse.empty() || group.targetHouse.slot < houses.slotCount());
                for (const EntityId<Unit> member : group.members) {
                    const Unit* unit = units.get(member);
                    if (!valid || unit == nullptr || unit->group != id || unit->owner != group.owner ||
                        listed[member.slot] != 0) {
                        valid = false;
                        return;
                    }
                    listed[member.slot] = 1;
                }
            });
            units.forEach([&](EntityId<Unit> id, const Unit& unit) {
                // Only a member takes group orders.
                // A dying unit has left its group.
                valid = valid && definitions.knows(unit.type) && isUnitOwner(unit.owner) &&
                        unit.hitPoints >= 0 &&
                        unit.hitPoints <= definitions.stats[static_cast<std::size_t>(unit.type)].hitPoints &&
                        unit.group.empty() == (listed[id.slot] == 0) &&
                        (!unit.group.empty() || !std::holds_alternative<MemberOrderTask>(unit.task)) &&
                        (unit.group.empty() || !isDeadOrDying(unit)) &&
                        (unit.group.empty() || !unit.joinsGroupOnExit);
            });
            return valid;
        }

        // Tiles a house plan at (x, y) can cover.
        TileRect planRect(std::int32_t x, std::int32_t y) noexcept {
            const std::int32_t x0 = x - static_cast<std::int32_t>(data::kHousePlanPositionColumn);
            const std::int32_t y0 = y - static_cast<std::int32_t>(data::kHousePlanPositionRow);
            const auto size = static_cast<std::int32_t>(data::kHousePlanSize);
            return {x0, y0, x0 + size, y0 + size};
        }

        // A mission field's age and stubble from its mission stage (F5, F7): the stage's first age plus a
        // draw below its missionDraw, so the fields of one stage ripen scattered. The draw is keyed by the
        // tile alone, so it needs no stored stream; map_objects.json keeps each draw inside its stage.
        FieldEntry missionFieldEntry(std::uint64_t seed, std::uint32_t tile, FieldKind kind,
                                     const data::FieldStage& stage) noexcept {
            std::uint8_t age = stage.fromAge;
            if (stage.missionDraw > 0) {
                core::RandomStream random(
                    core::RngKey{.seed = seed,
                                 .domain = static_cast<std::uint16_t>(RngDomain::Terrain),
                                 .salt = 0,
                                 .subject = tile,
                                 .nonce = 0});
                age = static_cast<std::uint8_t>(age + random.below(stage.missionDraw));
            }
            return {.tile = tile, .kind = kind, .age = age, .stubble = stage.stubble};
        }

    }

    World::World(Terrain terrain, std::uint64_t seed, data::HouseTypeTable houseTypes, UnitDefinitions units,
                 PassabilityRules passabilityRules, TreeRules treeRules,
                 std::vector<data::HouseEconomy> houseEconomy, data::FieldStages fieldStages,
                 const data::WareTable& wares, data::MarketRatios marketRatios,
                 data::WareDistribution wareDistribution)
        : m_terrain(std::move(terrain)), m_houseTypes(std::move(houseTypes)),
          m_unitDefinitions(std::move(units)), m_passabilityRules(std::move(passabilityRules)),
          m_treeRules(treeRules), m_houseEconomy(std::move(houseEconomy)),
          m_fieldStages(std::move(fieldStages)), m_wares(wares), m_marketRatios(std::move(marketRatios)),
          m_wareDistribution(std::move(wareDistribution)), m_seed(seed), m_enemies(defaultEnemies()),
          m_houseUnlocked(startUnlocked(m_houseTypes)), m_jam(m_terrain.locks().size()) {
        for (const data::UnitTypeDefinition& type : m_unitDefinitions.types.types) {
            if (type.key == "serf") {
                m_serfType = static_cast<UnitType>(type.id);
            } else if (type.key == "builder") {
                m_builderType = static_cast<UnitType>(type.id);
            }
        }
        auto& schoolTypes = m_unitChoiceTypes[static_cast<std::size_t>(UnitChooser::School)];
        auto& barracksTypes = m_unitChoiceTypes[static_cast<std::size_t>(UnitChooser::Barracks)];
        for (const data::HouseTypeDefinition& type : m_houseTypes.types) {
            if (schoolTypes.empty()) {
                schoolTypes = unitTypesOf(type.trains, m_unitDefinitions.types);
            }
            if (barracksTypes.empty()) {
                barracksTypes = unitTypesOf(type.equips, m_unitDefinitions.types);
            }
        }
        for (HandStats& stats : m_handStats) {
            stats.houses.resize(m_houseTypes.types.size());
            stats.units.resize(m_unitDefinitions.types.types.size());
        }
        // X1: every hand starts on the first entry, a hand >= kMaxPlayers being unitChoice()'s start.
        for (auto& choices : m_unitChoices) {
            for (std::size_t chooser = 0; chooser < kUnitChooserCount; ++chooser) {
                choices[chooser] = unitChoice(kMaxPlayers, static_cast<UnitChooser>(chooser));
            }
        }
        // R1: every hand starts on the table's defaults; a table larger than the state keeps only what fits.
        for (DistributionValues& values : m_distribution) {
            for (std::size_t row = 0; row < std::min(m_wareDistribution.rows.size(), data::kDistributionRows);
                 ++row) {
                const auto& slots = m_wareDistribution.rows[row].slots;
                for (std::size_t slot = 0; slot < std::min(slots.size(), data::kDistributionSlots); ++slot) {
                    values[row][slot] = slots[slot].initial;
                }
            }
        }
        for (const data::WareDefinition& ware : wares.types) {
            if (ware.key == "timber") {
                m_buildWares.wood = ware.id;
            } else if (ware.key == "stone") {
                m_buildWares.stone = ware.id;
            }
        }
        // B5: a key with no ware resolves past kWareCount, so the type can never be paid.
        for (const data::UnitTypeDefinition& type : m_unitDefinitions.types.types) {
            std::vector<std::uint8_t>& cost = m_equipCosts.emplace_back();
            for (const std::string& key : type.equip) {
                const auto found = std::ranges::find(wares.types, key, &data::WareDefinition::key);
                cost.push_back(found == wares.types.end() ? static_cast<std::uint8_t>(kWareCount)
                                                          : found->id);
            }
        }
        deriveTrees();
        rebuildCaches();
    }

    void World::rebuildCaches() {
        m_passability.rebuild(m_terrain, m_passabilityRules);
        m_occupancy = UnitOccupancy(m_terrain.width(), m_terrain.height());
        m_vertexOccupancy = VertexOccupancy(m_terrain.width(), m_terrain.height());
        [[maybe_unused]] const bool valid =
            m_occupancy.rebuild(m_units) && m_vertexOccupancy.rebuild(m_units);
        assert(valid && "World: units overlap");
        m_previousSnapshot = {};
        m_currentSnapshot.capture(m_units, m_unitDefinitions.types, m_deliveries, m_houses, m_houseEconomy,
                                  kNoInterpolate);
        matchSnapshotSizes();
        m_projectileSnapshot.capture(m_projectiles, m_tick);
        rebuildGrowthWheel();
        rebuildFieldWheel();
    }

    bool World::occupancyMatchesUnits() const {
        UnitOccupancy rebuilt(m_terrain.width(), m_terrain.height());
        VertexOccupancy rebuiltVertices(m_terrain.width(), m_terrain.height());
        return rebuilt.rebuild(m_units) && rebuilt == m_occupancy && rebuiltVertices.rebuild(m_units) &&
               rebuiltVertices == m_vertexOccupancy;
    }

    bool World::workerLinksHold() const {
        bool valid = true;
        m_units.forEach([&](EntityId<Unit> id, const Unit& unit) {
            valid = valid && homeLinkHolds(id, unit) && eatTaskHolds(id, unit);
        });
        m_houses.forEach([&](EntityId<House> id, const House& house) {
            const Unit* worker = m_units.get(house.worker);
            valid = valid && (house.worker.empty() || (worker != nullptr && worker->home == id)) &&
                    recruitsHold(id, house) && innSlotsHold(id, house);
        });
        return valid;
    }

    bool World::handStatsHold() const {
        bool valid = true;
        std::array<HandStats, kMaxPlayers> counted;
        for (std::size_t hand = 0; hand < kMaxPlayers; ++hand) {
            counted[hand].houses.resize(m_handStats[hand].houses.size());
            counted[hand].units.resize(m_handStats[hand].units.size());
        }
        // Counts in uint16 like the counters; a world near 65535 of one kind is far beyond any map.
        const auto bump = [](std::uint16_t& count) { count = static_cast<std::uint16_t>(count + 1); };
        m_houses.forEachAlive([&](EntityId<House>, const House& house) {
            if (house.owner >= kMaxPlayers || house.type >= counted[house.owner].houses.size()) {
                valid = false;
                return;
            }
            std::vector<UnitStats>& units = counted[house.owner].units;
            for (const std::uint8_t trainee : house.schoolQueue) {
                if (trainee == kNoTrainee) {
                    continue;
                }
                if (trainee >= units.size()) {
                    valid = false;
                    return;
                }
                bump(units[trainee].training);
            }
            HouseStats& stats = counted[house.owner].houses[house.type];
            if (house.buildState != BuildState::Done) {
                bump(stats.wip);
                return;
            }
            bump(stats.quantity);
            if (!house.closedForWorker) {
                bump(stats.open);
            }
        });
        // Field plans count nowhere: only a house plan is work in progress.
        m_housePlans.forEachAlive([&](EntityId<HousePlan>, const HousePlan& plan) {
            if (plan.hand >= kMaxPlayers) {
                valid = false;
                return;
            }
            std::vector<HouseStats>& houses = counted[plan.hand].houses;
            valid = valid && plan.type < houses.size();
            if (valid) {
                bump(houses[plan.type].wip);
            }
        });
        // kill() counts a unit out at its death tick while the corpse stays in the pool.
        m_units.forEachAlive([&](EntityId<Unit>, const Unit& unit) {
            if (unit.owner >= kMaxPlayers || isDeadOrDying(unit)) {
                return;
            }
            std::vector<UnitStats>& units = counted[unit.owner].units;
            const auto type = static_cast<std::size_t>(unit.type);
            valid = valid && type < units.size();
            if (valid) {
                bump(units[type].quantity);
            }
        });
        return valid && counted == m_handStats;
    }

    bool World::deliveriesMatchHouses() const {
        struct Reserved {
            std::array<std::uint32_t, data::kHouseWareSlots> out{};
            std::array<std::uint32_t, data::kHouseWareSlots> in{};
            std::array<std::uint32_t, kWareCount> stock{};
            std::array<std::uint32_t, data::kHouseWareSlots> inTransit{};
            std::array<std::uint32_t, kWareCount> marketOut{};
            std::uint32_t marketInFlight = 0;
        };
        std::vector<Reserved> expected(m_houses.slotCount());
        std::vector<std::uint32_t> toBuilder(m_units.slotCount()); // records naming each unit (G2 L3)
        bool valid = true;
        m_deliveries.forEachAlive([&](EntityId<Delivery> id, const Delivery& delivery) {
            const House* source = m_houses.isAlive(delivery.source) ? m_houses.get(delivery.source) : nullptr;
            const House* target = m_houses.isAlive(delivery.target) ? m_houses.get(delivery.target) : nullptr;
            const Unit* carrier = m_units.isAlive(delivery.carrier) ? m_units.get(delivery.carrier) : nullptr;
            const auto* task = carrier == nullptr ? nullptr : std::get_if<DeliverTask>(&carrier->task);
            const Unit* builder =
                m_units.isAlive(delivery.targetUnit) ? m_units.get(delivery.targetUnit) : nullptr;
            const auto* build = builder == nullptr ? nullptr : std::get_if<BuildTask>(&builder->task);
            const bool builderValid = build != nullptr && build->phase == BuildPhase::FieldWork &&
                                      build->wareInTransit && buildDemandWare(*build) == delivery.ware;
            // ADR-0020 F3: or a warrior's food, booked so no longer listed.
            const bool warriorValid = builder != nullptr && builder->foodRequested &&
                                      isFoodWare(m_wares, delivery.ware) &&
                                      !foodDemandListed(delivery.targetUnit);
            if (builder != nullptr) {
                ++toBuilder[delivery.targetUnit.slot];
            }
            // L20: a piece in hand needs no source, and has no target while its carrier rethinks; it may go
            // to any store, its own source too. A store or barracks evacuation (D5) stays valid until its
            // serf sees the source leave TakeOut, so only the pairs no mode allows are invalid.
            const bool pairValid =
                delivery.pickedUp || (source != nullptr && !delivery.targetUnit.empty()) ||
                (source != nullptr && target != nullptr && delivery.source != delivery.target &&
                 (!sim::isBarracks(m_houseTypes, *source) || isMarket(m_houseTypes, *target) ||
                  isStockTarget(m_houseTypes, *target)));
            if (!pairValid || (target == nullptr && !delivery.target.empty()) ||
                (!delivery.targetUnit.empty() &&
                 ((!builderValid && !warriorValid) || !delivery.target.empty())) ||
                (!delivery.carrier.empty() && (task == nullptr || task->delivery != id)) ||
                (task != nullptr && delivery.pickedUp != (task->phase >= DeliverPhase::InSource))) {
                valid = false;
                return;
            }
            if (delivery.pickedUp) {
                // The piece is in the carrier's hands: the source holds nothing for it.
            } else if (const std::size_t out = wareSlot(m_houseEconomy, source->type, false, delivery.ware);
                       isStockTarget(m_houseTypes, *source)) {
                ++expected[delivery.source.slot].stock[delivery.ware];
            } else if (isMarket(m_houseTypes, *source)) {
                ++expected[delivery.source.slot].marketOut[delivery.ware];
            } else if (out < data::kHouseWareSlots) {
                ++expected[delivery.source.slot].out[out];
            } else if (const std::size_t in = wareSlot(m_houseEconomy, source->type, true, delivery.ware);
                       in < data::kHouseWareSlots) {
                ++expected[delivery.source.slot].in[in];
            } else {
                valid = false;
            }
            if (target == nullptr) {
                return;
            }
            // A barracks takes arms only (its stock is checked with the houses).
            if (sim::isBarracks(m_houseTypes, *target) && !isArmsWare(m_wares, delivery.ware)) {
                valid = false;
                return;
            }
            const std::size_t in = inputSlot(m_houseEconomy, m_buildWares, *target, delivery.ware);
            if (isMarket(m_houseTypes, *target)) {
                ++expected[delivery.target.slot].marketInFlight;
            } else if (usesDemandSlot(m_houseTypes, *target) && in < data::kHouseWareSlots) {
                // R4: a closing piece no longer holds the target's demand.
                expected[delivery.target.slot].inTransit[in] += delivery.closing ? 0 : 1;
            } else if (usesDemandSlot(m_houseTypes, *target)) {
                valid = false;
            }
        });
        m_houses.forEach([&](EntityId<House> id, const House& house) {
            const Reserved& reserved = expected[id.slot];
            for (std::size_t slot = 0; slot < data::kHouseWareSlots; ++slot) {
                valid = valid && house.reservedOut[slot] == reserved.out[slot] &&
                        house.reservedIn[slot] == reserved.in[slot] &&
                        house.inTransitDemand[slot] == reserved.inTransit[slot];
            }
            // A market's Out and In reservations are interchangeable (sourceReservation).
            const bool market = isMarket(m_houseTypes, house);
            for (std::size_t ware = 0; ware < kWareCount; ++ware) {
                valid = valid && (market ? house.reserved[ware] + house.marketOutReserved[ware] ==
                                               reserved.marketOut[ware]
                                         : house.reserved[ware] == reserved.stock[ware] &&
                                               house.marketOutReserved[ware] == reserved.marketOut[ware]);
            }
            valid = valid && house.marketInFlight == reserved.marketInFlight;
        });
        m_units.forEachAlive([&](EntityId<Unit> id, const Unit& unit) {
            if (const auto* task = std::get_if<DeliverTask>(&unit.task); task != nullptr) {
                valid = valid && m_deliveries.isAlive(task->delivery) &&
                        m_deliveries.get(task->delivery)->carrier == id;
            }
            const auto* build = std::get_if<BuildTask>(&unit.task);
            const bool inTransit =
                build != nullptr && build->phase == BuildPhase::FieldWork && build->wareInTransit;
            const bool fedInTransit = unit.foodRequested && !foodDemandListed(id);
            valid = valid && toBuilder[id.slot] == (inTransit || fedInTransit ? 1U : 0U);
        });
        return valid;
    }

    EntityId<Unit> World::unitAt(TilePos tile) const noexcept {
        if (!m_occupancy.contains(tile) || m_occupancy.isFree(tile)) {
            return {};
        }
        return m_units.idAt(m_occupancy.occupantAt(tile) - 1);
    }

    bool World::canPlaceUnit(UnitType type, TilePos tile) const noexcept {
        return m_unitDefinitions.knows(type) && m_occupancy.contains(tile) && m_occupancy.isFree(tile);
    }

    EntityId<Unit> World::createUnit(UnitType type, std::uint8_t owner, TilePos tile, Direction direction,
                                     std::int32_t condition, std::uint8_t fishCount, EntityId<Group> group,
                                     EntityId<House> inside) {
        const auto typeIndex = static_cast<std::size_t>(type);
        const std::uint32_t decayPeriod =
            std::max<std::uint32_t>(m_unitDefinitions.types.rules.decayPeriod, 1);
        // Animals stand locked first (ADR-0009 pkt 9); without the rules they never move.
        const std::uint16_t initialStay = owner == kNatureOwner ? m_unitDefinitions.animal.initialStay : 0;
        const Unit unit{
            .type = type,
            .owner = owner,
            .tile = tile,
            .next = tile,
            .step = 0,
            .stepTotal = 0,
            .exchanging = false,
            .direction = direction,
            .animStep = m_unitDefinitions.types.render.stillFrames[static_cast<std::size_t>(direction)],
            .condition = condition,
            .hitPoints = m_unitDefinitions.stats[typeIndex].hitPoints,
            .fishCount = fishCount,
            .group = group,
            .action = StayAction{.ticksLeft = initialStay, .locked = initialStay > 0},
            .task = NoTask{},
            .hpRegenFrom = m_tick,
            .lastShotTick = 0,
            .home = {},
            .insideHouse = !inside.empty(),
            .insideOf = inside,
            .thought = UnitThought::None,
            .conditionPhase = static_cast<std::uint8_t>(m_tick % decayPeriod),
            .joinsGroupOnExit = false,
            .equippedIn = {},
        };
        const EntityId<Unit> id = m_units.create(unit);
        assert(!id.empty());
        if (owner < kMaxPlayers) {
            ++m_handStats[owner].units[typeIndex].quantity;
        }
        if (inside.empty()) {
            m_occupancy.place(tile, id.slot);
        }
        markLogisticsDirty();
        m_currentSnapshot.write(id, unit, m_unitDefinitions.types, m_deliveries, m_houses, m_houseEconomy,
                                kNoInterpolate);
        matchSnapshotSizes();
        return id;
    }

    EntityId<Unit> World::insertUnit(UnitType type, std::uint8_t owner, TilePos tile, Direction direction,
                                     std::int32_t condition, std::uint8_t fishCount) {
        if (!canPlaceUnit(type, tile) || !isUnitOwner(owner) ||
            static_cast<std::int32_t>(direction) >= kDirectionCount || m_units.capacityLeft() == 0) {
            return {};
        }
        return createUnit(type, owner, tile, direction, condition, fishCount, {});
    }

    EntityId<Group> World::insertGroup(std::uint8_t owner, Direction direction, std::uint8_t unitsPerRow,
                                       std::span<const MemberPlacement> members) {
        if (owner >= kMaxPlayers || static_cast<std::int32_t>(direction) >= kDirectionCount ||
            unitsPerRow == 0 || members.empty() || members.size() > Group::kMaxMembers ||
            members.size() > m_units.capacityLeft() || m_groups.capacityLeft() == 0) {
            return {};
        }
        std::vector<std::size_t> tiles;
        tiles.reserve(members.size());
        for (const MemberPlacement& member : members) {
            if (!canPlaceUnit(member.type, member.tile)) {
                return {};
            }
            tiles.push_back(m_terrain.tileIndex(member.tile.x, member.tile.y));
        }
        std::ranges::sort(tiles);
        if (std::ranges::adjacent_find(tiles) != tiles.end()) {
            return {};
        }

        const EntityId<Group> id = m_groups.create(Group{.owner = owner,
                                                         .direction = direction,
                                                         .unitsPerRow = unitsPerRow,
                                                         .bornTick = m_tick,
                                                         .members = {},
                                                         .order = GroupOrder::None,
                                                         .orderTile = members[0].tile,
                                                         .orderKind = GroupOrderKind::None,
                                                         .pushbackCount = 0,
                                                         .manualFormation = false,
                                                         .laneStart = {},
                                                         .laneRoute = {},
                                                         .laneOffsets = {},
                                                         .offenders = {},
                                                         .pruneGrace = false,
                                                         .targetUnit = {},
                                                         .targetGroup = {},
                                                         .followTicker = 0,
                                                         .orderFacing = true,
                                                         .orderTileSet = true,
                                                         .targetHouse = {}});
        std::vector<EntityId<Unit>> created;
        created.reserve(members.size());
        for (const MemberPlacement& member : members) {
            created.push_back(
                createUnit(member.type, owner, member.tile, direction, member.condition, 0, id));
        }
        m_groups.get(id)->members = std::move(created);
        return id;
    }

    EntityId<House> World::insertBuiltHouse(std::uint8_t type, std::uint8_t owner, std::int32_t x,
                                            std::int32_t y) {
        if (type >= m_houseTypes.types.size() || owner >= kMaxPlayers) {
            return {};
        }
        const EntityId<House> id =
            m_houses.create(House{.type = type, .owner = owner, .x = x, .y = y, .workAnimStart = m_tick});
        if (id.empty()) {
            return id;
        }
        forEachPlanTile(m_terrain, m_houseTypes.types[type].plan, x, y,
                        [this](std::int32_t tileX, std::int32_t tileY) {
                            m_terrain.setTileLock(tileX, tileY, TileLock::House);
                        });
        m_passability.update(m_terrain, m_passabilityRules, planRect(x, y));
        updateInputDemand(*m_houses.get(id));
        unlockReleasedHouses(owner, type);
        HouseStats& stats = m_handStats[owner].houses[type];
        ++stats.quantity;
        ++stats.open;
        markLogisticsDirty();
        return id;
    }

    void World::completeSite(House& site) {
        site.buildState = BuildState::Done;
        lockSiteFootprint(site);
        // L2: every build ware was delivered before its band's first hit took it, so nothing is left.
        assert(site.wareIn[0] == 0 && site.wareIn[1] == 0 && site.openDemand[0] == 0 &&
               site.openDemand[1] == 0 && site.inTransitDemand[0] == 0 && site.inTransitDemand[1] == 0 &&
               "World: build demand left at Done");
        updateInputDemand(site);
        if (isStockTarget(m_houseTypes, site)) {
            // Research 3.7, KM_HouseBarracks.pas:122-140: a new store or barracks copies the accept and
            // take-out flags of the hand's first complete house of its kind, once (isStore and isBarracks
            // skip a site).
            const bool barracks = sim::isBarracks(m_houseTypes, site);
            bool inherited = false;
            m_houses.forEachAlive([&](EntityId<House>, const House& first) {
                if (!inherited && &first != &site && first.owner == site.owner &&
                    (barracks ? sim::isBarracks(m_houseTypes, first) : isStore(m_houseTypes, first))) {
                    site.notAccept = first.notAccept;
                    site.notTakeOut = first.notTakeOut;
                    site.notAcceptRecruit = first.notAcceptRecruit;
                    inherited = true;
                }
            });
        }
        unlockReleasedHouses(site.owner, site.type);
        HouseStats& stats = m_handStats[site.owner].houses[site.type];
        --stats.wip;
        ++stats.quantity;
        ++stats.open;
        // Research 2.13: a diagonal step from the entrance to either side of the tile below it crosses the
        // object of the lower-right tile of the two (canStepDiagonal); a blocking one goes unless a tree,
        // corn or wine.
        const data::HouseTypeDefinition& type = m_houseTypes.types[site.type];
        const TilePos entrance = toTilePos(data::entranceTile(type, site.x, site.y));
        for (const std::int32_t side : {-1, 1}) {
            const TilePos corner{.x = std::max(entrance.x, entrance.x + side), .y = entrance.y + 1};
            if (!m_terrain.containsTile(corner.x, corner.y)) {
                continue;
            }
            const std::uint8_t object = m_terrain.objectAt(corner.x, corner.y);
            const auto index = static_cast<std::uint32_t>(m_terrain.tileIndex(corner.x, corner.y));
            const auto field = std::ranges::lower_bound(m_fields, index, {}, &FieldEntry::tile);
            if (object != Terrain::kNoObject && m_passabilityRules.diagonalBlocked(object) &&
                m_treeRules.startAge(object) == 0 && (field == m_fields.end() || field->tile != index)) {
                m_terrain.setTileObject(corner.x, corner.y, Terrain::kNoObject);
                m_passability.update(m_terrain, m_passabilityRules,
                                     TileRect{corner.x - 1, corner.y - 1, corner.x + 2, corner.y + 2});
            }
        }
        markLogisticsDirty();
        // S19: no task names a Done site.
        std::vector<EntityId<Unit>> builders;
        m_units.forEachAlive([&](EntityId<Unit> unit, const Unit& builder) {
            const auto* task = std::get_if<BuildTask>(&builder.task);
            if (task != nullptr && task->phase >= BuildPhase::Approach && m_houses.get(task->site) == &site) {
                builders.push_back(unit);
            }
        });
        for (const EntityId<Unit> builder : builders) {
            releasePlanBuilder(builder);
        }
    }

    void World::unlockReleasedHouses(std::uint8_t owner, std::uint8_t type) noexcept {
        for (std::size_t other = 0; other < m_houseTypes.types.size() && other < kMaxLockableHouseTypes;
             ++other) {
            if (m_houseTypes.types[other].releasedBy == type) {
                m_houseUnlocked[owner] |= 1U << other;
            }
        }
    }

    bool World::addStoreWares(EntityId<House> id, std::size_t ware, std::uint16_t count) {
        House* house = m_houses.get(id);
        if (house == nullptr || !m_houses.isAlive(id) || ware >= kWareCount ||
            (m_houseTypes.types[house->type].accepts != data::HouseAccepts::Any &&
             !(m_houseTypes.types[house->type].accepts == data::HouseAccepts::Arms &&
               isArmsWare(m_wares, static_cast<std::uint8_t>(ware))))) {
            return false;
        }
        constexpr std::uint32_t kMaxStock = 0xFFFF;
        house->stock[ware] =
            static_cast<std::uint16_t>(std::min<std::uint32_t>(house->stock[ware] + count, kMaxStock));
        markLogisticsDirty();
        return true;
    }

    bool World::addInputWares(EntityId<House> id, std::size_t ware, std::uint16_t count) {
        House* house = m_houses.get(id);
        if (house == nullptr || !m_houses.isAlive(id) || house->buildState != BuildState::Done ||
            house->type >= m_houseEconomy.size()) {
            return false;
        }
        const std::vector<std::uint8_t>& inputs = m_houseEconomy[house->type].inputs;
        const auto slot = static_cast<std::size_t>(std::ranges::find(inputs, ware) - inputs.begin());
        if (slot >= inputs.size() || slot >= data::kHouseWareSlots) {
            return false;
        }
        constexpr std::uint32_t kMaxWares = 0xFFFF;
        house->wareIn[slot] =
            static_cast<std::uint16_t>(std::min<std::uint32_t>(house->wareIn[slot] + count, kMaxWares));
        updateInputDemand(*house);
        startTraining(*house);
        return true;
    }

    bool World::addOutputWares(EntityId<House> id, std::size_t ware, std::uint16_t count) {
        House* house = m_houses.get(id);
        if (house == nullptr || !m_houses.isAlive(id) || house->buildState != BuildState::Done ||
            house->type >= m_houseEconomy.size()) {
            return false;
        }
        const std::vector<std::uint8_t>& outputs = m_houseEconomy[house->type].outputs;
        const auto slot = static_cast<std::size_t>(std::ranges::find(outputs, ware) - outputs.begin());
        if (slot >= outputs.size() || slot >= data::kHouseWareSlots) {
            return false;
        }
        constexpr std::uint32_t kMaxWares = 0xFFFF;
        house->wareOut[slot] =
            static_cast<std::uint16_t>(std::min<std::uint32_t>(house->wareOut[slot] + count, kMaxWares));
        markLogisticsDirty();
        return true;
    }

    bool World::setBeastAges(EntityId<House> id, const std::array<std::uint8_t, 5>& ages) {
        House* house = m_houses.get(id);
        if (house == nullptr || !m_houses.isAlive(id) || house->buildState != BuildState::Done ||
            house->type >= m_houseEconomy.size() || !m_houseEconomy[house->type].beasts ||
            !std::ranges::all_of(ages, [](std::uint8_t age) { return age <= 3; })) {
            return false;
        }
        house->beastAge = ages;
        return true;
    }

    void World::updateInputDemand(House& house) noexcept {
        // A site's slots hold build wares (L2), whose demand opens once at the walk-out end (S9) and stays.
        if (house.type >= m_houseEconomy.size() || house.buildState != BuildState::Done) {
            return;
        }
        const std::size_t inputs = std::min(m_houseEconomy[house.type].inputs.size(), data::kHouseWareSlots);
        const std::optional<std::uint16_t> maxGold = m_houseTypes.types[house.type].maxGold;
        const std::int32_t queuedCap = maxGold ? kTownHallQueuedCap : kInputDemandCap;
        for (std::size_t slot = 0; slot < inputs; ++slot) {
            const std::uint8_t ware = m_houseEconomy[house.type].inputs[slot];
            const std::int32_t totalCap = maxGold
                                              ? std::int32_t{*maxGold}
                                              : std::int32_t{distributionCap(house.owner, ware, house.type)};
            // wareIn counts pieces reserved for a TakeOut pickup until they leave (Remake re-asks then).
            const std::int32_t queued = house.openDemand[slot] + house.inTransitDemand[slot];
            const std::int32_t change =
                std::min(queuedCap - queued, totalCap - (house.wareIn[slot] + queued));
            // A negative change (a lowered distribution value, or wares added past the demand as a mission's
            // ADD_WARE does) cancels demand no delivery has taken yet first.
            const std::int32_t open = house.openDemand[slot];
            house.openDemand[slot] =
                static_cast<std::uint8_t>(change > 0 ? open + change : open - std::min(open, -change));
            if (change > 0) {
                markLogisticsDirty();
            }
            if (!maxGold && change < -open) {
                markClosing(house, ware, slot, -change - open);
            }
        }
    }

    void World::markClosing(House& house, std::uint8_t ware, std::size_t slot, std::int32_t count) noexcept {
        // R4: Remake scans its demands newest first; the highest record slot first stands in for it.
        for (std::uint32_t index = m_deliveries.slotCount(); index > 0 && count > 0; --index) {
            const EntityId<Delivery> id = m_deliveries.idAt(index - 1);
            Delivery* delivery = m_deliveries.isAlive(id) ? m_deliveries.get(id) : nullptr;
            if (delivery == nullptr || delivery->closing || delivery->ware != ware ||
                m_houses.get(delivery->target) != &house) {
                continue;
            }
            delivery->closing = true;
            --house.inTransitDemand[slot];
            --count;
        }
    }

    void World::releaseDemand(House& house, std::size_t slot) noexcept {
        if (house.buildState == BuildState::Done) {
            updateInputDemand(house);
        } else {
            ++house.openDemand[slot];
        }
    }

    std::uint16_t World::offeredWares(EntityId<House> id, std::uint8_t ware) const noexcept {
        const House* house = m_houses.isAlive(id) ? m_houses.get(id) : nullptr;
        // A construction site shares the house pool but neither offers nor takes wares until it is done.
        if (house == nullptr || ware >= kWareCount || house->buildState != BuildState::Done) {
            return 0;
        }
        // D5: a barracks offers in every mode too; stockPairAllowed limits where the pieces go.
        if (isStockTarget(m_houseTypes, *house)) {
            return static_cast<std::uint16_t>(std::max(house->stock[ware] - house->reserved[ware], 0));
        }
        const bool takeOut = house->deliveryMode == DeliveryMode::TakeOut;
        if (isMarket(m_houseTypes, *house)) {
            // D5, M12: in TakeOut the In stock is offered too.
            const std::int32_t in = takeOut ? house->stock[ware] - house->reserved[ware] : 0;
            return static_cast<std::uint16_t>(house->marketOut[ware] - house->marketOutReserved[ware] + in);
        }
        const std::size_t slot = wareSlot(m_houseEconomy, house->type, false, ware);
        if (slot < data::kHouseWareSlots) {
            return static_cast<std::uint16_t>(house->wareOut[slot] - house->reservedOut[slot]);
        }
        // D5: in TakeOut each unlocked input piece is offered. Production may consume reserved pieces, so
        // reservations can exceed the stock; the serfs too many abandon at the source check (deliver.cpp).
        const std::size_t in = wareSlot(m_houseEconomy, house->type, true, ware);
        if (!takeOut || in >= data::kHouseWareSlots) {
            return 0;
        }
        return static_cast<std::uint16_t>(std::max(takeOutInput(*house, in) - house->reservedIn[in], 0));
    }

    std::int32_t World::takeOutInput(const House& house, std::size_t slot) const noexcept {
        // A school's gold in training is locked (Remake WareInLocked).
        const std::int32_t locked = slot == 0 && house.schoolQueue[0] != kNoTrainee ? 1 : 0;
        return std::int32_t{house.wareIn[slot]} - locked;
    }

    std::uint16_t World::openDemand(EntityId<House> id, std::uint8_t ware) const noexcept {
        const House* house = m_houses.isAlive(id) ? m_houses.get(id) : nullptr;
        // A Wood or Stone site demands only its build wares (L2), a store site no unlimited ware.
        if (house == nullptr || ware >= kWareCount) {
            return 0;
        }
        if (isStore(m_houseTypes, *house)) {
            // D8: a refused ware has no demand, so neither the pairing nor a retarget picks this store.
            return house->notAccept[ware] ? std::uint16_t{0} : kUnlimitedDemand;
        }
        if (sim::isBarracks(m_houseTypes, *house)) {
            return isArmsWare(m_wares, ware) && !house->notAccept[ware] ? kUnlimitedDemand : std::uint16_t{0};
        }
        if (isMarket(m_houseTypes, *house)) {
            return marketDemand(*house, ware);
        }
        const std::size_t slot = inputSlot(m_houseEconomy, m_buildWares, *house, ware);
        // D8: an armor workshop's refused input keeps its queued demand but pairs no new delivery.
        return slot < data::kHouseWareSlots && !house->notAccept[ware] ? house->openDemand[slot]
                                                                       : std::uint16_t{0};
    }

    EntityId<Delivery> World::openDelivery(EntityId<House> sourceId, std::uint8_t ware,
                                           EntityId<House> targetId) {
        // Both counts are 0 for a house that is not alive, and the target's for a ware it does not take.
        if (sourceId == targetId || offeredWares(sourceId, ware) == 0 || openDemand(targetId, ware) == 0) {
            return {};
        }
        House& source = *m_houses.get(sourceId);
        House& target = *m_houses.get(targetId);
        if (!stockPairAllowed(source, target, ware, source.deliveryMode) ||
            (isStore(m_houseTypes, target) && storeBarred(target.owner, ware))) {
            return {};
        }
        const EntityId<Delivery> id =
            m_deliveries.create(Delivery{.source = sourceId, .ware = ware, .target = targetId});
        if (id.empty()) {
            return id;
        }
        ++sourceReservation(source, ware);
        if (isMarket(m_houseTypes, target)) {
            ++target.marketInFlight;
        } else if (usesDemandSlot(m_houseTypes, target)) {
            const std::size_t slot = inputSlot(m_houseEconomy, m_buildWares, target, ware);
            --target.openDemand[slot];
            ++target.inTransitDemand[slot];
        }
        return id;
    }

    bool World::closeDelivery(EntityId<Delivery> id) {
        if (!m_deliveries.isAlive(id)) {
            return false;
        }
        Delivery& delivery = *m_deliveries.get(id);
        // get, not isAlive: a house killed this tick still holds what the record reserved. A picked-up
        // piece spent its reservation on pickup and is lost with the record (L22).
        if (House* source = m_houses.get(delivery.source); source != nullptr && !delivery.pickedUp) {
            --sourceReservation(*source, delivery.ware, true);
        }
        if (House* target = m_houses.get(delivery.target);
            target != nullptr && isMarket(m_houseTypes, *target)) {
            --target->marketInFlight;
        } else if (target != nullptr && usesDemandSlot(m_houseTypes, *target)) {
            const std::size_t slot = inputSlot(m_houseEconomy, m_buildWares, *target, delivery.ware);
            // R4: a closing piece gave its demand up when it was marked. Marked now, so the recompute cannot
            // mark this record again.
            if (!delivery.closing) {
                --target->inTransitDemand[slot];
            }
            delivery.closing = true;
            releaseDemand(*target, slot);
        }
        releaseBuilderBooking(delivery.targetUnit);
        // The carrier is free where it stands (L17); startDying overwrites the task right after.
        if (Unit* carrier = m_units.get(delivery.carrier); carrier != nullptr) {
            if (const auto* task = std::get_if<DeliverTask>(&carrier->task);
                task != nullptr && task->delivery == id) {
                carrier->task = NoTask{};
            }
        }
        m_deliveries.kill(id);
        markLogisticsDirty();
        return true;
    }

    void World::retargetDelivery(EntityId<Delivery> id, EntityId<House> targetId, EntityId<Unit> targetUnit) {
        Delivery& delivery = *m_deliveries.get(id);
        // get, not isAlive: a house destroyed this tick still holds the demand the record moved.
        if (House* old = m_houses.get(delivery.target); old != nullptr && isMarket(m_houseTypes, *old)) {
            --old->marketInFlight;
        } else if (old != nullptr && usesDemandSlot(m_houseTypes, *old)) {
            const std::size_t slot = inputSlot(m_houseEconomy, m_buildWares, *old, delivery.ware);
            if (!delivery.closing) {
                --old->inTransitDemand[slot];
            }
            delivery.closing = true; // as in closeDelivery
            releaseDemand(*old, slot);
        }
        delivery.closing = false; // R4: the new target holds its demand again
        releaseBuilderBooking(delivery.targetUnit);
        delivery.targetUnit = targetUnit;
        delivery.target = targetId;
        // As openBuilderDelivery books it: the warrior's demand is no longer open.
        std::erase(m_foodDemands, targetUnit);
        if (House* target = m_houses.get(targetId); target != nullptr && isMarket(m_houseTypes, *target)) {
            ++target->marketInFlight;
        } else if (target != nullptr && usesDemandSlot(m_houseTypes, *target)) {
            const std::size_t slot = inputSlot(m_houseEconomy, m_buildWares, *target, delivery.ware);
            --target->openDemand[slot];
            ++target->inTransitDemand[slot];
        }
        markLogisticsDirty();
    }

    EntityId<Delivery> World::openBuilderDelivery(EntityId<House> sourceId, std::uint8_t ware,
                                                  EntityId<Unit> builder) {
        const bool food = foodDemandOpen(builder, ware);
        if (offeredWares(sourceId, ware) == 0 || (!food && !builderDemandOpen(builder, ware))) {
            return {};
        }
        const EntityId<Delivery> id =
            m_deliveries.create(Delivery{.source = sourceId, .ware = ware, .targetUnit = builder});
        if (id.empty()) {
            return id;
        }
        ++sourceReservation(*m_houses.get(sourceId), ware);
        if (food) {
            std::erase(m_foodDemands, builder);
        } else {
            std::get<BuildTask>(m_units.get(builder)->task).wareInTransit = true;
        }
        return id;
    }

    void World::releaseBuilderBooking(EntityId<Unit> builder) {
        Unit* unit = m_units.get(builder);
        auto* task = unit != nullptr ? std::get_if<BuildTask>(&unit->task) : nullptr;
        if (task != nullptr && task->phase == BuildPhase::FieldWork && task->wareInTransit) {
            task->wareInTransit = false;
            markLogisticsDirty();
        } else if (unit != nullptr && unit->foodRequested) {
            openFoodDemand(builder);
        }
    }

    bool World::foodDemandListed(EntityId<Unit> warrior) const noexcept {
        const auto at = std::ranges::lower_bound(m_foodDemands, warrior.slot, {}, &EntityId<Unit>::slot);
        return at != m_foodDemands.end() && *at == warrior;
    }

    bool World::foodDemandOpen(EntityId<Unit> warrior, std::uint8_t ware) const noexcept {
        return isFoodWare(m_wares, ware) && foodDemandListed(warrior);
    }

    void World::openFoodDemand(EntityId<Unit> warrior) {
        m_foodDemands.insert(std::ranges::lower_bound(m_foodDemands, warrior.slot, {}, &EntityId<Unit>::slot),
                             warrior);
        markLogisticsDirty();
    }

    void World::dropFoodDemand(EntityId<Unit> id) {
        Unit* unit = m_units.get(id);
        if (unit == nullptr || !unit->foodRequested) {
            return;
        }
        // Cleared first, so the released records do not list the warrior again.
        unit->foodRequested = false;
        std::erase(m_foodDemands, id);
        releaseBuilderDeliveries(id);
        markLogisticsDirty();
    }

    bool World::foodDemandsHold() const {
        for (std::size_t i = 0; i < m_foodDemands.size(); ++i) {
            const EntityId<Unit> id = m_foodDemands[i];
            const Unit* unit = m_units.isAlive(id) ? m_units.get(id) : nullptr;
            if (unit == nullptr || !unit->foodRequested || isDeadOrDying(*unit) ||
                (i > 0 && m_foodDemands[i - 1].slot >= id.slot)) {
                return false;
            }
        }
        return true;
    }

    void World::releaseBuilderDeliveries(EntityId<Unit> builder) {
        // As destroyHouse's records: the carrier stops its walk to the builder; one with the piece keeps it
        // and rethinks in its update (deliver.cpp, L20), any other is free where it stands.
        m_deliveries.forEachAlive([this, builder](EntityId<Delivery> record, const Delivery& delivery) {
            if (delivery.targetUnit != builder) {
                return;
            }
            Unit* carrier = m_units.get(delivery.carrier);
            const bool kept = delivery.pickedUp && carrier != nullptr;
            if (carrier != nullptr && std::holds_alternative<WalkAction>(carrier->action)) {
                if (carrier->isStepping()) {
                    carrier->action = AbandonWalkAction{};
                } else {
                    carrier->action = StayAction{};
                    stand(*carrier);
                }
            }
            if (kept) {
                retargetDelivery(record, {});
            } else {
                static_cast<void>(closeDelivery(record));
            }
        });
    }

    void World::assignCarrier(EntityId<Unit> carrierId, EntityId<Delivery> deliveryId) {
        Unit& carrier = *m_units.get(carrierId);
        Delivery& delivery = *m_deliveries.get(deliveryId);
        assert(isFreeCarrier(carrier) && m_units.isAlive(carrierId) && delivery.carrier.empty());
        delivery.carrier = carrierId;
        carrier.task = DeliverTask{.delivery = deliveryId};
        // L16, L23: free throughout its Stay(60), so the order ends the stay and its `?` at once.
        carrier.thought = UnitThought::None;
        if (auto* stay = std::get_if<StayAction>(&carrier.action)) {
            stay->ticksLeft = 0;
        }
    }

    bool World::isFreeCarrier(const Unit& unit) const noexcept {
        return m_serfType.has_value() && unit.type == *m_serfType &&
               std::holds_alternative<NoTask>(unit.task) && !isDeadOrDying(unit) &&
               unit.owner != kNatureOwner && unit.group.empty() && unit.deliveryHold == 0;
    }

    bool World::assignBuilder(EntityId<Unit> unit, EntityId<HousePlan> planId) {
        HousePlan* plan = m_housePlans.isAlive(planId) ? m_housePlans.get(planId) : nullptr;
        return plan != nullptr && linkBuilder(unit, plan->hand, &plan->builder,
                                              BuildTask{.kind = PlanKind::House, .housePlan = planId});
    }

    bool World::assignBuilder(EntityId<Unit> unit, EntityId<FieldPlan> planId) {
        FieldPlan* plan = m_fieldPlans.isAlive(planId) ? m_fieldPlans.get(planId) : nullptr;
        return plan != nullptr && linkBuilder(unit, plan->hand, &plan->builder,
                                              BuildTask{.kind = plan->kind, .fieldPlan = planId});
    }

    bool World::assignBuilder(EntityId<Unit> unit, EntityId<House> siteId) {
        const House* site = m_houses.isAlive(siteId) ? m_houses.get(siteId) : nullptr;
        const Unit* builder = m_units.isAlive(unit) ? m_units.get(unit) : nullptr;
        // R1, A8: a Done house is a job only while damaged with its repair flag on.
        const bool repair = site != nullptr && site->buildState == BuildState::Done;
        if (site == nullptr || builder == nullptr || (repair && (!site->repair || site->damage == 0))) {
            return false;
        }
        // S18: builders are counted from the tasks, as a site has no builder field. A Fenced site has one
        // digger at most, and an ownerless one is resumed at its first undug tile (gap 3).
        const bool fenced = site->buildState == BuildState::Fenced;
        std::uint32_t builders = 0;
        m_units.forEachAlive([&](EntityId<Unit>, const Unit& other) {
            const auto* task = std::get_if<BuildTask>(&other.task);
            const bool holds = task != nullptr && task->site == siteId &&
                               (fenced ? task->phase == BuildPhase::Dig || task->phase == BuildPhase::WalkOut
                                       : task->phase >= BuildPhase::Approach);
            builders += holds ? 1 : 0;
        });
        if (fenced) {
            const std::optional<DigStep> step = firstUndugStep(*site);
            return builders == 0 && step &&
                   linkBuilder(unit, site->owner, nullptr,
                               BuildTask{.kind = PlanKind::House,
                                         .phase = BuildPhase::Dig,
                                         .site = siteId,
                                         .tileIndex = step->index});
        }
        return builders < m_houseTypes.types[site->type].maxBuilders &&
               linkBuilder(unit, site->owner, nullptr,
                           BuildTask{.kind = PlanKind::House,
                                     .phase = BuildPhase::Approach,
                                     .site = siteId,
                                     .hitSpots = hitSpotsOf(*site, *builder),
                                     .repair = repair});
    }

    bool World::setRepair(std::uint8_t hand, EntityId<House> id, bool on) {
        House* house = m_houses.isAlive(id) ? m_houses.get(id) : nullptr;
        if (house == nullptr || house->owner != hand) {
            return false;
        }
        house->repair = on;
        return true;
    }

    void World::apply(std::uint8_t hand, const SetRepair& command) {
        static_cast<void>(setRepair(hand, command.house, command.on));
    }

    void World::apply(std::uint8_t hand, const SetDeliveryMode& command) {
        House* house = m_houses.isAlive(command.house) ? m_houses.get(command.house) : nullptr;
        if (house == nullptr || house->owner != hand || house->buildState != BuildState::Done ||
            !m_houseTypes.types[house->type].acceptsWares() || command.mode > DeliveryMode::TakeOut) {
            return;
        }
        house->pendingMode = command.mode;
        house->modeAt = m_tick + kDeliveryModeDelay;
    }

    void World::apply(std::uint8_t hand, const SetHouseAccept& command) {
        House* house = m_houses.isAlive(command.house) ? m_houses.get(command.house) : nullptr;
        if (house == nullptr || house->owner != hand || command.ware >= kWareCount) {
            return;
        }
        if (refusesInputs(m_houseTypes, *house)) {
            // The armor workshop flags each of its inputs on its own, with no Shift for all (KM_Houses.pas:
            // 1001-1004); the queued demand stays, openDemand hides it.
            if (!command.all &&
                wareSlot(m_houseEconomy, house->type, true, command.ware) < data::kHouseWareSlots) {
                house->notAccept[command.ware] = !command.accept;
                markLogisticsDirty();
            }
            return;
        }
        if (!isStockTarget(m_houseTypes, *house)) {
            return;
        }
        const bool barracks = sim::isBarracks(m_houseTypes, *house);
        // A barracks takes only arms wares, so only they carry a flag (KM_HouseBarracks.pas:259-271).
        if (barracks && !isArmsWare(m_wares, command.ware)) {
            return;
        }
        // D8: immediate, unlike the delivery mode; the next pass drops deliveries the house now refuses.
        if (command.all) {
            for (std::uint8_t ware = 0; ware < kWareCount; ++ware) {
                if (!barracks || isArmsWare(m_wares, ware)) {
                    house->notAccept[ware] = !command.accept;
                }
            }
        } else {
            house->notAccept[command.ware] = !command.accept;
        }
        markLogisticsDirty();
    }

    void World::apply(std::uint8_t hand, const SetHouseTakeOut& command) {
        House* house = m_houses.isAlive(command.house) ? m_houses.get(command.house) : nullptr;
        if (house == nullptr || house->owner != hand || !isStockTarget(m_houseTypes, *house) ||
            command.ware >= kWareCount) {
            return;
        }
        const bool barracks = sim::isBarracks(m_houseTypes, *house);
        if (barracks && !isArmsWare(m_wares, command.ware)) {
            return;
        }
        // D5: immediate; the next pass pairs by it, and a serf walking for a kept ware abandons
        // (deliver.cpp).
        for (std::uint8_t ware = 0; ware < kWareCount; ++ware) {
            if (command.all ? !barracks || isArmsWare(m_wares, ware) : ware == command.ware) {
                house->notTakeOut[ware] = !command.allow;
            }
        }
        markLogisticsDirty();
    }

    void World::apply(std::uint8_t hand, const SetBarracksRecruitAccept& command) {
        House* house = m_houses.isAlive(command.house) ? m_houses.get(command.house) : nullptr;
        if (house == nullptr || house->owner != hand || !sim::isBarracks(m_houseTypes, *house)) {
            return;
        }
        // D7: immediate; seekHome skips the barracks and a recruit walking there seeks again (updateGoHome).
        house->notAcceptRecruit = !command.accept;
    }

    void World::apply(std::uint8_t hand, const SetClosedForWorker& command) {
        House* house = m_houses.isAlive(command.house) ? m_houses.get(command.house) : nullptr;
        if (house == nullptr || house->owner != hand || house->buildState != BuildState::Done ||
            house->type >= m_houseEconomy.size() || !m_houseEconomy[house->type].worker.has_value() ||
            sim::isBarracks(m_houseTypes, *house)) {
            return;
        }
        // D9: immediate; seekHome skips a closed house, so a reopened one is findable from the next tick.
        house->closedForWorker = !house->closedForWorker;
        HouseStats& stats = m_handStats[house->owner].houses[house->type];
        if (house->closedForWorker) {
            --stats.open;
        } else {
            ++stats.open;
        }
    }

    void World::apply(std::uint8_t hand, const SetWoodcutterMode& command) {
        House* house = m_houses.isAlive(command.house) ? m_houses.get(command.house) : nullptr;
        if (house == nullptr || house->owner != hand || house->buildState != BuildState::Done ||
            house->type >= m_houseEconomy.size() || command.mode > WoodcutterMode::PlantOnly) {
            return;
        }
        const auto& fieldWork = m_houseEconomy[house->type].fieldWork;
        const auto works = [&](data::FieldWorkKind kind) {
            return std::ranges::find(fieldWork, kind, &data::FieldWork::kind) != fieldWork.end();
        };
        if (!works(data::FieldWorkKind::Chop) || !works(data::FieldWorkKind::Plant)) {
            return;
        }
        // P10: immediate, read by the next plan. A switch to a single mode re-arms the exhausted message
        // (Remake KM_HouseWoodcutters.pas:89-91); no event, as a cleared state has none.
        if (command.mode != house->woodcutterMode && command.mode != WoodcutterMode::PlantAndFell) {
            house->exhausted = HouseExhaustion::None;
        }
        house->woodcutterMode = command.mode;
    }

    void World::apply(std::uint8_t hand, const SetWareDistribution& command) {
        if (hand >= kMaxPlayers ||
            command.ware >= std::min(m_wareDistribution.rows.size(), data::kDistributionRows) ||
            command.house >=
                std::min(m_wareDistribution.rows[command.ware].slots.size(), data::kDistributionSlots) ||
            command.value > data::kMaxDistribution) {
            return;
        }
        m_distribution[hand][command.ware][command.house] = command.value;
        // R2, R3: at once and in the same call, every house of the hand asks anew; R4 for a lowering.
        m_houses.forEachAlive([&](EntityId<House>, House& house) {
            if (house.owner == hand) {
                updateInputDemand(house);
            }
        });
    }

    void World::updateDeliveryMode(House& house) noexcept {
        if (house.modeAt == 0 || m_tick < house.modeAt) {
            return;
        }
        house.modeAt = 0;
        if (house.pendingMode != house.deliveryMode) {
            house.deliveryMode = house.pendingMode;
            markLogisticsDirty();
        }
    }

    bool World::setWareOrder(std::uint8_t hand, EntityId<House> id, std::uint8_t slot, std::int16_t delta) {
        House* house = m_houses.isAlive(id) ? m_houses.get(id) : nullptr;
        if (house == nullptr || house->owner != hand) {
            return false;
        }
        const data::HouseTypeDefinition& type = houseTypes().types[house->type];
        if (!type.orders || slot >= type.outputs.size()) {
            return false;
        }
        house->order[slot] = static_cast<std::uint16_t>(
            std::clamp(house->order[slot] + delta, 0, static_cast<int>(kMaxWareOrder)));
        house->orderCompletedShown = false;
        return true;
    }

    void World::apply(std::uint8_t hand, const SetWareOrder& command) {
        static_cast<void>(setWareOrder(hand, command.house, command.slot, command.delta));
    }

    bool World::demolishHouse(std::uint8_t hand, EntityId<House> id) {
        // R3: repair switches off (A §1); setRepair also holds the owner check.
        if (!setRepair(hand, id, false)) {
            return false;
        }
        destroyHouse(id, hand);
        return true;
    }

    void World::apply(std::uint8_t hand, const DemolishHouse& command) {
        static_cast<void>(demolishHouse(hand, command.house));
    }

    bool World::linkBuilder(EntityId<Unit> id, std::uint8_t hand, EntityId<Unit>* builder,
                            const BuildTask& task) {
        Unit* unit = m_units.isAlive(id) ? m_units.get(id) : nullptr;
        if (unit == nullptr || !isFreeBuilder(*unit) || unit->owner != hand ||
            (builder != nullptr && !builder->empty())) {
            return false;
        }
        if (builder != nullptr) {
            *builder = id;
        }
        unit->task = task;
        // Remake thinks of building on the walk to a plan and through a site's hits; a dig is thoughtless.
        unit->thought = task.phase == BuildPhase::Dig ? UnitThought::None : UnitThought::Build;
        if (auto* stay = std::get_if<StayAction>(&unit->action)) {
            stay->ticksLeft = 0;
        }
        return true;
    }

    bool World::isFreeBuilder(const Unit& unit) const noexcept {
        return m_builderType.has_value() && unit.type == *m_builderType &&
               std::holds_alternative<NoTask>(unit.task) && !isDeadOrDying(unit) &&
               unit.owner != kNatureOwner && unit.group.empty();
    }

    EntityId<House> World::houseAt(TilePos tile) const noexcept {
        EntityId<House> found;
        // A Fenced, Digged or House lock means exactly that a house's plan covers the tile
        // (housesMatchTerrain).
        if (!m_terrain.containsTile(tile.x, tile.y) ||
            (lockBit(m_terrain.lockAt(tile.x, tile.y)) & kFootprintLocks) == 0) {
            return found;
        }
        m_houses.forEachAlive([&](EntityId<House> id, const House& house) {
            forEachPlanTile(m_terrain, m_houseTypes.types[house.type].plan, house.x, house.y,
                            [&](std::int32_t x, std::int32_t y) {
                                if (x == tile.x && y == tile.y) {
                                    found = id;
                                }
                            });
        });
        return found;
    }

    bool World::fieldAllowed(const FieldEntry& entry) const noexcept {
        if (entry.tile >= m_terrain.objects().size() || entry.kind > FieldKind::Wine) {
            return false;
        }
        const auto x = static_cast<std::int32_t>(entry.tile % static_cast<std::uint32_t>(m_terrain.width()));
        const auto y = static_cast<std::int32_t>(entry.tile / static_cast<std::uint32_t>(m_terrain.width()));
        const std::vector<data::FieldStage>& stages =
            entry.kind == FieldKind::Corn ? m_fieldStages.corn : m_fieldStages.wine;
        if (!data::fieldStageIndex(stages, entry.age, entry.stubble) ||
            (lockBit(m_terrain.lockAt(x, y)) & kFootprintLocks) != 0) {
            return false;
        }
        // Corn stages mostly have no object, so a corn tile lives in the saved look only (F7).
        const std::uint8_t object = m_terrain.objectAt(x, y);
        return entry.kind == FieldKind::Corn ||
               (object != Terrain::kNoObject &&
                std::ranges::any_of(stages, [object](const data::FieldStage& s) {
                    return !s.keepObject && s.object == object;
                }));
    }

    std::optional<FieldEntry> World::fieldAt(TilePos tile) const noexcept {
        if (!m_terrain.containsTile(tile.x, tile.y)) {
            return std::nullopt;
        }
        const auto index = static_cast<std::uint32_t>(m_terrain.tileIndex(tile.x, tile.y));
        const auto found = std::ranges::lower_bound(m_fields, index, {}, &FieldEntry::tile);
        if (found == m_fields.end() || found->tile != index) {
            return std::nullopt;
        }
        return *found;
    }

    bool World::insertMissionField(TilePos tile, FieldKind kind, std::uint8_t stage) {
        const std::vector<data::FieldStage>& stages =
            kind == FieldKind::Corn ? m_fieldStages.corn : m_fieldStages.wine;
        if (!m_terrain.containsTile(tile.x, tile.y) || stage >= stages.size()) {
            return false;
        }
        const FieldEntry entry = missionFieldEntry(
            m_seed, static_cast<std::uint32_t>(m_terrain.tileIndex(tile.x, tile.y)), kind, stages[stage]);
        // Checked against the object the mission left: a wine field needs its crop object already, which
        // placeField would write.
        if (!fieldAllowed(entry)) {
            return false;
        }
        return placeField(tile, kind, entry.age, entry.stubble);
    }

    bool World::placeField(TilePos tile, FieldKind kind, std::uint8_t age, bool stubble) {
        if (!m_terrain.containsTile(tile.x, tile.y) || kind > FieldKind::Wine) {
            return false;
        }
        const std::vector<data::FieldStage>& stages =
            kind == FieldKind::Corn ? m_fieldStages.corn : m_fieldStages.wine;
        const std::optional<std::size_t> stage = data::fieldStageIndex(stages, age, stubble);
        if (!stage) {
            return false;
        }
        const FieldEntry entry{.tile = static_cast<std::uint32_t>(m_terrain.tileIndex(tile.x, tile.y)),
                               .kind = kind,
                               .age = age,
                               .stubble = stubble};
        // The rules see the stage's object, since a wine field needs one; the tile keeps its own until then.
        const std::uint8_t before = m_terrain.objectAt(tile.x, tile.y);
        const std::uint8_t object = stages[*stage].keepObject ? before : stages[*stage].object;
        m_terrain.setTileObject(tile.x, tile.y, object);
        const bool allowed = fieldAllowed(entry);
        m_terrain.setTileObject(tile.x, tile.y, before);
        if (!allowed) {
            return false;
        }
        setTreeObject(entry.tile, object, m_tickDirty);
        setField(entry);
        return true;
    }

    void World::setField(const FieldEntry& entry) {
        const auto found = std::ranges::lower_bound(m_fields, entry.tile, {}, &FieldEntry::tile);
        if (found != m_fields.end() && found->tile == entry.tile) {
            *found = entry;
        } else {
            m_fields.insert(found, entry);
        }
        queueFieldGrowth(entry);
        // The renderer draws a field's ground from the registry; the tile's top-left corner covers the tile.
        const auto width = static_cast<std::uint32_t>(m_terrain.width());
        m_tickDirty.include(static_cast<std::int32_t>(entry.tile % width),
                            static_cast<std::int32_t>(entry.tile / width), TerrainDirtyMask::Field);
    }

    bool World::assignWorker(EntityId<Unit> unitId, EntityId<House> houseId) {
        Unit* unit = m_units.get(unitId);
        House* house = m_houses.get(houseId);
        if (unit == nullptr || !m_units.isAlive(unitId) || isDeadOrDying(*unit) || !unit->home.empty() ||
            house == nullptr || !m_houses.isAlive(houseId) || house->buildState != BuildState::Done ||
            !house->worker.empty() || house->closedForWorker || house->owner != unit->owner ||
            house->type >= m_houseEconomy.size() ||
            m_houseEconomy[house->type].worker != static_cast<std::size_t>(unit->type)) {
            return false;
        }
        unit->home = houseId;
        house->worker = unitId;
        return true;
    }

    void World::releaseWorker(EntityId<Unit> unitId) {
        Unit* unit = m_units.get(unitId);
        if (unit == nullptr || unit->home.empty()) {
            return;
        }
        // A Dying house still resolves: destroyHouse releases its worker after the kill.
        House* house = m_houses.get(unit->home);
        assert(house != nullptr && (house->worker == unitId || isBarracks(*house)) &&
               "World: worker link broken");
        if (house->worker == unitId) {
            house->worker = {};
        } else {
            dropRecruit(unit->home, unitId); // a barracks' recruit (B2)
        }
        unit->home = {};
    }

    bool World::enterHouse(EntityId<Unit> id, EntityId<House> houseId) {
        Unit* unit = m_units.get(id);
        const House* house = m_houses.get(houseId);
        if (unit == nullptr || !m_units.isAlive(id) || isDeadOrDying(*unit) || house == nullptr ||
            !m_houses.isAlive(houseId) || unit->insideHouse || unit->isStepping()) {
            return false;
        }
        const TilePos entrance =
            toTilePos(data::entranceTile(m_houseTypes.types[house->type], house->x, house->y));
        // Q1 rows 1, 6, 7: a normal step N, holding the entrance; finishEntry takes the unit in.
        if (unit->tile !=
                toTilePos(data::tileBelowEntrance(m_houseTypes.types[house->type], house->x, house->y)) ||
            !m_occupancy.contains(entrance) || !m_occupancy.isFree(entrance)) {
            return false;
        }
        unit->action = AbandonWalkAction{};
        unit->insideOf = houseId;
        startStep(id, *unit, Direction::N,
                  std::max<std::uint16_t>(m_unitDefinitions.stepTicksOf(unit->type).straight, 1));
        return true;
    }

    // Q1 rows 4, 6, 9: in the tick the step reaches the entrance, so that tick's snapshot no longer draws
    // the unit. A house lost during the step (destroyHouse clears insideOf) leaves the unit on the tile it
    // lands on; so does an entry step that ends otherwise, which drops insideOf. True when it took the unit
    // in.
    bool World::finishEntry(EntityId<Unit> id, Unit& unit) {
        if (unit.insideOf.empty() || unit.insideHouse || (unit.isStepping() && unit.step != unit.stepTotal)) {
            return false;
        }
        House* house = m_houses.get(unit.insideOf);
        if (house == nullptr || unit.stepTotal == 0 || unit.step != unit.stepTotal || isDeadOrDying(unit) ||
            unit.next != toTilePos(data::entranceTile(m_houseTypes.types[house->type], house->x, house->y))) {
            unit.insideOf = {};
            return false;
        }
        completeStep(unit);
        m_occupancy.clear(unit.tile);
        unit.insideHouse = true;
        // B2: a recruit joins its barracks' list in the tick it is inside.
        if (unit.home == unit.insideOf && house->worker != id && isBarracks(*house)) {
            house->recruits.push_back(id);
        }
        unit.action = StayAction{};
        stand(unit);
        return true;
    }

    bool World::isBarracks(const House& house) const noexcept {
        return house.type < m_houseTypes.types.size() && !m_houseTypes.types[house.type].equips.empty();
    }

    bool World::storeBarred(std::uint8_t owner, std::uint8_t ware) const {
        if (ware >= kWareCount || !isArmsWare(m_wares, ware)) {
            return false;
        }
        // Remake KM_HandLogistics.pas:1239-1259 scans the completed barracks only (FindHouse's default).
        bool barred = false;
        m_houses.forEachAlive([&](EntityId<House>, const House& house) {
            barred = barred || (house.owner == owner && house.buildState == BuildState::Done &&
                                sim::isBarracks(m_houseTypes, house) &&
                                house.deliveryMode == DeliveryMode::Delivery && !house.notAccept[ware]);
        });
        return barred;
    }

    bool World::stockPairAllowed(const House& source, const House& target, std::uint8_t ware,
                                 DeliveryMode mode) const noexcept {
        const bool evacuates = mode == DeliveryMode::TakeOut && ware < kWareCount && !source.notTakeOut[ware];
        if (sim::isBarracks(m_houseTypes, source)) {
            return isMarket(m_houseTypes, target) || (evacuates && isStockTarget(m_houseTypes, target));
        }
        return !isStore(m_houseTypes, source) || !isStore(m_houseTypes, target) || evacuates;
    }

    bool World::hostsRecruit(const House& house, UnitType type) const noexcept {
        return isBarracks(house) && house.type < m_houseEconomy.size() &&
               m_houseEconomy[house.type].resident == static_cast<std::uint8_t>(type);
    }

    void World::dropRecruit(EntityId<House> houseId, EntityId<Unit> unit) {
        if (House* house = m_houses.get(houseId); house != nullptr) {
            if (const auto found = std::ranges::find(house->recruits, unit); found != house->recruits.end()) {
                house->recruits.erase(found);
            }
        }
    }

    bool World::homeLinkHolds(EntityId<Unit> id, const Unit& unit) const {
        const House* home = m_houses.get(unit.home);
        if (unit.home.empty() || (home != nullptr && home->worker == id)) {
            return true;
        }
        // A barracks' recruit (B2): of its hand, and on its list while inside.
        return home != nullptr && hostsRecruit(*home, unit.type) && home->owner == unit.owner &&
               (!unit.insideHouse || unit.insideOf != unit.home ||
                std::ranges::find(home->recruits, id) != home->recruits.end());
    }

    bool World::recruitsHold(EntityId<House> id, const House& house) const {
        if (house.recruits.empty()) {
            return true;
        }
        if (!isBarracks(house)) {
            return false;
        }
        std::vector<std::uint32_t> slots;
        slots.reserve(house.recruits.size());
        for (const EntityId<Unit> recruit : house.recruits) {
            const Unit* unit = m_units.get(recruit);
            if (!m_units.isAlive(recruit) || unit->home != id || !unit->insideHouse || unit->insideOf != id) {
                return false;
            }
            slots.push_back(recruit.slot);
        }
        std::ranges::sort(slots);
        return std::ranges::adjacent_find(slots) == slots.end();
    }

    bool World::leaveHouse(EntityId<Unit> id) {
        Unit* unit = m_units.get(id);
        const House* house = unit == nullptr ? nullptr : m_houses.get(unit->insideOf);
        if (house == nullptr || !m_units.isAlive(id) || !unit->insideHouse) {
            return false;
        }
        const TilePos entrance =
            toTilePos(data::entranceTile(m_houseTypes.types[house->type], house->x, house->y));
        const Passability passability = passabilityOf(unit->type);
        const auto free = [&](TilePos tile) {
            return canPlaceUnit(unit->type, tile) && m_passability.passable(tile.x, tile.y, passability) &&
                   (tile.x == entrance.x || m_vertexOccupancy.canCross(entrance, tile));
        };
        // Q1 row 8 (a), (b), (d): below the entrance, else a free side of it, else wait inside. The push of
        // an idle ally (c) is not modelled.
        Direction direction = Direction::S;
        if (!free(neighbour(entrance, Direction::S))) {
            const bool left = free(neighbour(entrance, Direction::SW));
            const bool right = free(neighbour(entrance, Direction::SE));
            if (!left && !right) {
                return false;
            }
            const bool pickLeft =
                left && (!right || core::RandomStream(
                                       core::RngKey{.seed = m_seed,
                                                    .domain = static_cast<std::uint16_t>(RngDomain::Work),
                                                    .salt = static_cast<std::uint16_t>(WorkSalt::DoorSide),
                                                    .subject = id.slot,
                                                    .nonce = m_tick})
                                           .below(2) == 0);
            direction = pickLeft ? Direction::SW : Direction::SE;
        }
        const data::StepTicks ticks = m_unitDefinitions.stepTicksOf(unit->type);
        // Inside, the unit holds no tile, so its step out takes only the street tile, as in KaM Remake's
        // WalkOut: a unit stepping in from that tile keeps the entrance it holds, and the two pass in the
        // doorway. startStep frees the tile it starts from, so the entrance's holder is put back.
        const std::uint32_t entranceHolder = m_occupancy.occupantAt(entrance);
        dropRecruit(unit->insideOf, id);
        unit->insideHouse = false;
        unit->insideOf = {};
        unit->tile = entrance;
        unit->next = entrance;
        unit->action = AbandonWalkAction{};
        startStep(id, *unit, direction,
                  std::max<std::uint16_t>(isDiagonal(direction) ? ticks.diagonal : ticks.straight, 1));
        if (entranceHolder != 0) {
            m_occupancy.place(entrance, entranceHolder - 1);
        }
        return true;
    }

    void World::standOutside(EntityId<Unit> id, Unit& unit, TilePos tile) {
        m_occupancy.place(tile, id.slot);
        dropRecruit(unit.insideOf, id);
        unit.insideHouse = false;
        unit.insideOf = {};
        unit.tile = tile;
        unit.next = tile;
        unit.step = 0;
        unit.stepTotal = 0;
        unit.action = StayAction{};
        stand(unit);
        joinGroupOnExit(id, unit);
    }

    // KaM Remake places the unit in its own next update; here at once, so no saved unit is inside a house
    // that no longer exists.
    void World::evictWorker(EntityId<Unit> id, TilePos entrance) {
        Unit& unit = *m_units.get(id);
        const Passability passability = passabilityOf(unit.type);
        // No area at the entrance: any area will do, as in KaM Remake's FindPlaceForUnit.
        const AreaId area = m_terrain.containsTile(entrance.x, entrance.y)
                                ? m_passability.walkConnectAt(entrance.x, entrance.y, passability)
                                : kNoArea;
        const auto suits = [&](TilePos tile) {
            return canPlaceUnit(unit.type, tile) && m_passability.passable(tile.x, tile.y, passability) &&
                   (area == kNoArea || m_passability.walkConnectAt(tile.x, tile.y, passability) == area);
        };
        // The entry, the rest and the cycle end here; the inputs taken are lost (C6). A carrier inside on
        // its way out to another house's delivery holds a record destroyHouse did not close.
        dropDelivery(unit);
        unit.task = NoTask{};
        unit.thought = UnitThought::None;
        if (const std::optional<TilePos> tile =
                findPlace(entrance, m_terrain.width(), m_terrain.height(), suits)) {
            standOutside(id, unit, *tile);
            return;
        }
        m_events.emplace_back(UnitDied{
            .unit = id, .type = unit.type, .owner = unit.owner, .killerHand = kNoHand, .tile = unit.next});
        removeUnit(id, unit);
    }

    void World::damageHouse(EntityId<House> id, std::uint16_t amount, std::uint8_t hand) {
        House* house = m_houses.get(id);
        if (house == nullptr || !m_houses.isAlive(id)) {
            return;
        }
        const std::vector<std::int32_t>& maxHealth = m_unitDefinitions.houseMaxHealth;
        // S16: a Wood or Stone site's max HP is its progress and a Fenced site's is 0, so damage reaching it
        // destroys the site.
        const bool fenced = house->buildState == BuildState::Fenced;
        const bool site = house->buildState != BuildState::Done;
        const bool limited = site || house->type < maxHealth.size();
        const std::int32_t health = fenced    ? 0
                                    : site    ? house->progress
                                    : limited ? maxHealth[house->type]
                                              : 0;
        house->damage += amount;
        if (limited) {
            house->damage = std::min(house->damage, health);
        }
        m_events.emplace_back(
            HouseDamaged{.house = id, .owner = house->owner, .byHand = hand, .damage = house->damage});
        if (limited && house->damage >= health) {
            destroyHouse(id, hand);
        }
    }

    std::int32_t World::houseHealth(EntityId<House> id) const noexcept {
        const House* house = m_houses.isAlive(id) ? m_houses.get(id) : nullptr;
        if (house == nullptr) {
            return 0;
        }
        if (house->buildState != BuildState::Done) {
            return std::max(house->progress - house->damage, 0);
        }
        const std::vector<std::int32_t>& maxHealth = m_unitDefinitions.houseMaxHealth;
        return house->type < maxHealth.size() ? maxHealth[house->type] - house->damage
                                              : std::numeric_limits<std::int32_t>::max();
    }

    void World::lockSiteFootprint(const House& site) {
        const data::HouseTypeDefinition& type = m_houseTypes.types[site.type];
        bool locked = true;
        forEachPlanTile(m_terrain, type.plan, site.x, site.y, [&](std::int32_t x, std::int32_t y) {
            locked = locked && m_terrain.lockAt(x, y) == TileLock::House;
        });
        if (locked) {
            return;
        }
        forEachPlanTile(m_terrain, type.plan, site.x, site.y, [this](std::int32_t x, std::int32_t y) {
            m_terrain.setTileLock(x, y, TileLock::House);
        });
        m_passability.update(m_terrain, m_passabilityRules, planRect(site.x, site.y));
        // S22: a unit standing on the footprint goes below the entrance, or the nearest place evictWorker
        // would take, keeping its task; one with no place stays.
        const TilePos door = toTilePos(data::tileBelowEntrance(type, site.x, site.y));
        forEachPlanTile(m_terrain, type.plan, site.x, site.y, [&](std::int32_t x, std::int32_t y) {
            const TilePos tile{.x = x, .y = y};
            const std::uint32_t occupant = m_occupancy.occupantAt(tile);
            Unit* unit = occupant != 0 ? m_units.get(m_units.idAt(occupant - 1)) : nullptr;
            if (unit == nullptr || unit->tile != tile || unit->isStepping() || isDeadOrDying(*unit)) {
                return;
            }
            const Passability passability = passabilityOf(unit->type);
            const AreaId area = m_terrain.containsTile(door.x, door.y)
                                    ? m_passability.walkConnectAt(door.x, door.y, passability)
                                    : kNoArea;
            const auto suits = [&](TilePos at) {
                return canPlaceUnit(unit->type, at) && m_passability.passable(at.x, at.y, passability) &&
                       (area == kNoArea || m_passability.walkConnectAt(at.x, at.y, passability) == area);
            };
            if (const std::optional<TilePos> place =
                    findPlace(door, m_terrain.width(), m_terrain.height(), suits)) {
                m_occupancy.clear(tile);
                standOutside(m_units.idAt(occupant - 1), *unit, *place);
            }
        });
    }

    void World::destroyHouse(EntityId<House> id, std::uint8_t hand) {
        const House* house = m_houses.get(id);
        if (house == nullptr || !m_houses.isAlive(id)) {
            return;
        }
        const House destroyed = *house;
        // P1: the link goes now; a worker outside ends its walk and task in its update (citizen_home.cpp).
        // B8: so does every recruit's, inside or on its way; the units loop below clears their homes.
        releaseWorker(destroyed.worker);
        m_houses.get(id)->recruits.clear();
        // I9: the inn's eaters end their visits in the units loop below.
        m_houses.get(id)->eaters = {};
        // L21: the records end and their carriers are free where they stand (L17, L23). L20: a carrier
        // outside with the piece keeps it; without a target it picks a new one in its update (deliver.cpp).
        // One inside the house loses the piece with it (L22).
        m_deliveries.forEachAlive([this, id](EntityId<Delivery> record, Delivery& delivery) {
            if (delivery.source != id && delivery.target != id) {
                return;
            }
            Unit* carrier = m_units.get(delivery.carrier);
            const bool kept =
                delivery.pickedUp && carrier != nullptr && !(carrier->insideHouse && carrier->insideOf == id);
            // A carrier on its way to this house stops; one carrying from it walks on.
            if (carrier != nullptr && std::holds_alternative<WalkAction>(carrier->action) &&
                (!kept || delivery.target == id)) {
                if (carrier->isStepping()) {
                    carrier->action = AbandonWalkAction{};
                } else {
                    carrier->action = StayAction{};
                    stand(*carrier);
                }
            }
            if (!kept) {
                static_cast<void>(closeDelivery(record));
                return;
            }
            if (delivery.source == id) {
                delivery.source = {}; // spent on pickup, so no save names the freed house
            }
            if (delivery.target == id) {
                retargetDelivery(record, {});
            }
        });
        markLogisticsDirty();
        static_cast<void>(m_houses.kill(id));
        HouseStats& stats = m_handStats[destroyed.owner].houses[destroyed.type];
        if (destroyed.buildState == BuildState::Done) {
            --stats.quantity;
            // A closed house left `open` when it was closed (ST2).
            if (!destroyed.closedForWorker) {
                --stats.open;
            }
        } else {
            --stats.wip;
        }
        // The queue goes with the school, trainee in slot 0 included.
        countTraining(destroyed, -1);
        const data::HouseTypeDefinition& type = m_houseTypes.types[destroyed.type];
        // S11, S21: a Fenced site leaves no rubble but the Dig3 overlay on its tiles. A road the site was
        // placed over stays (research 1.13): the dig records it when it digs the entrance tile, and before
        // that tile is dug any road there is older than the site.
        const bool fenced = destroyed.buildState == BuildState::Fenced;
        // S21: a Stone site or a finished house leaves a ruin: Dig3 on every tile, the road on the entrance
        // included, and rubble inside the outline, drawn in plan order.
        const bool ruin =
            destroyed.buildState == BuildState::Stone || destroyed.buildState == BuildState::Done;
        core::RandomStream random(core::RngKey{.seed = m_seed,
                                               .domain = static_cast<std::uint16_t>(RngDomain::Work),
                                               .salt = static_cast<std::uint16_t>(WorkSalt::Rubble),
                                               .subject = id.slot,
                                               .nonce = m_tick});
        const TilePos entrance = toTilePos(data::entranceTile(type, destroyed.x, destroyed.y));
        const bool entranceRoad = m_terrain.overlayAt(entrance.x, entrance.y) == TileOverlay::Road;
        const bool roadLaid = m_terrain.lockAt(entrance.x, entrance.y) == TileLock::Digged;
        forEachPlanTile(
            m_terrain, type.plan, destroyed.x, destroyed.y,
            [this, &type, &destroyed, fenced, ruin, &random](std::int32_t tileX, std::int32_t tileY) {
                m_terrain.setTileLock(tileX, tileY, TileLock::None);
                if (fenced || ruin) {
                    setTileOverlay({.x = tileX, .y = tileY}, TileOverlay::Dig3);
                }
                const auto row = static_cast<std::size_t>(
                    tileY - destroyed.y + static_cast<std::int32_t>(data::kHousePlanPositionRow));
                const auto column = static_cast<std::size_t>(
                    tileX - destroyed.x + static_cast<std::int32_t>(data::kHousePlanPositionColumn));
                if (ruin && rubbleTile(type.plan, row, column)) {
                    m_terrain.setTileObject(
                        tileX, tileY,
                        static_cast<std::uint8_t>(kRubbleObject + random.below(kRubbleVariants)));
                }
            });
        if (fenced && entranceRoad && (destroyed.entranceHadRoad || !roadLaid)) {
            setTileOverlay(entrance, TileOverlay::Road);
        }
        // S21: a Wood site leaves no ruin, but the road its dig laid on the entrance turns to dug earth.
        if (destroyed.buildState == BuildState::Wood && entranceRoad && !destroyed.entranceHadRoad) {
            setTileOverlay(entrance, TileOverlay::Dig3);
        }
        // The cache keeps a tile's diagonal block with the tile and relabels the whole map, so the plan rect
        // covers the rubble.
        const TileRect tiles = planRect(destroyed.x, destroyed.y);
        m_passability.update(m_terrain, m_passabilityRules, tiles);
        // At once, not at the next walk update: the slot's generation changes in the sweep, and a save
        // naming a freed house in a walk does not load.
        // The same for a member's attack on it: the member stands; the group's order ends in its check.
        // A unit stepping in lands outside (finishEntry); one inside is put out below.
        std::vector<EntityId<Unit>> inside;
        m_units.forEach([this, id, &inside](EntityId<Unit> unitId, Unit& unit) {
            // Only recruits are left with this home: releaseWorker cleared the worker's.
            if (unit.home == id) {
                unit.home = {};
            }
            if (unit.insideOf == id) {
                if (unit.insideHouse) {
                    inside.push_back(unitId);
                } else {
                    unit.insideOf = {};
                }
            }
            if (auto* order = std::get_if<MemberOrderTask>(&unit.task);
                order != nullptr && order->targetHouse == id) {
                if (order->pending == PendingOrder::AttackHouse) {
                    order->pending = PendingOrder::None;
                }
                order->endHouseAttack();
            }
            // The builder digging a destroyed site is free where it stands; a walk ends at its step.
            if (const auto* build = std::get_if<BuildTask>(&unit.task);
                build != nullptr && build->site == id) {
                unit.task = NoTask{};
                unit.thought = UnitThought::None;
                if (std::holds_alternative<StayAction>(unit.action)) {
                    unit.action = StayAction{};
                } else {
                    static_cast<void>(abandonWalk(unitId));
                }
            }
            // I9: a visit to a destroyed inn ends, the food eaten stays eaten; an eater inside is put out
            // below, one stepping in lands outside (finishEntry), one on the way stops at its step.
            if (const auto* eat = std::get_if<EatTask>(&unit.task); eat != nullptr && eat->inn == id) {
                const bool walking = eat->phase == EatPhase::Walk;
                unit.task = NoTask{};
                if (walking && std::holds_alternative<WalkAction>(unit.action)) {
                    static_cast<void>(abandonWalk(unitId));
                }
            }
            const auto* walk = std::get_if<WalkAction>(&unit.action);
            if (walk == nullptr || walk->house != id) {
                return;
            }
            if (unit.isStepping()) {
                unit.action = AbandonWalkAction{};
            } else {
                unit.action = StayAction{};
                stand(unit);
            }
        });
        m_events.emplace_back(HouseDestroyed{
            .house = id, .type = destroyed.type, .owner = destroyed.owner, .byHand = hand, .tiles = tiles});
        // P2: on the freed tiles, so the entrance itself comes first; every unit inside, by slot.
        for (const EntityId<Unit> unitId : inside) {
            evictWorker(unitId, entrance);
        }
    }

    void World::enqueue(const Command& command) {
        m_pending.push_back({.hand = kNoHand, .command = command});
    }

    void World::enqueue(std::uint8_t hand, const Command& command) {
        m_pending.push_back({.hand = hand, .command = command});
    }

    void World::setHandController(std::uint8_t hand, HandController controller) noexcept {
        if (hand < kMaxPlayers && controller <= HandController::Ai) {
            m_handControllers[hand] = controller;
        }
    }

    HandController World::handController(std::uint8_t hand) const noexcept {
        return hand < kMaxPlayers ? m_handControllers[hand] : HandController::Human;
    }

    void World::setAlliance(std::uint8_t hand, std::uint8_t other, Alliance alliance) noexcept {
        if (hand >= kMaxPlayers || other >= kMaxPlayers || hand == other) {
            return;
        }
        const std::uint32_t bit = 1U << other;
        if (alliance == Alliance::Enemy) {
            m_enemies[hand] |= bit;
        } else {
            m_enemies[hand] &= ~bit;
        }
    }

    Alliance World::alliance(std::uint8_t hand, std::uint8_t other) const noexcept {
        if (hand >= kMaxPlayers || other >= kMaxPlayers) {
            return Alliance::Ally;
        }
        return ((m_enemies[hand] >> other) & 1U) != 0 ? Alliance::Enemy : Alliance::Ally;
    }

    void World::setHouseLock(std::uint8_t hand, std::uint8_t type, HouseLock mode) noexcept {
        if (hand < kMaxPlayers && type < m_houseTypes.types.size() && type < kMaxLockableHouseTypes &&
            mode <= HouseLock::Granted) {
            m_houseLocks[hand][type] = mode;
        }
    }

    void World::releaseAllHouses(std::uint8_t hand) noexcept {
        for (std::size_t type = 0; type < m_houseTypes.types.size() && type < kMaxLockableHouseTypes;
             ++type) {
            setHouseLock(hand, static_cast<std::uint8_t>(type), HouseLock::Granted);
        }
    }

    bool World::houseUnlocked(std::uint8_t hand, std::uint8_t type) const noexcept {
        if (hand >= kMaxPlayers || type >= m_houseTypes.types.size() || type >= kMaxLockableHouseTypes) {
            return false;
        }
        switch (m_houseLocks[hand][type]) {
        case HouseLock::Blocked:
            return false;
        case HouseLock::Granted:
            return true;
        case HouseLock::Default:
            break;
        }
        return ((m_houseUnlocked[hand] >> type) & 1U) != 0;
    }

    UnitType World::unitChoice(std::uint8_t hand, UnitChooser chooser) const noexcept {
        const auto index = static_cast<std::size_t>(chooser);
        if (index >= kUnitChooserCount) {
            return UnitType{};
        }
        if (hand < kMaxPlayers) {
            return m_unitChoices[hand][index];
        }
        const std::vector<UnitType>& types = m_unitChoiceTypes[index];
        return types.empty() ? UnitType{} : types.front();
    }

    std::uint8_t World::wareDistribution(std::uint8_t hand, std::size_t row,
                                         std::size_t slot) const noexcept {
        if (hand >= kMaxPlayers || row >= std::min(m_wareDistribution.rows.size(), data::kDistributionRows) ||
            slot >= std::min(m_wareDistribution.rows[row].slots.size(), data::kDistributionSlots)) {
            return data::kMaxDistribution;
        }
        return m_distribution[hand][row][slot];
    }

    std::uint8_t World::distributionCap(std::uint8_t hand, std::uint8_t ware,
                                        std::uint8_t type) const noexcept {
        const std::size_t rows = std::min(m_wareDistribution.rows.size(), data::kDistributionRows);
        for (std::size_t row = 0; row < rows; ++row) {
            const data::DistributionRow& entry = m_wareDistribution.rows[row];
            if (entry.id != ware) {
                continue;
            }
            const std::size_t slots = std::min(entry.slots.size(), data::kDistributionSlots);
            for (std::size_t slot = 0; slot < slots; ++slot) {
                if (entry.slots[slot].houseType == type) {
                    return wareDistribution(hand, row, slot);
                }
            }
        }
        return data::kMaxDistribution;
    }

    bool World::isUnitChoice(UnitChooser chooser, UnitType type) const noexcept {
        const auto index = static_cast<std::size_t>(chooser);
        if (index >= kUnitChooserCount) {
            return false;
        }
        const std::vector<UnitType>& types = m_unitChoiceTypes[index];
        return types.empty() ? type == UnitType{} : std::ranges::find(types, type) != types.end();
    }

    void World::apply(std::uint8_t hand, const SetUnitChoice& command) {
        const auto index = static_cast<std::size_t>(command.building);
        // Without a list there is no page to choose on.
        if (hand < kMaxPlayers && index < kUnitChooserCount && !m_unitChoiceTypes[index].empty() &&
            isUnitChoice(command.building, command.unitType)) {
            m_unitChoices[hand][index] = command.unitType;
        }
    }

    void World::tick() {
        ++m_tick;
        m_events.clear();

        // Before everything else (ADR-0011 pkt 2), so a hit's outcome in this tick does not depend on slots.
        regenerateHitPoints();
        // Trees grow before the units act (economy-g1-production.md T7); a stage that changes passability
        // reaches the cache with the commands' changes at the end of the tick.
        // Falls end first, as in KaM Remake's terrain update (KM_Terrain.pas:5434-5436).
        TerrainDirty& dirty = m_tickDirty;
        updateFallingTrees(dirty);
        growTrees(dirty);
        // Fields grow right after the trees, before the units (economy-g3-production.md F3).
        growFields(dirty);
        // Groups, then units (ADR-0002 point 2, phases 4-5, ADR-0009 pkt 4), projectiles after the units
        // fired this tick (ADR-0011 pkt 2, phase 7), then commands last (phase 8).
        updateGroups();
        updateUnits();
        updateHouses();
        updateSchools();
        updateProjectiles();
        for (const IssuedCommand& issued : m_pending) {
            std::visit(
                [this, &dirty, hand = issued.hand](const auto& c) {
                    if constexpr (kNeedsHand<std::remove_cvref_t<decltype(c)>>) {
                        apply(hand, c);
                    } else {
                        apply(c, dirty);
                    }
                },
                issued.command);
        }
        m_pending.clear();
        m_lastTerrainDirty = dirty;
        sweepUnits();
        if (!dirty.empty()) {
            // A vertex is a corner of the four tiles around it.
            m_passability.update(
                m_terrain, m_passabilityRules,
                TileRect{dirty.rect.x0 - 1, dirty.rect.y0 - 1, dirty.rect.x1, dirty.rect.y1});
            // L14: a route may open or close; the pass comes after the update.
            markLogisticsDirty();
        }
        m_tickDirty = {};
        // A3 (#35): every tick, after the passability update, before the logistics pass.
        updateBuilderAssignment();
        // L14, ADR-0015 pkt 10: after the commands, the sweep and the components, before the snapshot.
        if (logisticsDue()) {
            updateLogistics();
            m_logisticsDirty = false;
        }

        // Debug only: both grids are caches of the pool (ADR-0008 point 2, ADR-0009 pkt 1). The check is
        // O(map), so it runs on the first tick and then every kOccupancyCheckInterval-th tick, so short tests
        // are covered too; the condition reads only the tick count and changes no state.
        assert((m_tick % kOccupancyCheckInterval != 1 || occupancyMatchesUnits()) &&
               "World: occupancy grid diverged from the units");
        assert((m_tick % kOccupancyCheckInterval != 1 || workerLinksHold()) && "World: worker link broken");
        assert((m_tick % kOccupancyCheckInterval != 1 || builderLinksHold()) && "World: builder link broken");
        assert((m_tick % kOccupancyCheckInterval != 1 || deliveriesMatchHouses()) &&
               "World: reservations diverged from the deliveries");
        std::swap(m_previousSnapshot, m_currentSnapshot);
        m_currentSnapshot.capture(m_units, m_unitDefinitions.types, m_deliveries, m_houses, m_houseEconomy,
                                  0);
        matchSnapshotSizes();
        m_projectileSnapshot.capture(m_projectiles, m_tick);
    }

    // The current snapshot only grows (the unit pool never shrinks), so growing the previous one with free
    // slots keeps the view's equal-size guarantee.
    void World::matchSnapshotSizes() {
        m_previousSnapshot.resize(m_currentSnapshot.size());
    }

    void World::apply(const SetVertexHeight& command, TerrainDirty& dirty) noexcept {
        // Any uint8 height is in range (Terrain::kMaxHeight = 255), so only the position is checked.
        if (!m_terrain.containsVertex(command.x, command.y)) {
            return;
        }
        writeHeight(command.x, command.y, command.height, dirty);
    }

    void World::apply(const AdjustVertexHeight& command, TerrainDirty& dirty) noexcept {
        if (!m_terrain.containsVertex(command.x, command.y)) {
            return;
        }
        // int64 so that extreme deltas cannot overflow before the clamp.
        const std::int64_t target = std::int64_t{m_terrain.heightAt(command.x, command.y)} + command.delta;
        const auto clamped =
            static_cast<std::uint8_t>(std::clamp<std::int64_t>(target, 0, Terrain::kMaxHeight));
        writeHeight(command.x, command.y, clamped, dirty);
    }

    void World::apply(const SetVertexKind& command, TerrainDirty& dirty) noexcept {
        if (!m_terrain.containsVertex(command.x, command.y) ||
            !isValidTerrainKind(static_cast<std::uint8_t>(command.kind))) {
            return;
        }
        if (m_terrain.kindAt(command.x, command.y) == command.kind) {
            return;
        }
        m_terrain.setVertexKind(command.x, command.y, command.kind);
        dirty.include(command.x, command.y, TerrainDirtyMask::Kind);
    }

    // A write that leaves the value unchanged is not reported, so consumers never rebuild for no-op edits.
    void World::writeHeight(std::int32_t x, std::int32_t y, std::uint8_t height,
                            TerrainDirty& dirty) noexcept {
        if (m_terrain.heightAt(x, y) == height) {
            return;
        }
        m_terrain.setVertexHeight(x, y, height);
        dirty.include(x, y, TerrainDirtyMask::Height);
    }

    template <class Ar, class Self> void World::visitFields(Ar& ar, Self& self) {
        ar.marker("world");
        ar.value(self.m_tick);
        ar.value(self.m_seed);
        // L14: a load resumes the pass schedule of the uninterrupted run.
        ar.value(self.m_logisticsDirty);
        for (auto& controller : self.m_handControllers) {
            ar.value(controller);
            ar.check(controller <= HandController::Ai);
        }
        for (std::uint32_t hand = 0; hand < kMaxPlayers; ++hand) {
            auto& enemies = self.m_enemies[hand];
            ar.value(enemies);
            // A hand is never its own enemy, and there are no hands past kMaxPlayers.
            ar.check((enemies & ~kAllHands) == 0 && ((enemies >> hand) & 1U) == 0);
        }
        const std::uint32_t houseTypeMask = houseTypeBits(self.m_houseTypes);
        for (std::uint32_t hand = 0; hand < kMaxPlayers; ++hand) {
            auto& unlocked = self.m_houseUnlocked[hand];
            ar.value(unlocked);
            ar.check((unlocked & ~houseTypeMask) == 0);
            for (auto& mode : self.m_houseLocks[hand]) {
                ar.value(mode);
                ar.check(mode <= HouseLock::Granted);
            }
        }
        for (auto& choices : self.m_unitChoices) {
            for (std::size_t chooser = 0; chooser < kUnitChooserCount; ++chooser) {
                ar.value(choices[chooser]);
                ar.check(self.isUnitChoice(static_cast<UnitChooser>(chooser), choices[chooser]));
            }
        }
        // R1: all 16 values per hand, those past the table included (always 0).
        for (auto& values : self.m_distribution) {
            for (auto& row : values) {
                for (auto& value : row) {
                    ar.value(value);
                    ar.check(value <= data::kMaxDistribution);
                }
            }
        }
        // Sized by the type tables; a save of other data does not load.
        auto houseTypeCount = static_cast<std::uint32_t>(self.m_houseTypes.types.size());
        auto unitTypeCount = static_cast<std::uint32_t>(self.m_unitDefinitions.types.types.size());
        ar.count(houseTypeCount, houseTypeCount);
        ar.count(unitTypeCount, unitTypeCount);
        ar.check(houseTypeCount == self.m_houseTypes.types.size() &&
                 unitTypeCount == self.m_unitDefinitions.types.types.size());
        if (!ar.ok()) {
            return;
        }
        for (auto& stats : self.m_handStats) {
            HandStats::visit(ar, stats);
        }
        Terrain::visit(ar, self.m_terrain);
        if (!ar.ok()) {
            return;
        }
        JamMeter::visit(ar, self.m_jam);
        ar.check(self.m_jam.size() == self.m_terrain.locks().size());
        if (!ar.ok()) {
            return;
        }
        ar.marker("trees");
        const auto tiles = static_cast<std::uint32_t>(self.m_terrain.objects().size());
        auto treeCount = static_cast<std::uint32_t>(self.m_trees.size());
        ar.count(treeCount, tiles);
        if constexpr (Ar::kLoading) {
            if (ar.ok()) {
                self.m_trees.resize(treeCount);
            }
        }
        for (std::size_t i = 0; i < self.m_trees.size() && ar.ok(); ++i) {
            auto& tree = self.m_trees[i];
            ar.value(tree.tile);
            ar.value(tree.age);
            // Strictly ascending tiles on the map: the growth wheel and the lookups rely on it.
            ar.check(tree.tile < tiles && (i == 0 || self.m_trees[i - 1].tile < tree.tile));
        }
        auto fallingCount = static_cast<std::uint32_t>(self.m_fallingTrees.size());
        ar.count(fallingCount, tiles);
        if constexpr (Ar::kLoading) {
            if (ar.ok()) {
                self.m_fallingTrees.resize(fallingCount);
            }
        }
        for (auto& falling : self.m_fallingTrees) {
            ar.value(falling.tile);
            ar.value(falling.dueTick);
            ar.value(falling.stump);
            ar.check(falling.tile < tiles);
        }
        ar.marker("fields");
        auto fieldCount = static_cast<std::uint32_t>(self.m_fields.size());
        ar.count(fieldCount, tiles);
        if constexpr (Ar::kLoading) {
            if (ar.ok()) {
                self.m_fields.resize(fieldCount);
            }
        }
        for (std::size_t i = 0; i < self.m_fields.size() && ar.ok(); ++i) {
            auto& field = self.m_fields[i];
            ar.value(field.tile);
            ar.value(field.kind);
            ar.value(field.age);
            ar.value(field.stubble);
            // The terrain (objects, locks) is loaded already.
            ar.check(self.fieldAllowed(field) && (i == 0 || self.m_fields[i - 1].tile < field.tile));
        }
        if (!ar.ok()) {
            return;
        }
        Pool<House>::visit(ar, self.m_houses);
        if constexpr (Ar::kLoading) {
            if (ar.ok()) {
                ar.check(housesMatchTerrain(self.m_terrain, self.m_houses, self.m_houseTypes,
                                            self.m_houseEconomy));
            }
        }
        if (!ar.ok()) {
            return;
        }
        Pool<Unit>::visit(ar, self.m_units);
        Pool<Group>::visit(ar, self.m_groups);
        if constexpr (Ar::kLoading) {
            if (ar.ok()) {
                ar.check(unitsMatchGroups(self.m_terrain, self.m_units, self.m_groups, self.m_houses,
                                          self.m_unitDefinitions));
                // tick - bornTick, a group's age and flag frame, is never negative.
                self.m_groups.forEach([&ar, &self](EntityId<Group>, const Group& group) {
                    ar.check(group.bornTick <= self.m_tick);
                });
                // A walk to a house and a member's attack on one name one of the world's (ADR-0011 pkt
                // 13); tick - lastShotTick and tick - houseAttackTick are never negative (ADR-0011 pkt 6).
                self.m_units.forEach([&ar, &self](EntityId<Unit> id, const Unit& unit) {
                    // The worker link holds both ways (W6), or the unit is a barracks' recruit (B2), and an
                    // inside unit stands.
                    const House* home = self.m_houses.get(unit.home);
                    ar.check(self.homeLinkHolds(id, unit));
                    // destroyHouse puts its inside units out at once (P2) and drops it from those stepping
                    // in, so insideOf names a house; outside it is set only during the entry step, which a
                    // dying unit may not end (finishEntry). A worker inside is inside its home.
                    ar.check(unit.insideOf.empty() || self.m_houses.get(unit.insideOf) != nullptr);
                    ar.check(!unit.insideHouse || (!unit.isStepping() && !unit.insideOf.empty()));
                    ar.check(unit.insideHouse || unit.insideOf.empty() || unit.isStepping() ||
                             isDeadOrDying(unit));
                    // An eater inside is in its inn (I5).
                    const auto* eat = std::get_if<EatTask>(&unit.task);
                    ar.check(!unit.insideHouse || unit.home.empty() || unit.insideOf == unit.home ||
                             (eat != nullptr && unit.insideOf == eat->inn));
                    ar.check(self.eatTaskHolds(id, unit));
                    // The walk-out's stays are inside, its other phases outside or stepping in (I8).
                    const auto* hungry = std::get_if<HungryWalkTask>(&unit.task);
                    ar.check(hungry == nullptr || (hungry->phase == HungryPhase::Stay1 ||
                                                   hungry->phase == HungryPhase::Stay2) == unit.insideHouse);
                    // Entering and resting happen inside (W6, W7), after the step in (Q1 row 4).
                    const auto* goHome = std::get_if<GoHomeTask>(&unit.task);
                    ar.check(goHome == nullptr || goHome->phase < HomePhase::Enter || unit.insideHouse ||
                             (goHome->phase == HomePhase::Enter && unit.isStepping()));
                    // The cycle runs inside, on one of its house's steps (C2); field work also outside (C3).
                    const auto* work = std::get_if<WorkTask>(&unit.task);
                    ar.check(work == nullptr ||
                             (home != nullptr && home->type < self.m_houseEconomy.size() &&
                              (work->phase == WorkPhase::Field
                                   ? unit.insideHouse == work->fieldInside() ||
                                         (work->fieldStep() == FieldStep::Enter && unit.isStepping())
                                   : unit.insideHouse &&
                                         work->step <= self.m_houseEconomy[home->type].houseSteps.size())));
                    // A plan names map tiles, and a planting one a sapling (T2-T5).
                    ar.check(
                        work == nullptr || work->field == FieldAction::None ||
                        (self.m_terrain.containsTile(work->target.x, work->target.y) &&
                         self.m_terrain.containsTile(work->stand.x, work->stand.y) &&
                         (work->field != FieldAction::Plant || self.m_treeRules.isSapling(work->sapling))));
                    const auto* walk = std::get_if<WalkAction>(&unit.action);
                    ar.check(walk == nullptr || walk->house.empty() ||
                             self.m_houses.get(walk->house) != nullptr);
                    const auto* order = std::get_if<MemberOrderTask>(&unit.task);
                    ar.check(order == nullptr || order->targetHouse.empty() ||
                             self.m_houses.get(order->targetHouse) != nullptr);
                    ar.check(order == nullptr || order->houseAttackTick <= self.m_tick);
                    ar.check(unit.lastShotTick <= self.m_tick);
                    // tick - startTick is never negative; a pending exchange's 0 included.
                    const auto* die = std::get_if<DieTask>(&unit.task);
                    ar.check(die == nullptr || die->startTick <= self.m_tick);
                    // Only an animal steers, and its action ends once stuckFor passes stuckTicks.
                    const auto* steer = std::get_if<SteerAction>(&unit.action);
                    ar.check(steer == nullptr ||
                             (unit.owner == kNatureOwner &&
                              steer->stuckFor <= self.m_unitDefinitions.animal.stuckTicks));
                    ar.check(unit.conditionPhase <
                             std::max<std::uint32_t>(self.m_unitDefinitions.types.rules.decayPeriod, 1));
                });
                // A house's worker is a living unit of its owner and of its type's worker type whose home
                // it is (H3, W6);
                // housesMatchTerrain already found the type to have one.
                self.m_houses.forEach([&ar, &self](EntityId<House> id, const House& house) {
                    // The work animation's step, tick - workAnimStart, is never negative.
                    ar.check(house.workAnimStart <= self.m_tick);
                    ar.check(self.schoolMatchesType(house) && house.trainingStart <= self.m_tick);
                    // A barracks' recruits are its living residents inside, each once (B2).
                    ar.check(self.recruitsHold(id, house));
                    // Every held inn slot is its eater's (I5).
                    ar.check(self.innSlotsHold(id, house));
                    // A barracks stores and reserves arms only, as SetHouseAccept and delivery keep it.
                    if (sim::isBarracks(self.m_houseTypes, house)) {
                        for (std::size_t ware = 0; ware < kWareCount; ++ware) {
                            ar.check(isArmsWare(self.m_wares, static_cast<std::uint8_t>(ware)) ||
                                     (house.stock[ware] == 0 && house.reserved[ware] == 0));
                        }
                    }
                    if (house.worker.empty()) {
                        return;
                    }
                    const Unit* worker = self.m_units.get(house.worker);
                    ar.check(self.m_units.isAlive(house.worker) && worker->owner == house.owner &&
                             static_cast<std::size_t>(worker->type) ==
                                 *self.m_houseEconomy[house.type].worker &&
                             worker->home == id);
                });
            }
        }
        if (!ar.ok()) {
            return;
        }
        // After the units, so plansMatchWorld checks the builder links from both ends. The tile index is
        // derived, rebuilt by visit().
        ar.marker("plans");
        Pool<HousePlan>::visit(ar, self.m_housePlans);
        Pool<FieldPlan>::visit(ar, self.m_fieldPlans);
        if constexpr (Ar::kLoading) {
            if (ar.ok()) {
                ar.check(self.plansMatchWorld());
                ar.check(self.handStatsHold());
            }
        }
        if (!ar.ok()) {
            return;
        }
        // Before the records, so deliveriesMatchHouses checks each requesting warrior is listed or booked.
        visitIds(ar, self.m_foodDemands, kMaxUnits);
        if constexpr (Ar::kLoading) {
            if (ar.ok()) {
                ar.check(self.foodDemandsHold());
            }
        }
        if (!ar.ok()) {
            return;
        }
        Pool<Delivery>::visit(ar, self.m_deliveries);
        if constexpr (Ar::kLoading) {
            if (ar.ok()) {
                // L21: the houses' reservation counters are exactly what the records hold.
                ar.check(self.deliveriesMatchHouses());
            }
        }
        if (!ar.ok()) {
            return;
        }
        Pool<Projectile>::visit(ar, self.m_projectiles);
        if constexpr (Ar::kLoading) {
            // elapsed = tick - fireTick is never negative.
            self.m_projectiles.forEach([&ar, &self](EntityId<Projectile>, const Projectile& projectile) {
                ar.check(projectile.fireTick <= self.m_tick);
            });
        }
    }

    template <class Ar, class Self> void World::visit(Ar& ar, Self& self) {
        if constexpr (Ar::kLoading) {
            // The seed and the movement mode are read with the rest of the state.
            World loaded(Terrain(1, 1), self.m_seed, self.m_houseTypes, self.m_unitDefinitions,
                         self.m_passabilityRules, self.m_treeRules, self.m_houseEconomy, self.m_fieldStages,
                         self.m_wares, self.m_marketRatios, self.m_wareDistribution);
            visitFields(ar, loaded);
            if (ar.ok()) {
                loaded.rebuildCaches();
                loaded.rebuildPlanIndex();
                // Every vertex may differ from what consumers built before the load.
                const Terrain& terrain = loaded.m_terrain;
                loaded.m_lastTerrainDirty = TerrainDirty{
                    .rect = {0, 0, terrain.vertexWidth(), terrain.vertexHeight()},
                    .mask = TerrainDirtyMask::Height | TerrainDirtyMask::Kind | TerrainDirtyMask::Overlay};
                loaded.m_logisticsEveryTick = self.m_logisticsEveryTick;
                self = std::move(loaded);
            }
        } else {
            visitFields(ar, self);
        }
    }

    template void World::visit<core::SaveArchive, const World>(core::SaveArchive&, const World&);
    template void World::visit<core::LoadArchive, World>(core::LoadArchive&, World&);
    template void World::visit<core::HashArchive, const World>(core::HashArchive&, const World&);
    template void World::visit<core::SchemaArchive, const World>(core::SchemaArchive&, const World&);

    void World::hashState(core::StateHasher& hasher) const noexcept {
        core::HashArchive archive(hasher);
        visit(archive, *this);
    }

}
