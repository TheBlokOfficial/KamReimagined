#include "ware_slot.hpp"
#include "world_internal.hpp"

#include <kr/sim/world.hpp>

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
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
            std::is_same_v<T, SetWoodcutterMode> || std::is_same_v<T, OrderGroupSplit> ||
            std::is_same_v<T, OrderGroupLink> || std::is_same_v<T, Surrender>;

        // L5: Z, the pieces of an input a house wants in stock, queued and on their way together.
        constexpr std::int32_t kInputDemandCap = 5;
        // D8: the town hall's limit of gold asked for and not yet in stock; its total is its maxGold.
        constexpr std::int32_t kTownHallQueuedCap = 30;

        // KaM Remake AddPlayers: every other hand an enemy, the hand itself an ally.
        std::array<std::uint32_t, kMaxPlayers> defaultEnemies() noexcept {
            std::array<std::uint32_t, kMaxPlayers> enemies{};
            for (std::uint32_t hand = 0; hand < kMaxPlayers; ++hand) {
                enemies[hand] = kAllHands & ~(1U << hand);
            }
            return enemies;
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

    }

    World::World(Terrain terrain, std::uint64_t seed, data::HouseTypeTable houseTypes, UnitDefinitions units,
                 PassabilityRules passabilityRules, TreeRules treeRules,
                 std::vector<data::HouseEconomy> houseEconomy, data::FieldStages fieldStages,
                 const data::WareTable& wares, data::MarketRatios marketRatios,
                 data::WareDistribution wareDistribution)
        : m_terrainState(std::move(terrain), std::move(passabilityRules)),
          m_houseTypes(std::move(houseTypes)), m_unitDefinitions(std::move(units)), m_treeRules(treeRules),
          m_houseEconomy(std::move(houseEconomy)), m_fieldStages(std::move(fieldStages)), m_wares(wares),
          m_marketRatios(std::move(marketRatios)), m_wareDistribution(std::move(wareDistribution)),
          m_seed(seed), m_enemies(defaultEnemies()), m_houseUnlocked(startUnlocked(m_houseTypes)),
          m_jam(m_terrainState.terrain().locks().size()),
          m_fog(m_terrainState.terrain().width(), m_terrainState.terrain().height()) {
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
        // Every hand starts on the first entry, a hand >= kMaxPlayers being unitChoice()'s start.
        for (auto& choices : m_unitChoices) {
            for (std::size_t chooser = 0; chooser < kUnitChooserCount; ++chooser) {
                choices[chooser] = unitChoice(kMaxPlayers, static_cast<UnitChooser>(chooser));
            }
        }
        // Every hand starts on the table's defaults; a table larger than the state keeps only what fits.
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
        // A key with no ware resolves past kWareCount, so the type can never be paid.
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
        std::vector<std::uint32_t> cropTiles;
        cropTiles.reserve(m_fields.size());
        for (const FieldEntry& field : m_fields) {
            cropTiles.push_back(field.tile);
        }
        m_terrainState.rebuild(cropTiles);
        m_occupancy = UnitOccupancy(terrain().width(), terrain().height());
        m_vertexOccupancy = VertexOccupancy(terrain().width(), terrain().height());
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
        m_fog.rebuildViewers(m_houseTypes, fogReceivers());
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

    bool World::eraseUnit(EntityId<Unit> id) {
        const Unit* unit = m_units.isAlive(id) ? m_units.get(id) : nullptr;
        if (unit == nullptr || !unit->group.empty() || unit->isStepping() || isDeadOrDying(*unit)) {
            return false;
        }
        releaseWorker(id);
        if (!unit->insideHouse) {
            m_occupancy.clear(unit->tile);
        }
        if (unit->owner < kMaxPlayers) {
            --m_handStats[unit->owner].units[static_cast<std::size_t>(unit->type)].quantity;
        }
        static_cast<void>(m_units.erase(id));
        // Drawing reads the snapshots, which only a tick would rewrite.
        m_currentSnapshot.generation[id.slot] = 0;
        m_previousSnapshot.generation[id.slot] = 0;
        markLogisticsDirty();
        return true;
    }

    bool World::eraseGroup(EntityId<Group> id) {
        const Group* group = m_groups.isAlive(id) ? m_groups.get(id) : nullptr;
        if (group == nullptr) {
            return false;
        }
        const std::vector<EntityId<Unit>> members = group->members;
        const bool standing = std::ranges::all_of(members, [this](EntityId<Unit> member) {
            const Unit* unit = m_units.isAlive(member) ? m_units.get(member) : nullptr;
            return unit != nullptr && !unit->isStepping() && !isDeadOrDying(*unit);
        });
        if (!standing) {
            return false;
        }
        for (const EntityId<Unit> member : members) {
            m_units.get(member)->group = {};
            static_cast<void>(eraseUnit(member));
        }
        static_cast<void>(m_groups.erase(id));
        return true;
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
            tiles.push_back(terrain().tileIndex(member.tile.x, member.tile.y));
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
                                                         .offenders = {},
                                                         .targetUnit = {},
                                                         .targetGroup = {},
                                                         .followTicker = 0,
                                                         .orderFacing = true,
                                                         .orderTileSet = true,
                                                         .targetHouse = {},
                                                         .hungerTimer = 0});
        std::vector<EntityId<Unit>> created;
        created.reserve(members.size());
        for (const MemberPlacement& member : members) {
            created.push_back(
                createUnit(member.type, owner, member.tile, direction, member.condition, 0, id));
        }
        m_groups.get(id)->members = std::move(created);
        return id;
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
        const bool takeOut = house->deliveryMode == DeliveryMode::TakeOut;
        switch (deliveryKind(m_houseTypes, *house)) {
        case DeliveryKind::Market: {
            // D5, M12: in TakeOut the In stock is offered too.
            const std::int32_t in = takeOut ? house->stock[ware] - house->reserved[ware] : 0;
            return static_cast<std::uint16_t>(house->marketOut[ware] - house->marketOutReserved[ware] + in);
        }
        case DeliveryKind::Store:
        case DeliveryKind::Barracks:
            // D5: a barracks offers in every mode too; stockPairAllowed limits where the pieces go.
            return static_cast<std::uint16_t>(std::max(house->stock[ware] - house->reserved[ware], 0));
        case DeliveryKind::Slots:
            break;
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
        switch (deliveryKind(m_houseTypes, *house)) {
        case DeliveryKind::Store:
            // D8: a refused ware has no demand, so neither the pairing nor a retarget picks this store.
            return house->notAccept[ware] ? std::uint16_t{0} : kUnlimitedDemand;
        case DeliveryKind::Barracks:
            return isArmsWare(m_wares, ware) && !house->notAccept[ware] ? kUnlimitedDemand : std::uint16_t{0};
        case DeliveryKind::Market:
            return marketDemand(*house, ware);
        case DeliveryKind::Slots:
            break;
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
        bookTarget(targetId, ware);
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
        releaseTarget(delivery);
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
        releaseTarget(delivery);
        delivery.closing = false; // R4: the new target holds its demand again
        releaseBuilderBooking(delivery.targetUnit);
        delivery.targetUnit = targetUnit;
        delivery.target = targetId;
        // As openBuilderDelivery books it: the warrior's demand is no longer open.
        std::erase(m_foodDemands, targetUnit);
        bookTarget(targetId, delivery.ware);
        markLogisticsDirty();
    }

    void World::bookTarget(EntityId<House> id, std::uint8_t ware) noexcept {
        House* target = m_houses.get(id);
        if (target == nullptr) {
            return;
        }
        switch (deliveryKind(m_houseTypes, *target)) {
        case DeliveryKind::Market:
            ++target->marketInFlight;
            break;
        case DeliveryKind::Slots: {
            const std::size_t slot = inputSlot(m_houseEconomy, m_buildWares, *target, ware);
            --target->openDemand[slot];
            ++target->inTransitDemand[slot];
            break;
        }
        case DeliveryKind::Store:
        case DeliveryKind::Barracks:
            break;
        }
    }

    void World::releaseTarget(Delivery& delivery) noexcept {
        // get, not isAlive: a house destroyed this tick still holds the demand the record booked.
        House* target = m_houses.get(delivery.target);
        if (target == nullptr) {
            return;
        }
        switch (deliveryKind(m_houseTypes, *target)) {
        case DeliveryKind::Market:
            --target->marketInFlight;
            break;
        case DeliveryKind::Slots: {
            const std::size_t slot = inputSlot(m_houseEconomy, m_buildWares, *target, delivery.ware);
            // R4: a closing piece gave its demand up when it was marked. Marked now, so the recompute cannot
            // mark this record again.
            if (!delivery.closing) {
                --target->inTransitDemand[slot];
            }
            delivery.closing = true;
            releaseDemand(*target, slot);
            break;
        }
        case DeliveryKind::Store:
        case DeliveryKind::Barracks:
            break;
        }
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
               std::holds_alternative<NoTask>(unit.task) && !isDeadOrDying(unit) && !isAnimal(unit) &&
               unit.group.empty() && unit.deliveryHold == 0;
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
               std::holds_alternative<NoTask>(unit.task) && !isDeadOrDying(unit) && !isAnimal(unit) &&
               unit.group.empty();
    }

    std::uint32_t World::idleWorkers(std::uint8_t hand, UnitType type) const {
        std::uint32_t count = 0;
        m_units.forEachAlive([&](EntityId<Unit>, const Unit& unit) {
            if (unit.owner == hand && unit.type == type && (isFreeCarrier(unit) || isFreeBuilder(unit))) {
                ++count;
            }
        });
        return count;
    }

    EntityId<House> World::houseAt(TilePos tile) const noexcept {
        EntityId<House> found;
        // A Fenced, Digged or House lock means exactly that a house's plan covers the tile
        // (housesMatchTerrain).
        if (!terrain().containsTile(tile.x, tile.y) ||
            (lockBit(terrain().lockAt(tile.x, tile.y)) & kFootprintLocks) == 0) {
            return found;
        }
        m_houses.forEachAlive([&](EntityId<House> id, const House& house) {
            forEachPlanTile(terrain(), m_houseTypes.types[house.type].plan, house.x, house.y,
                            [&](std::int32_t x, std::int32_t y) {
                                if (x == tile.x && y == tile.y) {
                                    found = id;
                                }
                            });
        });
        return found;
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

    void World::enqueue(const Command& command) {
        m_pending.push_back({.hand = kNoHand, .command = command});
    }

    void World::enqueue(std::uint8_t hand, const Command& command) {
        m_pending.push_back({.hand = hand, .command = command});
    }

    bool World::dropPendingDepartures(std::uint8_t target) {
        return std::erase_if(m_pending, [target](const IssuedCommand& issued) {
                   const auto* left = std::get_if<HandLeft>(&issued.command);
                   return left != nullptr && left->target == target;
               }) != 0;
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
        m_fog.setReceivers(fogReceivers());
    }

    Alliance World::alliance(std::uint8_t hand, std::uint8_t other) const noexcept {
        if (hand >= kMaxPlayers || other >= kMaxPlayers) {
            return Alliance::Ally;
        }
        return ((m_enemies[hand] >> other) & 1U) != 0 ? Alliance::Enemy : Alliance::Ally;
    }

    void World::startFog(FogMode mode) {
        m_fog.start(mode);
        updateFog();
    }

    void World::updateFog() {
        m_fog.update(m_units, m_houses, m_unitDefinitions, m_houseTypes, fogReceivers(),
                     [this](std::uint32_t tile) { return liveTile(tile); });
    }

    FogReceivers World::fogReceivers() const noexcept {
        FogReceivers receivers{};
        for (std::uint32_t hand = 0; hand < kMaxPlayers; ++hand) {
            receivers[hand] = ~m_enemies[hand] & kAllHands & ~(1U << hand);
        }
        return receivers;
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

    HouseLock World::houseLock(std::uint8_t hand, std::uint8_t type) const noexcept {
        if (hand >= kMaxPlayers || type >= m_houseTypes.types.size() || type >= kMaxLockableHouseTypes) {
            return HouseLock::Default;
        }
        return m_houseLocks[hand][type];
    }

    void World::setUnitLock(std::uint8_t hand, std::uint8_t type, bool locked) noexcept {
        if (hand >= kMaxPlayers || type >= m_unitDefinitions.types.types.size() ||
            type >= kMaxLockableUnitTypes) {
            return;
        }
        const std::uint64_t bit = std::uint64_t{1} << type;
        m_unitLocks[hand] = locked ? m_unitLocks[hand] | bit : m_unitLocks[hand] & ~bit;
    }

    bool World::unitLocked(std::uint8_t hand, std::uint8_t type) const noexcept {
        return hand < kMaxPlayers && type < kMaxLockableUnitTypes && ((m_unitLocks[hand] >> type) & 1U) != 0;
    }

    void World::setTownHallMilitiaLock(std::uint8_t hand, bool locked) noexcept {
        if (hand < kMaxPlayers) {
            m_townHallMilitiaLocks[hand] = locked;
        }
    }

    bool World::townHallMilitiaLocked(std::uint8_t hand) const noexcept {
        return hand < kMaxPlayers && m_townHallMilitiaLocks[hand];
    }

    void World::setTradeLock(std::uint8_t hand, std::uint8_t ware, bool locked) noexcept {
        if (hand >= kMaxPlayers || ware >= kWareCount) {
            return;
        }
        const std::uint32_t bit = 1U << ware;
        m_tradeLocks[hand] = locked ? m_tradeLocks[hand] | bit : m_tradeLocks[hand] & ~bit;
    }

    bool World::tradeLocked(std::uint8_t hand, std::uint8_t ware) const noexcept {
        return hand < kMaxPlayers && ware < kWareCount && ((m_tradeLocks[hand] >> ware) & 1U) != 0;
    }

    void World::setUnlockRule(std::uint8_t hand, std::uint8_t when, std::uint8_t type,
                              HouseLock mode) noexcept {
        const std::size_t count = std::min(m_houseTypes.types.size(), kMaxLockableHouseTypes);
        if (hand >= kMaxPlayers || when >= count || type >= count) {
            return;
        }
        UnlockRuleMasks& rules = m_unlockRules[hand][when];
        if (mode == HouseLock::Granted) {
            rules.granted |= 1U << type;
        } else if (mode == HouseLock::Default) {
            rules.toDefault |= 1U << type;
        }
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

    void World::tick() {
        ++m_tick;
        m_events.clear();
        // Writes between ticks (mission setup, tests) are the starting map, not changes a hand remembers;
        // dropping them keeps the unsaved journals out of the outcome of a save and load.
        m_terrainState.clearJournals();
        m_fieldWrites.clear();
        // A save taken after setup writes loads with a fully rebuilt cache, so the live world must start the
        // tick from the same cache, or the two read different passability in this tick. The writes stay
        // unpublished, so the consumers still learn of them from this tick's lastTerrainDirty().
        finishSetup();

        // Before everything else, so a hit's outcome in this tick does not depend on slots.
        regenerateHitPoints();
        // Trees grow before the units act; a stage that changes passability
        // reaches the cache with the commands' changes at the end of the tick.
        // Falls end first, so a stump is gone before this tick's growth and unit work see the tile.
        updateFallingTrees();
        growTrees();
        // Fields grow right after the trees, before the units.
        growFields();
        // Groups, then units, projectiles after the units fired this tick, then commands last.
        updateGroups();
        updateUnits();
        updateHouses();
        updateSchools();
        updateProjectiles();
        // The fog updates after every move and death of the tick, before the commands.
        updateFog();
        recheckPlans();
        // Canonical order: by hand, issue order within a hand, kNoHand last, so the outcome does not depend
        // on whose commands reached the queue first.
        std::ranges::stable_sort(m_pending, {}, &IssuedCommand::hand);
        for (const IssuedCommand& issued : m_pending) {
            std::visit(
                [this, hand = issued.hand](const auto& c) {
                    if constexpr (kNeedsHand<std::remove_cvref_t<decltype(c)>>) {
                        // A Lost hand gives no more orders, in solo and multiplayer alike, as in the
                        // original: its commands are dropped here, at execution, so every machine drops the
                        // same ones whatever its UI let through. The original's exceptions (speed, saves,
                        // beacons, message reads) are not world commands, and the hand-less ones (terrain
                        // edits, HandLeft) ignore the hand. A hand its goals defeat this tick refuses from
                        // the next one, as goals are judged after this loop; a Surrender takes effect at
                        // once, so the hand's later commands of the same tick are refused too.
                        if (handOutcome(hand) == HandOutcome::Lost) {
                            return;
                        }
                        apply(hand, c);
                    } else {
                        apply(c);
                    }
                },
                issued.command);
        }
        m_pending.clear();
        sweepUnits();
        // The logistics pass comes after the passability update.
        applyTerrainDirty();
        m_terrainState.publishReport();
        // Every tick, after the passability update, before the logistics pass.
        updateBuilderAssignment();
        // After the commands, the sweep and the components, before the snapshot.
        if (logisticsDue()) {
            updateLogistics();
            m_logisticsDirty = false;
        }
        // After every change to the hand statistics, so a goal is decided in the tick it is met.
        updateGoals();
        // The mission events see the goals' result of this tick.
        updateEvents();
        // The charts read the tick's final statistics.
        sampleCharts();
        // Last of the tick's writes, judged against the fog as updated before the commands: a tile changed in
        // grey keeps its state from before the tick for the hands that explored it; one a command changed
        // while the hand saw it keeps the new state if it turns grey at the next fog update, a tick late.
        rememberChangedTiles();

        // Debug only: both grids are caches of the pool. The check is
        // O(map), so it runs on the first tick and then every kOccupancyCheckInterval-th tick, so short tests
        // are covered too; the condition reads only the tick count and changes no state.
        assert((m_tick % kOccupancyCheckInterval != 1 || occupancyMatchesUnits()) &&
               "World: occupancy grid diverged from the units");
        assert((m_tick % kOccupancyCheckInterval != 1 || workerLinksHold()) && "World: worker link broken");
        assert((m_tick % kOccupancyCheckInterval != 1 || builderLinksHold()) && "World: builder link broken");
        assert((m_tick % kOccupancyCheckInterval != 1 || deliveriesMatchHouses()) &&
               "World: reservations diverged from the deliveries");
        assert((m_tick % kOccupancyCheckInterval != 1 || m_fog.viewersMatchSources(m_houseTypes)) &&
               "World: fog viewers diverged from the source table");
        // Terrain changes after the passability update would miss it until the next tick.
        assert(m_terrainState.pending().empty() && "World: terrain changed after the passability update");
        std::swap(m_previousSnapshot, m_currentSnapshot);
        m_currentSnapshot.capture(m_units, m_unitDefinitions.types, m_deliveries, m_houses, m_houseEconomy,
                                  0);
        matchSnapshotSizes();
        m_projectileSnapshot.capture(m_projectiles, m_tick);
    }

    void World::finishSetup() {
        applyTerrainDirty();
    }

    void World::applyTerrainDirty() {
        // A route may open or close.
        if (m_terrainState.settle()) {
            markLogisticsDirty();
        }
    }

    TerrainDirty World::commitTerrainEdits() {
        finishSetup();
        m_fieldWrites.clear();
        return m_terrainState.commit();
    }

    // The current snapshot only grows (the unit pool never shrinks), so growing the previous one with free
    // slots keeps the view's equal-size guarantee.
    void World::matchSnapshotSizes() {
        m_previousSnapshot.resize(m_currentSnapshot.size());
    }

}
