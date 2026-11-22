#include "ware_slot.hpp"
#include "world_internal.hpp"

#include <kr/sim/world.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <variant>
#include <vector>

namespace kr::sim {

    namespace {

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

    }

    // The invariants insertBuiltHouse and the build steps keep, for a loaded world: known types, owners
    // below kMaxPlayers, and Fenced, Digged and House locks on exactly the plan tiles of the houses, each
    // a lock its build state allows (where plans overlap, one both allow). Wares and demand only in the
    // slots the type has, stock only in a house that accepts wares without a recipe or a market, market
    // state only in a market, no more reserved
    // than stored (L21), a worker only in a type with one (the worker itself is checked once the units
    // are loaded), ware orders only in the output slots of a type with orders (O2).
    bool housesMatchTerrain(const Terrain& terrain, const Pool<House>& houses,
                            const data::HouseTypeTable& types, std::span<const data::HouseEconomy> economy) {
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
                valid = valid && (slot < held || (house.wareIn[slot] == 0 && house.openDemand[slot] == 0 &&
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
            valid =
                valid && ((house.buildState == BuildState::Done && types.types[house.type].acceptsWares()) ||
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
            const DeliveryKind kind = deliveryKind(types, house);
            const bool barracks = kind == DeliveryKind::Barracks;
            valid = valid &&
                    (kind == DeliveryKind::Store || barracks ||
                     (refusesOnlyInputs() && none(house.notTakeOut))) &&
                    (barracks || !house.notAcceptRecruit);
            // Equipping may use a barracks' reserved pieces (House::reserved).
            for (std::size_t ware = 0; ware < kWareCount; ++ware) {
                valid = valid && (barracks || house.reserved[ware] <= house.stock[ware]);
            }
            valid = valid && (house.worker.empty() || (row != nullptr && row->worker.has_value()));
            const data::HouseTypeDefinition& type = types.types[house.type];
            for (std::size_t slot = 0; slot < data::kHouseWareSlots; ++slot) {
                valid = valid && (house.order[slot] == 0 || (type.orders && slot < type.outputs.size()));
            }
            valid = valid && ((row != nullptr && row->beasts) ||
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
            const std::uint8_t bit = locks[i] <= kTileLockMax ? lockBit(static_cast<TileLock>(locks[i])) : 0;
            valid = planned[i] == 0 ? (bit & kFootprintLocks) == 0 : (bit & planned[i]) != 0;
        }
        return valid;
    }

    // The invariants insertUnit, insertGroup and the unit phase keep, for a loaded world: known types,
    // valid owners, valid steps, at most one unit per tile and per crossed vertex, every group non-empty,
    // with its order tile on a vertex of the map, its attack targets in existing slots and listing
    // exactly the units whose `group` names it, owned by the group's owner.
    bool unitsMatchGroups(const Terrain& terrain, const Pool<Unit>& units, const Pool<Group>& groups,
                          const Pool<House>& houses, const UnitDefinitions& definitions) {
        bool steps = true;
        units.forEach([&](EntityId<Unit>, const Unit& unit) { steps = steps && isValidStep(terrain, unit); });
        UnitOccupancy occupancy(terrain.width(), terrain.height());
        VertexOccupancy vertices(terrain.width(), terrain.height());
        if (!steps || !occupancy.rebuild(units) || !vertices.rebuild(units)) {
            return false;
        }
        bool valid = true;
        std::vector<std::uint8_t> listed(units.slotCount(), 0);
        groups.forEach([&](EntityId<Group> id, const Group& group) {
            // A group that died this tick has no members until the sweep.
            valid = valid && group.owner < kMaxPlayers && (!group.members.empty() || !groups.isAlive(id)) &&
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
            valid = valid && definitions.knows(unit.type) && isUnitOwner(unit.owner) && unit.hitPoints >= 0 &&
                    unit.hitPoints <= definitions.stats[static_cast<std::size_t>(unit.type)].hitPoints &&
                    unit.group.empty() == (listed[id.slot] == 0) &&
                    (!unit.group.empty() || !std::holds_alternative<MemberOrderTask>(unit.task)) &&
                    (unit.group.empty() || !isDeadOrDying(unit)) &&
                    (unit.group.empty() || !unit.joinsGroupOnExit);
        });
        return valid;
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
                 pairPossible(deliveryKind(m_houseTypes, *source), deliveryKind(m_houseTypes, *target)));
            if (!pairValid || (target == nullptr && !delivery.target.empty()) ||
                (!delivery.targetUnit.empty() &&
                 ((!builderValid && !warriorValid) || !delivery.target.empty())) ||
                (!delivery.carrier.empty() && (task == nullptr || task->delivery != id)) ||
                (task != nullptr && delivery.pickedUp != (task->phase >= DeliverPhase::InSource))) {
                valid = false;
                return;
            }
            // A piece in the carrier's hands holds nothing at its source.
            if (!delivery.pickedUp) {
                switch (deliveryKind(m_houseTypes, *source)) {
                case DeliveryKind::Store:
                case DeliveryKind::Barracks:
                    ++expected[delivery.source.slot].stock[delivery.ware];
                    break;
                case DeliveryKind::Market:
                    ++expected[delivery.source.slot].marketOut[delivery.ware];
                    break;
                case DeliveryKind::Slots:
                    if (const std::size_t out = wareSlot(m_houseEconomy, source->type, false, delivery.ware);
                        out < data::kHouseWareSlots) {
                        ++expected[delivery.source.slot].out[out];
                    } else if (const std::size_t in =
                                   wareSlot(m_houseEconomy, source->type, true, delivery.ware);
                               in < data::kHouseWareSlots) {
                        ++expected[delivery.source.slot].in[in];
                    } else {
                        valid = false;
                    }
                    break;
                }
            }
            if (target == nullptr) {
                return;
            }
            switch (deliveryKind(m_houseTypes, *target)) {
            case DeliveryKind::Barracks:
                // Arms only (its stock is checked with the houses).
                valid = valid && isArmsWare(m_wares, delivery.ware);
                break;
            case DeliveryKind::Market:
                ++expected[delivery.target.slot].marketInFlight;
                break;
            case DeliveryKind::Slots:
                if (const std::size_t in = inputSlot(m_houseEconomy, m_buildWares, *target, delivery.ware);
                    in < data::kHouseWareSlots) {
                    // R4: a closing piece no longer holds the target's demand.
                    expected[delivery.target.slot].inTransit[in] += delivery.closing ? 0 : 1;
                } else {
                    valid = false;
                }
                break;
            case DeliveryKind::Store:
                break;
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

}
