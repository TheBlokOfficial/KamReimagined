#include "door_walk.hpp"
#include "footprint_pos.hpp"
#include "ware_slot.hpp"
#include "world_internal.hpp"

#include <kr/core/random.hpp>
#include <kr/sim/placement.hpp>
#include <kr/sim/rng_domain.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <variant>
#include <vector>

namespace kr::sim {

    namespace {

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

        // Tiles a house plan at (x, y) can cover.
        TileRect planRect(std::int32_t x, std::int32_t y) noexcept {
            const std::int32_t x0 = x - static_cast<std::int32_t>(data::kHousePlanPositionColumn);
            const std::int32_t y0 = y - static_cast<std::int32_t>(data::kHousePlanPositionRow);
            const auto size = static_cast<std::int32_t>(data::kHousePlanSize);
            return {x0, y0, x0 + size, y0 + size};
        }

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
        forEachPlanTile(terrain(), m_houseTypes.types[type].plan, x, y,
                        [this](std::int32_t tileX, std::int32_t tileY) {
                            m_terrainState.setLock(tileX, tileY, TileLock::House);
                        });
        m_terrainState.settleNow(planRect(x, y));
        updateInputDemand(*m_houses.get(id));
        unlockReleasedHouses(owner, type);
        HouseStats& stats = m_handStats[owner].houses[type];
        ++stats.quantity;
        ++stats.open;
        markLogisticsDirty();
        return id;
    }

    bool World::eraseHouse(EntityId<House> id) {
        const House* house = m_houses.isAlive(id) ? m_houses.get(id) : nullptr;
        if (house == nullptr || house->buildState != BuildState::Done) {
            return false;
        }
        std::vector<EntityId<Unit>> inside;
        std::vector<EntityId<Unit>> residents;
        bool refused = false;
        m_units.forEachAlive([&](EntityId<Unit> unitId, const Unit& unit) {
            if (unit.insideOf == id) {
                inside.push_back(unitId);
                refused = refused || !unit.group.empty() || unit.isStepping() || isDeadOrDying(unit);
            } else if (unit.home == id) {
                residents.push_back(unitId);
            }
        });
        if (refused) {
            return false;
        }
        for (const EntityId<Unit> unit : inside) {
            static_cast<void>(eraseUnit(unit));
        }
        for (const EntityId<Unit> unit : residents) {
            releaseWorker(unit);
        }
        const House erased = *m_houses.get(id);
        forEachPlanTile(terrain(), m_houseTypes.types[erased.type].plan, erased.x, erased.y,
                        [this](std::int32_t tileX, std::int32_t tileY) {
                            m_terrainState.setLock(tileX, tileY, TileLock::None);
                        });
        m_terrainState.settleNow(planRect(erased.x, erased.y));
        static_cast<void>(m_houses.erase(id));
        std::vector<HouseStats>& owned = m_handStats[erased.owner].houses;
        --owned[erased.type].quantity;
        if (!erased.closedForWorker) {
            --owned[erased.type].open;
        }
        // An unlocked type stays unlocked in a match; here the mask has to be that of a world which never
        // held the house. `quantity` counts finished houses, the ones that release.
        std::uint32_t unlocked = 0;
        for (std::size_t type = 0; type < m_houseTypes.types.size() && type < kMaxLockableHouseTypes;
             ++type) {
            const auto& releasedBy = m_houseTypes.types[type].releasedBy;
            if (!releasedBy || (*releasedBy < owned.size() && owned[*releasedBy].quantity > 0)) {
                unlocked |= 1U << type;
            }
        }
        m_houseUnlocked[erased.owner] = unlocked;
        markLogisticsDirty();
        return true;
    }

    void World::completeSite(House& site) {
        site.buildState = BuildState::Done;
        lockSiteFootprint(site);
        // Every build ware was delivered before its band's first hit took it, so nothing is left.
        assert(site.wareIn[0] == 0 && site.wareIn[1] == 0 && site.openDemand[0] == 0 &&
               site.openDemand[1] == 0 && site.inTransitDemand[0] == 0 && site.inTransitDemand[1] == 0 &&
               "World: build demand left at Done");
        updateInputDemand(site);
        if (isStockTarget(m_houseTypes, site)) {
            // A new store or barracks copies the accept and take-out flags of the hand's first complete house
            // of its kind, once, so the player need not set them again (isStore and isBarracks skip a site).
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
        ++m_handStats[site.owner].housesBuilt;
        // A diagonal step from the entrance to either side of the tile below it crosses the object of the
        // lower-right tile of the two (canStepDiagonal); a blocking one goes unless a tree, corn or wine.
        const data::HouseTypeDefinition& type = m_houseTypes.types[site.type];
        const TilePos entrance = toTilePos(data::entranceTile(type, site.x, site.y));
        for (const std::int32_t side : {-1, 1}) {
            const TilePos corner{.x = std::max(entrance.x, entrance.x + side), .y = entrance.y + 1};
            if (!terrain().containsTile(corner.x, corner.y)) {
                continue;
            }
            const std::uint8_t object = terrain().objectAt(corner.x, corner.y);
            const auto index = static_cast<std::uint32_t>(terrain().tileIndex(corner.x, corner.y));
            const auto field = std::ranges::lower_bound(m_fields, index, {}, &FieldEntry::tile);
            if (object != Terrain::kNoObject && passabilityRules().diagonalBlocked(object) &&
                m_treeRules.startAge(object) == 0 && (field == m_fields.end() || field->tile != index)) {
                m_terrainState.setObject(corner.x, corner.y, Terrain::kNoObject);
                m_terrainState.settleNow(TileRect{corner.x - 1, corner.y - 1, corner.x + 2, corner.y + 2});
            }
        }
        markLogisticsDirty();
        // No task may name a finished site.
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
        if (type >= kMaxLockableHouseTypes) {
            return;
        }
        // ADR-0026: after the releasedBy chain. The masks hold only known types (setUnlockRule, load check).
        const UnlockRuleMasks& rules = m_unlockRules[owner][type];
        for (std::size_t other = 0; other < kMaxLockableHouseTypes; ++other) {
            HouseLock& lock = m_houseLocks[owner][other];
            if (((rules.granted >> other) & 1U) != 0) {
                lock = HouseLock::Granted;
            } else if (((rules.toDefault >> other) & 1U) != 0 && lock == HouseLock::Blocked) {
                lock = HouseLock::Default;
            }
        }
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
        if (unit->tile != doorOf(*this, *house) || !m_occupancy.contains(entrance) ||
            !m_occupancy.isFree(entrance)) {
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

    bool World::setHouseDamage(EntityId<House> id, std::uint16_t damage) {
        House* house = m_houses.get(id);
        if (house == nullptr || !m_houses.isAlive(id) || house->buildState != BuildState::Done) {
            return false;
        }
        const std::vector<std::int32_t>& maxHealth = m_unitDefinitions.houseMaxHealth;
        house->damage = house->type < maxHealth.size()
                            ? std::min<std::int32_t>(damage, maxHealth[house->type] - 1)
                            : std::int32_t{damage};
        return true;
    }

    bool World::closeForWorker(EntityId<House> id) {
        const House* house = m_houses.get(id);
        if (house == nullptr || !m_houses.isAlive(id)) {
            return false;
        }
        // The command toggles, and keeps the hand's count of open houses.
        if (!house->closedForWorker) {
            apply(house->owner, SetClosedForWorker{.house = id});
        }
        return house->closedForWorker;
    }

    bool World::setStartRallyPoint(EntityId<House> id, TilePos tile) {
        House* house = m_houses.get(id);
        if (house == nullptr || !m_houses.isAlive(id) || house->buildState != BuildState::Done ||
            !isBarracks(*house) || !terrain().containsTile(tile.x, tile.y)) {
            return false;
        }
        house->rallyPoint = tile == doorOf(*this, *house) ? std::nullopt : std::optional{tile};
        return true;
    }

    bool World::placeInside(EntityId<Unit> id, EntityId<House> houseId) {
        Unit* unit = m_units.isAlive(id) ? m_units.get(id) : nullptr;
        const House* house = m_houses.isAlive(houseId) ? m_houses.get(houseId) : nullptr;
        if (unit == nullptr || house == nullptr || house->buildState != BuildState::Done ||
            house->owner != unit->owner || !isFreeCarrier(*unit) || !unit->home.empty() ||
            unit->insideHouse || !unit->insideOf.empty() || unit->isStepping()) {
            return false;
        }
        m_occupancy.clear(unit->tile);
        // An inside unit keeps the entrance as its tile, as one spawned in a house does; it holds none.
        const TilePos entrance =
            toTilePos(data::entranceTile(m_houseTypes.types[house->type], house->x, house->y));
        unit->tile = entrance;
        unit->next = entrance;
        unit->insideHouse = true;
        unit->insideOf = houseId;
        unit->action = StayAction{};
        stand(*unit);
        markLogisticsDirty(); // L14: a free carrier's start moved
        m_currentSnapshot.write(id, *unit, m_unitDefinitions.types, m_deliveries, m_houses, m_houseEconomy,
                                kNoInterpolate);
        return true;
    }

    void World::dropRecruit(EntityId<House> houseId, EntityId<Unit> unit) {
        if (House* house = m_houses.get(houseId); house != nullptr) {
            if (const auto found = std::ranges::find(house->recruits, unit); found != house->recruits.end()) {
                house->recruits.erase(found);
            }
        }
    }

    bool World::leaveHouse(EntityId<Unit> id) {
        Unit* unit = m_units.get(id);
        House* house = unit == nullptr ? nullptr : m_houses.get(unit->insideOf);
        if (house == nullptr || !m_units.isAlive(id) || !unit->insideHouse) {
            return false;
        }
        const TilePos entrance =
            toTilePos(data::entranceTile(m_houseTypes.types[house->type], house->x, house->y));
        const Passability passability = passabilityOf(unit->type);
        const auto free = [&](TilePos tile) {
            return canPlaceUnit(unit->type, tile) &&
                   m_terrainState.passability().passable(tile.x, tile.y, passability) &&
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
        // The house shows its worker inside only while the worker is in it, as in KaM Remake. Every way out
        // (field work, the inn, the hungry walk, starving) passes here, so the picture goes in the tick the
        // worker steps out.
        if (house->worker == id) {
            house->workState = HouseWorkState::Empty;
        }
        dropRecruit(unit->insideOf, id);
        unit->insideHouse = false;
        unit->insideOf = {};
        unit->tile = entrance;
        unit->next = entrance;
        unit->action = AbandonWalkAction{};
        // The vertex only where the unit's update advances the step next (World::m_advancing); elsewhere the
        // step-0 rule of updateUnit takes it, so the exit keeps its timing and enters the vertex once
        // (F-164).
        startStep(id, *unit, direction,
                  std::max<std::uint16_t>(isDiagonal(direction) ? ticks.diagonal : ticks.straight, 1),
                  m_advancing == id);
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
        const AreaId area =
            terrain().containsTile(entrance.x, entrance.y)
                ? m_terrainState.passability().walkConnectAt(entrance.x, entrance.y, passability)
                : kNoArea;
        const auto suits = [&](TilePos tile) {
            return canPlaceUnit(unit.type, tile) &&
                   m_terrainState.passability().passable(tile.x, tile.y, passability) &&
                   (area == kNoArea ||
                    m_terrainState.passability().walkConnectAt(tile.x, tile.y, passability) == area);
        };
        // The entry, the rest and the cycle end here; the inputs taken are lost (C6). A carrier inside on
        // its way out to another house's delivery holds a record destroyHouse did not close.
        dropDelivery(unit);
        unit.task = NoTask{};
        unit.thought = UnitThought::None;
        if (const std::optional<TilePos> tile =
                findPlace(entrance, terrain().width(), terrain().height(), suits)) {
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
        // Damage with no attacking hand (a script's) raises no alert, as in Remake (KM_Houses.pas:1314).
        if (hand != kNoHand) {
            m_events.emplace_back(
                HandAttacked{.owner = house->owner, .kind = AlertKind::Town, .tile = {house->x, house->y}});
        }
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
        forEachPlanTile(terrain(), type.plan, site.x, site.y, [&](std::int32_t x, std::int32_t y) {
            locked = locked && terrain().lockAt(x, y) == TileLock::House;
        });
        if (locked) {
            return;
        }
        forEachPlanTile(terrain(), type.plan, site.x, site.y, [this](std::int32_t x, std::int32_t y) {
            m_terrainState.setLock(x, y, TileLock::House);
        });
        m_terrainState.settleNow(planRect(site.x, site.y));
        // A unit standing on the footprint goes below the entrance, or the nearest place evictWorker
        // would take, keeping its task; one with no place stays.
        const TilePos door = doorOf(*this, site);
        forEachPlanTile(terrain(), type.plan, site.x, site.y, [&](std::int32_t x, std::int32_t y) {
            const TilePos tile{.x = x, .y = y};
            const std::uint32_t occupant = m_occupancy.occupantAt(tile);
            Unit* unit = occupant != 0 ? m_units.get(m_units.idAt(occupant - 1)) : nullptr;
            if (unit == nullptr || unit->tile != tile || unit->isStepping() || isDeadOrDying(*unit)) {
                return;
            }
            const Passability passability = passabilityOf(unit->type);
            const AreaId area = terrain().containsTile(door.x, door.y)
                                    ? m_terrainState.passability().walkConnectAt(door.x, door.y, passability)
                                    : kNoArea;
            const auto suits = [&](TilePos at) {
                return canPlaceUnit(unit->type, at) &&
                       m_terrainState.passability().passable(at.x, at.y, passability) &&
                       (area == kNoArea ||
                        m_terrainState.passability().walkConnectAt(at.x, at.y, passability) == area);
            };
            if (const std::optional<TilePos> place =
                    findPlace(door, terrain().width(), terrain().height(), suits)) {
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
        // The link goes now; a worker outside ends its walk and task in its update (citizen_home.cpp). So
        // does every recruit's, inside or on its way; the units loop below clears their homes.
        releaseWorker(destroyed.worker);
        m_houses.get(id)->recruits.clear();
        // The inn's eaters end their visits in the units loop below.
        m_houses.get(id)->eaters = {};
        // The house's delivery records end and their carriers are free where they stand. A carrier outside
        // with the piece keeps it; without a target it picks a new one in its update (deliver.cpp). One
        // inside the house loses the piece with it.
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
        HandStats& owner = m_handStats[destroyed.owner];
        HouseStats& stats = owner.houses[destroyed.type];
        if (destroyed.buildState == BuildState::Done) {
            --stats.quantity;
            // A closed house left `open` when it was closed.
            if (!destroyed.closedForWorker) {
                --stats.open;
            }
            // Only a finished house counts as lost or destroyed, not a site; another hand, an ally too,
            // destroys.
            if (hand == destroyed.owner) {
                ++owner.housesSelfDemolished;
            } else {
                ++owner.housesLost;
                if (hand < kMaxPlayers) {
                    ++m_handStats[hand].housesDestroyed;
                }
            }
        } else {
            --stats.wip;
        }
        // The queue goes with the school, trainee in slot 0 included.
        countTraining(destroyed, -1);
        const data::HouseTypeDefinition& type = m_houseTypes.types[destroyed.type];
        // A Fenced site leaves no rubble but the Dig3 overlay on its tiles. A road the site was placed over
        // stays: the dig records it when it digs the entrance tile, and before that tile is dug any road
        // there is older than the site.
        const bool fenced = destroyed.buildState == BuildState::Fenced;
        // A Stone site or a finished house leaves a ruin: Dig3 on every tile, the road on the entrance
        // included, and rubble inside the outline, drawn in plan order.
        const bool ruin =
            destroyed.buildState == BuildState::Stone || destroyed.buildState == BuildState::Done;
        core::RandomStream random(core::RngKey{.seed = m_seed,
                                               .domain = static_cast<std::uint16_t>(RngDomain::Work),
                                               .salt = static_cast<std::uint16_t>(WorkSalt::Rubble),
                                               .subject = id.slot,
                                               .nonce = m_tick});
        const TilePos entrance = toTilePos(data::entranceTile(type, destroyed.x, destroyed.y));
        const bool entranceRoad = terrain().overlayAt(entrance.x, entrance.y) == TileOverlay::Road;
        const bool roadLaid = terrain().lockAt(entrance.x, entrance.y) == TileLock::Digged;
        forEachPlanTile(
            terrain(), type.plan, destroyed.x, destroyed.y,
            [this, &type, &destroyed, fenced, ruin, &random](std::int32_t tileX, std::int32_t tileY) {
                m_terrainState.setLock(tileX, tileY, TileLock::None);
                if (fenced || ruin) {
                    setTileOverlay({.x = tileX, .y = tileY}, TileOverlay::Dig3);
                }
                const auto row = static_cast<std::size_t>(
                    tileY - destroyed.y + static_cast<std::int32_t>(data::kHousePlanPositionRow));
                const auto column = static_cast<std::size_t>(
                    tileX - destroyed.x + static_cast<std::int32_t>(data::kHousePlanPositionColumn));
                if (ruin && rubbleTile(type.plan, row, column)) {
                    m_terrainState.setObject(
                        tileX, tileY,
                        static_cast<std::uint8_t>(kRubbleObject + random.below(kRubbleVariants)));
                }
            });
        if (fenced && entranceRoad && (destroyed.entranceHadRoad || !roadLaid)) {
            setTileOverlay(entrance, TileOverlay::Road);
        }
        // A Wood site leaves no ruin, but the road its dig laid on the entrance turns to dug earth.
        if (destroyed.buildState == BuildState::Wood && entranceRoad && !destroyed.entranceHadRoad) {
            setTileOverlay(entrance, TileOverlay::Dig3);
        }
        // The cache keeps a tile's diagonal block with the tile and relabels the whole map, so the plan rect
        // covers the rubble.
        const TileRect tiles = planRect(destroyed.x, destroyed.y);
        m_terrainState.settleNow(tiles);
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
        // On the freed tiles, so the entrance itself comes first; every unit inside, by slot.
        for (const EntityId<Unit> unitId : inside) {
            evictWorker(unitId, entrance);
        }
    }

}
