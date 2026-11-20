#include <kr/core/random.hpp>
#include <kr/sim/combat_detect.hpp>
#include <kr/sim/combat_fight.hpp>
#include <kr/sim/combat_policy.hpp>
#include <kr/sim/formation_assignment.hpp>
#include <kr/sim/group_combat.hpp>
#include <kr/sim/placement.hpp>
#include <kr/sim/rng_domain.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <utility>
#include <variant>
#include <vector>

// Group orders and the group phase of World::tick() (ADR-0009 pkt 6, 7): KaM Remake's OrderWalk, OrderHalt,
// OrderFormation and CheckOrderDone.

namespace kr::sim {

    namespace {

        constexpr std::int32_t kFractionBits = 30;
        constexpr std::uint64_t kOne = std::uint64_t{1} << kFractionBits;
        constexpr std::uint64_t kLn2 = 744261118; // ln 2 in 30-bit fixed point

        // log2(value) in fixed point, value >= 1: the fraction bit by bit from the squared mantissa.
        std::uint64_t log2Fixed(std::uint64_t value) noexcept {
            std::uint64_t whole = 0;
            while ((value >> (whole + 1)) != 0) {
                ++whole;
            }
            std::uint64_t mantissa = (value << kFractionBits) >> whole; // in [1, 2)
            std::uint64_t result = whole << kFractionBits;
            for (std::int32_t bit = kFractionBits - 1; bit >= 0; --bit) {
                mantissa = (mantissa * mantissa) >> kFractionBits;
                if (mantissa >= 2 * kOne) {
                    mantissa >>= 1U;
                    result |= std::uint64_t{1} << bit;
                }
            }
            return result;
        }

        // 2^exponent in fixed point: the Taylor series of e^(r ln 2) for the fraction r, so 2^0 is exact.
        std::uint64_t exp2Fixed(std::uint64_t exponent) noexcept {
            const std::uint64_t x = ((exponent & (kOne - 1)) * kLn2) >> kFractionBits;
            std::uint64_t sum = kOne;
            std::uint64_t term = kOne;
            for (std::uint64_t k = 1; term != 0; ++k) {
                term = ((term * x) >> kFractionBits) / k;
                sum += term;
            }
            return sum << (exponent >> kFractionBits);
        }

        // KaM Remake IsIdle, plus no order waiting to be taken: such a member is about to walk, so the
        // order check neither counts it as idle nor sends it again.
        [[nodiscard]] bool isIdleMember(const Unit& unit) noexcept {
            const auto* stay = std::get_if<StayAction>(&unit.action);
            const auto* order = std::get_if<MemberOrderTask>(&unit.task);
            return stay != nullptr && !stay->locked &&
                   (std::holds_alternative<NoTask>(unit.task) ||
                    (order != nullptr && order->pending == PendingOrder::None));
        }

        // KaM Remake TKMUnitWarrior.OrderDone for a walk.
        [[nodiscard]] bool isOrderDone(const Unit& unit) noexcept {
            const auto* order = std::get_if<MemberOrderTask>(&unit.task);
            return order == nullptr ||
                   (order->pending == PendingOrder::None && (!order->exact || unit.tile == order->orderTile));
        }

        // KaM Remake KMGetDirection between tile centres; `unchanged` for the same tile.
        [[nodiscard]] Direction tileDirection(TilePos from, TilePos to, Direction unchanged) noexcept {
            return directionTowards({.x = core::Fixed::fromInt(from.x), .y = core::Fixed::fromInt(from.y)},
                                    {.x = core::Fixed::fromInt(to.x), .y = core::Fixed::fromInt(to.y)},
                                    unchanged);
        }

        // KaM Remake GetMemberLoc: may lie off the map.
        [[nodiscard]] TilePos slotOf(const Group& group, std::size_t index) noexcept {
            const TilePos offset =
                groupOffset(group.direction, static_cast<std::int32_t>(index), group.unitsPerRow);
            return {group.orderTile.x + offset.x, group.orderTile.y + offset.y};
        }

        // ADR-0012 pkt 9 (R4): after a turn of a standing group its members walk off row by row, from the
        // leader's row back, `gap` ticks apart from `firstTick`, the tick the group phase first takes the
        // order. A member's row is its depth behind the order tile along the old direction `before`, a
        // diagonal depth scaled by 1/sqrt(2) (181/256); a member ahead counts in the leader's row. The
        // leader and the members already on their target do not wait, nor count for the first row.
        void planRowDeparture(Group& group, Pool<Unit>& units, Direction before, std::uint32_t firstTick,
                              std::uint32_t gap) {
            const TilePos back = neighbour(
                {}, static_cast<Direction>((static_cast<std::int32_t>(before) + 4) % kDirectionCount));
            const bool diagonal = back.x != 0 && back.y != 0;
            std::vector<std::int32_t> rows(group.members.size(), -1);
            std::int32_t first = std::numeric_limits<std::int32_t>::max();
            for (std::size_t i = 1; i < group.members.size(); ++i) {
                const Unit* unit = units.get(group.members[i]);
                const auto* task = unit != nullptr ? std::get_if<MemberOrderTask>(&unit->task) : nullptr;
                if (task == nullptr || unit->logicalTile() == task->orderTile) {
                    continue;
                }
                const TilePos at = unit->logicalTile();
                const std::int32_t depth =
                    std::max(0, (at.x - group.orderTile.x) * back.x + (at.y - group.orderTile.y) * back.y);
                rows[i] = diagonal ? (depth * 181 + 128) / 256 : depth;
                first = std::min(first, rows[i]);
            }
            for (std::size_t i = 1; i < group.members.size(); ++i) {
                if (rows[i] >= 0) {
                    std::get<MemberOrderTask>(units.get(group.members[i])->task).departTick =
                        firstTick + gap * static_cast<std::uint32_t>(rows[i] - first);
                }
            }
        }

    }

    std::uint16_t pushbackLimit(std::uint32_t members, const data::GroupRules& rules) noexcept {
        constexpr std::uint64_t kCap = std::numeric_limits<std::uint16_t>::max();
        const std::uint64_t n = std::min<std::uint64_t>(members, Group::kMaxMembers);
        const std::uint64_t factor = rules.pushbackPerMember100;
        if (n == 0 || factor == 0) {
            return 0;
        }
        // n^e = n * n^(e - 1) with e - 1 in [0, 1], so n^(e - 1) <= n and the product fits in 64 bits.
        const auto fraction =
            static_cast<std::uint64_t>(std::clamp<std::int32_t>(rules.pushbackExponent100, 100, 200) - 100);
        const std::uint64_t power = n * exp2Fixed(log2Fixed(n) * fraction / 100);
        const std::uint64_t denominator = 100 * kOne;
        if (power > (kCap + 1) * denominator / factor) {
            return static_cast<std::uint16_t>(kCap);
        }
        const std::uint64_t scaled = power * factor;
        std::uint64_t rounded = scaled / denominator;
        const std::uint64_t twiceRemainder = 2 * (scaled % denominator);
        if (twiceRemainder > denominator || (twiceRemainder == denominator && rounded % 2 == 1)) {
            ++rounded;
        }
        return static_cast<std::uint16_t>(std::min(rounded, kCap));
    }

    bool World::orderGroupWalk(EntityId<Group> id, TilePos tile, std::optional<Direction> direction,
                               OrderSource source) {
        Group* group = m_groups.get(id);
        // KaM Remake's map runs 1..MapX, one vertex column and row past our tiles: a target there is on the
        // map, and its slots that are not tiles send the members to the closest free tiles.
        if (group == nullptr || !m_groups.isAlive(id) || !m_terrain.containsVertex(tile.x, tile.y) ||
            (direction && static_cast<std::int32_t>(*direction) >= kDirectionCount)) {
            return false;
        }
        static_assert(static_cast<std::uint8_t>(GroupOrderKind::Player) ==
                          static_cast<std::uint8_t>(OrderSource::Player) + 1 &&
                      static_cast<std::uint8_t>(GroupOrderKind::Mission) ==
                          static_cast<std::uint8_t>(OrderSource::Mission) + 1);
        issueGroupWalk(*group, tile, direction,
                       static_cast<GroupOrderKind>(static_cast<std::uint8_t>(source) + 1));
        return true;
    }

    bool World::canGroupWalkTo(EntityId<Group> id, TilePos tile) const noexcept {
        const Group* group = m_groups.get(id);
        if (group == nullptr || !m_groups.isAlive(id) || !m_terrain.containsTile(tile.x, tile.y)) {
            return false;
        }
        const Unit* leader = m_units.get(group->members.front());
        if (leader == nullptr) {
            return false;
        }
        const Passability passability = passabilityOf(leader->type);
        const TilePos from = leader->next;
        if (!m_passability.passable(from.x, from.y, passability) ||
            !m_passability.passable(tile.x, tile.y, passability)) {
            return false;
        }
        return m_passability.walkConnectAt(tile.x, tile.y, passability) ==
               m_passability.walkConnectAt(from.x, from.y, passability);
    }

    bool World::orderGroupHalt(EntityId<Group> id) {
        Group* group = m_groups.get(id);
        if (group == nullptr || !m_groups.isAlive(id)) {
            return false;
        }
        const Unit* leader = m_units.get(group->members.front());
        // ADR-0011 pkt 12: an attack, like a walk, halts where the leader is.
        const bool here = group->order != GroupOrder::None || !group->orderTileSet;
        const TilePos tile = here && leader != nullptr ? leader->next : group->orderTile;
        issueGroupWalk(*group, tile, std::nullopt, GroupOrderKind::Halt);
        return true;
    }

    bool World::orderGroupFormation(EntityId<Group> id, std::int32_t turnSteps, std::int32_t rowChange) {
        Group* group = m_groups.get(id);
        if (group == nullptr || !m_groups.isAlive(id)) {
            return false;
        }
        const Direction before = group->direction;
        const bool standing = group->order == GroupOrder::None;
        const std::int32_t steps = (turnSteps % kDirectionCount + kDirectionCount) % kDirectionCount;
        const std::int32_t turned = (static_cast<std::int32_t>(before) + steps) % kDirectionCount;
        group->direction = static_cast<Direction>(turned);
        const std::int64_t maxRows = std::min<std::int64_t>(static_cast<std::int64_t>(group->members.size()),
                                                            std::numeric_limits<std::uint8_t>::max());
        group->unitsPerRow = static_cast<std::uint8_t>(
            std::clamp<std::int64_t>(std::int64_t{group->unitsPerRow} + rowChange, 1, maxRows));
        group->manualFormation = true;
        // KaM Remake OrderRepeat: a standing group halts on its last order tile, a walking one repeats its
        // walk.
        const GroupOrderKind kind =
            group->order == GroupOrder::None ? GroupOrderKind::Halt : group->orderKind;
        issueGroupWalk(*group, group->orderTile, std::nullopt, kind);
        // Group rule rowDepart: only a standing group turned by 90..270 degrees; a walking one turns as is.
        const data::GroupRules& rules = m_unitDefinitions.group;
        if (rules.rowDepart && standing && steps >= 2 && steps <= 6 && group->order == GroupOrder::WalkTo) {
            planRowDeparture(*group, m_units, before, m_tick + 1, rules.rowDepartGap);
        }
        return true;
    }

    bool World::orderGroupAttackUnit(EntityId<Group> id, EntityId<Unit> target, OrderSource source) {
        Group* group = m_groups.get(id);
        const Unit* victim = m_units.get(target);
        if (group == nullptr || !m_groups.isAlive(id) || victim == nullptr || !m_units.isAlive(target) ||
            isDeadOrDying(*victim) || !isEnemy(*this, group->owner, victim->owner)) {
            return false;
        }
        // ADR-0011 pkt 12: only the command clears the offenders, never its repeat.
        group->offenders.clear();
        group->pruneGrace = false;
        group->pushbackCount = 0;
        return issueGroupAttack(*group, target,
                                static_cast<GroupOrderKind>(static_cast<std::uint8_t>(source) + 1), true);
    }

    // KaM Remake OrderAttackUnit: a walk in formation to the target's next tile, for a ranged group to its
    // station (ADR-0011 pkt 12).
    bool World::issueGroupAttack(Group& group, EntityId<Unit> target, GroupOrderKind kind, bool forced) {
        const Unit* victim = m_units.get(target);
        const Unit* leader = group.members.empty() ? nullptr : m_units.get(group.members.front());
        TilePos tile = victim->next;
        const bool ranged = isRangedGroup(*this, group);
        Direction direction = group.orderFacing || leader == nullptr ? group.direction : leader->direction;
        std::vector<EntityId<Unit>> aiming;
        if (ranged) {
            const std::optional<TilePos> station = rangedAttackStation(group, *victim);
            if (!station) {
                // Deviation #17: the order ends as in KaM Remake, but with an event the player can be told
                // by.
                group.order = GroupOrder::None;
                group.targetUnit = {};
                group.targetGroup = {};
                m_events.emplace_back(RangedAttackNoRoute{.group = leader->group, .owner = group.owner});
                return false;
            }
            tile = *station;
            // KaM Remake: the formation faces from the station to the target, whatever it faced before.
            direction = tileDirection(tile, victim->next, group.direction);
            // KaM Remake: a member already shooting with this facing is not restarted, so a repeated order
            // does not twitch its bow.
            for (const EntityId<Unit> member : group.members) {
                const Unit* unit = m_units.get(member);
                const auto* order = unit == nullptr ? nullptr : std::get_if<MemberOrderTask>(&unit->task);
                if (order != nullptr && !order->faceAny && order->faceDir == direction &&
                    std::holds_alternative<FightAction>(unit->action)) {
                    aiming.push_back(member);
                }
            }
        }
        issueGroupWalk(group, tile, direction, kind, forced);
        // After the walk, as it sets the walk's order and may leave early for a formation in place.
        group.order = GroupOrder::AttackUnit;
        // Only a melee attack names no facing (S9); a ranged one faces the target.
        group.orderFacing = ranged;
        group.targetUnit = target;
        group.targetGroup = victim->group;
        for (std::size_t i = 0; i < group.members.size(); ++i) {
            const EntityId<Unit> member = group.members[i];
            if (ranged) {
                const bool keep = std::find(aiming.begin(), aiming.end(), member) != aiming.end();
                static_cast<void>(holdForShot(group, i, *victim, true, keep, forced));
                continue;
            }
            if (Unit* unit = m_units.get(member); unit != nullptr) {
                if (auto* order = std::get_if<MemberOrderTask>(&unit->task)) {
                    order->attackingUnit = target;
                    // The target moves, so no member has an exact slot to wait on (as in the members' help).
                    order->exact = false;
                    // S9: the attack names no facing (orderFacing above).
                    order->faceAny = true;
                }
            }
        }
        return true;
    }

    bool World::orderGroupAttackHouse(EntityId<Group> id, EntityId<House> house, OrderSource source) {
        Group* group = m_groups.get(id);
        const House* target = m_houses.get(house);
        if (group == nullptr || !m_groups.isAlive(id) || target == nullptr || !m_houses.isAlive(house) ||
            !isEnemy(*this, group->owner, target->owner)) {
            return false;
        }
        // As for an attack on a unit, only the command clears the offenders.
        group->offenders.clear();
        group->pruneGrace = false;
        group->pushbackCount = 0;
        issueGroupAttackHouse(*group, house,
                              static_cast<GroupOrderKind>(static_cast<std::uint8_t>(source) + 1));
        return true;
    }

    void World::issueGroupAttackHouse(Group& group, EntityId<House> house, GroupOrderKind kind) {
        group.order = GroupOrder::AttackHouse;
        group.orderKind = kind;
        group.orderTileSet = false;
        group.targetHouse = house;
        // Lanes and targets belong to one order; every member makes for the house on its own.
        group.targetUnit = {};
        group.targetGroup = {};
        group.laneStart = {};
        group.laneRoute.clear();
        group.laneOffsets.clear();
        // The attack on this house goes on (takeMemberOrder); any other order ends at once, as for a walk.
        for (const EntityId<Unit> member : group.members) {
            Unit* unit = m_units.get(member);
            if (unit == nullptr) {
                continue;
            }
            if (auto* order = std::get_if<MemberOrderTask>(&unit->task);
                order != nullptr && order->current == MemberOrder::AttackHouse &&
                order->targetHouse == house) {
                order->pending = PendingOrder::AttackHouse;
                continue;
            }
            unit->task = MemberOrderTask{.pending = PendingOrder::AttackHouse,
                                         .orderTile = unit->next,
                                         .exact = false,
                                         .faceDir = unit->direction,
                                         .departTick = 0,
                                         .forced = true,
                                         .attackingUnit = {},
                                         .current = MemberOrder::Walk,
                                         .targetHouse = house,
                                         .houseAttackPhase = MemberOrderTask::kNoHousePhase,
                                         .houseAttackTick = 0,
                                         .stormDelay = 0,
                                         .faceAny = true,
                                         .traded = false};
        }
    }

    bool World::orderGroupStorm(EntityId<Group> id, OrderSource source) {
        Group* group = m_groups.get(id);
        if (group == nullptr || !m_groups.isAlive(id) || !acceptsStorm(groupOrderContext(id))) {
            return false;
        }
        group->offenders.clear();
        group->pruneGrace = false;
        group->pushbackCount = 0;
        group->order = GroupOrder::Storm;
        group->orderKind = static_cast<GroupOrderKind>(static_cast<std::uint8_t>(source) + 1);
        // Straight ahead from where each member stands: no order tile, no facing, no target.
        group->orderTileSet = false;
        group->orderFacing = false;
        group->targetUnit = {};
        group->targetGroup = {};
        group->targetHouse = {};
        group->laneStart = {};
        group->laneRoute.clear();
        group->laneOffsets.clear();
        // combat.md E15 (C69): row r of the formation starts r * rowDelay ticks after the front row.
        const std::uint32_t rowDelay = m_unitDefinitions.combat.storm.rowDelay;
        for (std::size_t i = 0; i < group->members.size(); ++i) {
            Unit* unit = m_units.get(group->members[i]);
            if (unit == nullptr) {
                continue;
            }
            const std::uint32_t delay = static_cast<std::uint32_t>(i / group->unitsPerRow) * rowDelay;
            unit->task =
                MemberOrderTask{.pending = PendingOrder::Storm,
                                .orderTile = unit->next,
                                .exact = false,
                                .faceDir = unit->direction,
                                .departTick = 0,
                                .forced = true,
                                .attackingUnit = {},
                                .current = MemberOrder::Walk,
                                .targetHouse = {},
                                .houseAttackPhase = MemberOrderTask::kNoHousePhase,
                                .houseAttackTick = 0,
                                .stormDelay = static_cast<std::uint8_t>(std::min<std::uint32_t>(delay, 255)),
                                .faceAny = true,
                                .traded = false};
        }
        return true;
    }

    void World::checkHouseAttack(Group& group) {
        if (const House* house = m_houses.get(group.targetHouse); house != nullptr &&
                                                                  m_houses.isAlive(group.targetHouse) &&
                                                                  isEnemy(*this, group.owner, house->owner)) {
            // A member whose attack has ended (out of reach, a warrior met) takes it again (#18). A pending
            // order is left to be taken first.
            for (const EntityId<Unit> member : group.members) {
                Unit* unit = m_units.get(member);
                auto* order = unit == nullptr ? nullptr : std::get_if<MemberOrderTask>(&unit->task);
                if (order != nullptr && order->current != MemberOrder::AttackHouse &&
                    order->pending == PendingOrder::None && houseAttackRetry(*this, *unit)) {
                    order->pending = PendingOrder::AttackHouse;
                    order->targetHouse = group.targetHouse;
                }
            }
            return;
        }
        for (const EntityId<Unit> member : group.members) {
            if (Unit* unit = m_units.get(member); unit != nullptr) {
                unit->task = NoTask{};
            }
        }
        group.order = GroupOrder::None;
        group.targetHouse = {};
    }

    GroupOrderContext World::groupOrderContext(EntityId<Group> id) const noexcept {
        const Group* group = m_groups.get(id);
        if (group == nullptr || !m_groups.isAlive(id)) {
            return {};
        }
        const Unit* leader = m_units.get(group->members.front());
        bool ranged = false;
        bool storm = false;
        if (leader != nullptr && m_unitDefinitions.knows(leader->type)) {
            const auto& groupType =
                m_unitDefinitions.types.types[static_cast<std::size_t>(leader->type)].groupType;
            ranged = groupType == data::UnitGroupType::Ranged;
            storm = groupType.has_value() && m_unitDefinitions.combat.storm.allows(*groupType);
        }
        return {.ranged = ranged,
                .inFight = groupInFight(*this, *group),
                .blockPlayerOrders = false,
                .stormGroup = storm};
    }

    bool World::mayOrderGroup(std::uint8_t hand, EntityId<Group> id) const noexcept {
        const Group* group = m_groups.get(id);
        return hand < kMaxPlayers && group != nullptr && m_groups.isAlive(id) && group->owner == hand &&
               acceptsGroupOrder(groupOrderContext(id), orderSourceOf(m_handControllers[hand]));
    }

    void World::apply(std::uint8_t hand, const OrderGroupWalk& command) {
        if (mayOrderGroup(hand, command.group)) {
            static_cast<void>(orderGroupWalk(command.group, command.tile, command.direction,
                                             orderSourceOf(m_handControllers[hand])));
        }
    }

    void World::apply(std::uint8_t hand, const OrderGroupHalt& command) {
        if (mayOrderGroup(hand, command.group)) {
            static_cast<void>(orderGroupHalt(command.group));
        }
    }

    void World::apply(std::uint8_t hand, const OrderGroupFormation& command) {
        if (mayOrderGroup(hand, command.group)) {
            static_cast<void>(orderGroupFormation(command.group, command.turnSteps, command.rowDelta));
        }
    }

    void World::apply(std::uint8_t hand, const OrderGroupAttackUnit& command) {
        if (mayOrderGroup(hand, command.group)) {
            static_cast<void>(
                orderGroupAttackUnit(command.group, command.target, orderSourceOf(m_handControllers[hand])));
        }
    }

    void World::apply(std::uint8_t hand, const OrderGroupAttackHouse& command) {
        if (mayOrderGroup(hand, command.group)) {
            static_cast<void>(
                orderGroupAttackHouse(command.group, command.house, orderSourceOf(m_handControllers[hand])));
        }
    }

    void World::apply(std::uint8_t hand, const OrderGroupStorm& command) {
        if (mayOrderGroup(hand, command.group)) {
            static_cast<void>(orderGroupStorm(command.group, orderSourceOf(m_handControllers[hand])));
        }
    }

    void World::apply(std::uint8_t hand, const OrderGroupFeed& command) {
        if (!mayOrderGroup(hand, command.group)) {
            return;
        }
        Group& group = *m_groups.get(command.group);
        // ADR-0011 pkt 12: the order clears the offenders as every player order does.
        group.offenders.clear();
        group.pruneGrace = false;
        group.pushbackCount = 0;
        const std::int32_t feedBelow = m_unitDefinitions.types.rules.feedBelow;
        for (const EntityId<Unit> member : group.members) {
            Unit& unit = *m_units.get(member);
            if (!unit.foodRequested && unit.condition < feedBelow) {
                unit.foodRequested = true;
                openFoodDemand(member);
            }
        }
    }

    void World::issueGroupWalk(Group& group, TilePos tile, std::optional<Direction> direction,
                               GroupOrderKind kind, bool forced) {
        group.orderKind = kind;
        group.direction = direction.value_or(group.direction);
        group.orderTile = tile;
        group.orderFacing = true;
        group.orderTileSet = true;
        // Lanes and targets belong to one order.
        group.targetUnit = {};
        group.targetGroup = {};
        group.targetHouse = {};
        group.laneStart = {};
        group.laneRoute.clear();
        group.laneOffsets.clear();
        bool positioned = true;
        for (std::size_t i = 0; i < group.members.size() && positioned; ++i) {
            const Unit* unit = m_units.get(group.members[i]);
            positioned = unit != nullptr && isIdleMember(*unit) && unit->tile == slotOf(group, i) &&
                         unit->direction == group.direction;
        }
        if (positioned) {
            return;
        }
        group.order = GroupOrder::WalkTo;
        group.pushbackCount = 0;
        const data::GroupRules& rules = m_unitDefinitions.group;
        const std::vector<TilePos> slots = assignGroupSlots(group, rules);
        if (rules.lanes) {
            planGroupLanes(group, slots.front());
        }
        for (std::size_t i = 0; i < group.members.size(); ++i) {
            orderMember(group, i, false, forced);
        }
    }

    std::vector<TilePos> World::assignGroupSlots(Group& group, const data::GroupRules& rules) {
        // Members from the tile they count as standing on (KaM Remake's Position, not the route's start) to
        // the slots nearest them.
        std::vector<TilePos> positions;
        std::vector<TilePos> slots;
        positions.reserve(group.members.size());
        slots.reserve(group.members.size());
        for (std::size_t i = 0; i < group.members.size(); ++i) {
            const Unit* unit = m_units.get(group.members[i]);
            positions.push_back(unit == nullptr ? TilePos{} : unit->logicalTile());
            slots.push_back(slotOf(group, i));
        }
        const std::vector<std::int32_t> assigned = assignMembersToSlots(
            positions, slots, std::int32_t{rules.exactAssignmentMax}, rules.greedySwapPasses);
        std::vector<EntityId<Unit>> reordered;
        reordered.reserve(group.members.size());
        for (const std::int32_t member : assigned) {
            reordered.push_back(group.members[static_cast<std::size_t>(member)]);
        }
        group.members = std::move(reordered);
        return slots;
    }

    void World::groupMembersChanged(Group& group) {
        group.laneStart = {};
        group.laneRoute.clear();
        group.laneOffsets.clear();
    }

    // KaM Remake GetMemberLocExact: the slot is exact when it is on the map, passable for the member and in
    // the WalkConnect area the member walks from; a unit on it does not matter.
    void World::orderMember(const Group& group, std::size_t index, bool correction, bool forced) {
        Unit* unit = m_units.get(group.members[index]);
        if (unit == nullptr) {
            return;
        }
        const auto* previous = std::get_if<MemberOrderTask>(&unit->task);
        const std::uint32_t departTick = correction && previous != nullptr ? previous->departTick : 0;
        // A correction resends the same slot, so the member that traded on the way still trades no more.
        const bool traded = correction && previous != nullptr && previous->traded;
        const TilePos slot = slotOf(group, index);
        const Passability passability = passabilityOf(unit->type);
        const bool exact = m_terrain.containsTile(slot.x, slot.y) &&
                           m_passability.passable(slot.x, slot.y, passability) &&
                           m_passability.walkConnectAt(slot.x, slot.y, passability) ==
                               m_passability.walkConnectAt(unit->next.x, unit->next.y, passability);
        unit->task = MemberOrderTask{.pending = PendingOrder::Walk,
                                     .orderTile = slot,
                                     .exact = exact,
                                     .faceDir = group.direction,
                                     .departTick = departTick,
                                     .forced = forced,
                                     .attackingUnit = {},
                                     .current = MemberOrder::Walk,
                                     .targetHouse = {},
                                     .houseAttackPhase = MemberOrderTask::kNoHousePhase,
                                     .houseAttackTick = 0,
                                     .stormDelay = 0,
                                     .faceAny = !group.orderFacing,
                                     .traded = traded};
    }

    // KaM Remake TakeNextOrder: a walk is redirected without stopping, any other action that
    // canInterruptAction lets go of (with the order's `forced`) is replaced. A walk that has agreed to an
    // exchange keeps it: the order waits for the swap. A member whose row departs later (ADR-0012 pkt 9)
    // waits for its tick too. A Fight starts only from a node, with no range check: the fight validates
    // its target (combat.md E12).
    void World::takeMemberOrder(EntityId<Unit> id, Unit& unit, core::RandomStream& combat) {
        auto* order = std::get_if<MemberOrderTask>(&unit.task);
        // Deviation #28: standing on its own slot ends the member's trade, so it may trade again on the way
        // to a later slot.
        if (order != nullptr && order->exact && unit.tile == order->orderTile &&
            order->pending == PendingOrder::None) {
            order->traded = false;
        }
        if (order == nullptr || order->pending == PendingOrder::None || order->departTick > m_tick) {
            return;
        }
        if (order->pending == PendingOrder::Fight && !m_units.isAlive(order->attackingUnit)) {
            order->pending = PendingOrder::None;
            return;
        }
        // combat.md E14: an attack on the house already attacked changes nothing; else a walk is given up
        // (it finishes its step; not while pushed or exchanging, so the order waits) and the attack starts
        // in phase 0 once the action lets go.
        if (order->pending == PendingOrder::AttackHouse) {
            if (order->current == MemberOrder::AttackHouse) {
                order->pending = PendingOrder::None;
                return;
            }
            if (std::holds_alternative<WalkAction>(unit.action) && !abandonWalk(id)) {
                return;
            }
            if (!canInterruptAction(*this, unit, order->forced)) {
                return;
            }
            order->pending = PendingOrder::None;
            order->current = MemberOrder::AttackHouse;
            order->houseAttackPhase = 0;
            order->houseAttackTick = m_tick;
            order->orderTile = unit.tile;
            return;
        }
        // combat.md E15: a member already storming ignores the new storm; else a walk is given up as for a
        // house attack, but a pushed one too (KaM Remake), and the run starts, with its stamina drawn once
        // the action lets go.
        if (order->pending == PendingOrder::Storm) {
            if (std::holds_alternative<StormAction>(unit.action)) {
                order->pending = PendingOrder::None;
                return;
            }
            if (std::holds_alternative<WalkAction>(unit.action) && !abandonWalk(id, true)) {
                return;
            }
            if (!canInterruptAction(*this, unit, order->forced)) {
                return;
            }
            order->pending = PendingOrder::None;
            order->endHouseAttack();
            const data::StormRules& storm = m_unitDefinitions.combat.storm;
            const std::int32_t stamina = storm.staminaMin + combat.below(storm.staminaRandom);
            unit.action = StormAction{.delayLeft = order->stormDelay,
                                      .stamina = static_cast<std::uint8_t>(std::min(stamina, 255)),
                                      .tilesRun = 0};
            return;
        }
        auto* walk = std::get_if<WalkAction>(&unit.action);
        const bool walking = walk != nullptr && (walk->flags & WalkAction::kDoExchange) == 0;
        const bool onNode = walking && !unit.isStepping() && walk->status != InteractionStatus::Pushed;
        const bool fight = order->pending == PendingOrder::Fight;
        if (walk != nullptr ? !walking || (fight && !onNode)
                            : !canInterruptAction(*this, unit, order->forced)) {
            return;
        }
        order->pending = PendingOrder::None;
        // A walk or a fight taken ends a house attack (combat.md E14, Przerwanie).
        order->endHouseAttack();
        if (fight) {
            fightEnemy(id, unit, order->attackingUnit, combat);
            return;
        }
        const TilePos target =
            order->exact ? order->orderTile : closestTile(id, order->orderTile).value_or(unit.next);
        if (!walking) {
            // A fight left needs a new action even on the unit's own node.
            if (target != unit.next || std::holds_alternative<FightAction>(unit.action)) {
                static_cast<void>(walkUnitTo(id, {.target = target, .distance100 = 0}));
            }
            return;
        }
        // KaM Remake ChangeWalkTo: the walk keeps its step and plans the route to the new goal on its next
        // node (updateWalk); a newer goal replaces a pending one. An order to the walk's current goal
        // changes nothing, a pending goal included, as the Remake compares with fWalkTo only. A pushed walk
        // stops counting as pushed, so it too takes the goal on its next node.
        if (walk->distance100 != WalkAction::kNoGoal && walk->target == target) {
            return;
        }
        if (walk->status == InteractionStatus::Pushed) {
            walk->status = InteractionStatus::None;
        }
        walk->newTarget = target;
        walk->newDistance100 = 0;
    }

    // Before the units (ADR-0009 pkt 4), so a member takes an order and walks in the same tick.
    void World::updateGroups() {
        const std::uint32_t every = m_unitDefinitions.group.orderDoneEvery;
        const std::uint32_t fightEvery = m_unitDefinitions.group.fightCheckEvery;
        m_groups.forEachAlive([&](EntityId<Group> id, Group& group) {
            // ADR-0011 pkt 2, phase 4a (KaM Remake UpdateOrderTargets): a dead or dying target is forgotten
            // every tick; the order check turns to its group or ends the order.
            if (const Unit* target = m_units.get(group.targetUnit);
                !group.targetUnit.empty() &&
                (target == nullptr || !m_units.isAlive(group.targetUnit) || isDeadOrDying(*target))) {
                group.targetUnit = {};
            }
            if (!group.targetGroup.empty() && !m_groups.isAlive(group.targetGroup)) {
                group.targetGroup = {};
            }
            const std::uint32_t age = m_tick - group.bornTick;
            core::RandomStream combat(
                core::RngKey{.seed = m_seed,
                             .domain = static_cast<std::uint16_t>(RngDomain::GroupCombat),
                             .salt = 0,
                             .subject = id.slot,
                             .nonce = m_tick});
            if (fightEvery != 0 && age % fightEvery == 0) {
                checkForFight(group, combat);
            }
            // A fighting group keeps its formation where the fight put it; a ranged one only while every
            // member fights (combat.md E12).
            const auto fighting = [&] {
                return isRangedGroup(*this, group) ? allMembersInFight(*this, group)
                                                   : groupInFight(*this, group);
            };
            if (every != 0 && age % every == 0 && !fighting()) {
                if (group.order == GroupOrder::AttackUnit) {
                    followTarget(group);
                } else if (group.order == GroupOrder::AttackHouse) {
                    checkHouseAttack(group);
                } else {
                    checkOrderDone(group);
                }
            }
            for (const EntityId<Unit> member : group.members) {
                if (Unit* unit = m_units.get(member); unit != nullptr && m_units.isAlive(member)) {
                    takeMemberOrder(member, *unit, combat);
                }
            }
        });
    }

    // KaM Remake OrderRepeat (combat-group.md §4.3): a standing group halts on its order tile, a walking one
    // walks there again, an attacking one attacks again while its target lives (without clearing the
    // offenders, ADR-0011 pkt 12) and otherwise waits for followTarget to pick the target's group mate or
    // end the order. A storm is not repeated: its members stand where their run ended (combat.md E15, C73).
    void World::orderRepeat(Group& group, bool forced) {
        switch (group.order) {
        case GroupOrder::None:
            issueGroupWalk(group, group.orderTile, std::nullopt, GroupOrderKind::Halt, forced);
            return;
        case GroupOrder::WalkTo:
            issueGroupWalk(group, group.orderTile, std::nullopt, group.orderKind, forced);
            return;
        case GroupOrder::AttackUnit:
            if (const Unit* victim = m_units.get(group.targetUnit);
                victim != nullptr && m_units.isAlive(group.targetUnit) && !isDeadOrDying(*victim)) {
                issueGroupAttack(group, group.targetUnit, group.orderKind, forced);
            }
            return;
        case GroupOrder::AttackHouse:
            if (const House* house = m_houses.get(group.targetHouse);
                house != nullptr && m_houses.isAlive(group.targetHouse) &&
                isEnemy(*this, group.owner, house->owner)) {
                issueGroupAttackHouse(group, group.targetHouse, group.orderKind);
            }
            return;
        case GroupOrder::Storm:
            return;
        }
    }

    // KaM Remake CheckOrderDone, goAttackUnit (combat-group.md §1.3, ADR-0011 pkt 12).
    void World::followTarget(Group& group) {
        const Unit* leader = group.members.empty() ? nullptr : m_units.get(group.members.front());
        const Unit* target = m_units.get(group.targetUnit);
        if (target != nullptr && !isEnemy(*this, group.owner, target->owner)) {
            target = nullptr;
        }
        if (target != nullptr && leader != nullptr) {
            if (isRangedGroup(*this, group)) {
                // orderTile is the station (ADR-0011 pkt 12): only a target out of its range is followed,
                // at once. Without a new station the order has ended and the members keep their walks.
                if (!rangedStationReaches(group.orderTile, *target) &&
                    !issueGroupAttack(group, group.targetUnit, group.orderKind, true)) {
                    return;
                }
            } else if (target->next != group.orderTile) {
                ++group.followTicker;
                // The farther the target, the fewer of its moves are followed: GetLengthDiag(leader, target)
                // x 100 in integers, rounded half to even, divided by followDistanceDivisor.
                const data::FightRules& fight = m_unitDefinitions.combat.fight;
                std::int64_t dx = std::int64_t{leader->tile.x} - target->tile.x;
                std::int64_t dy = std::int64_t{leader->tile.y} - target->tile.y;
                dx = dx < 0 ? -dx : dx;
                dy = dy < 0 ? -dy : dy;
                const std::int64_t length100 =
                    100 * std::max(dx, dy) + std::int64_t{fight.followOctileMinor100} * std::min(dx, dy);
                std::int64_t length = length100 / 100;
                const std::int64_t rest = length100 % 100;
                if (rest > 50 || (rest == 50 && length % 2 != 0)) {
                    ++length;
                }
                // combat.json validates the divisor; definitions built in code may leave it 0.
                const std::int64_t divisor = std::max<std::int64_t>(fight.followDistanceDivisor, 1);
                const std::int64_t period = std::max<std::int64_t>(length / divisor, 1);
                if (group.followTicker % period == 0) {
                    issueGroupAttack(group, group.targetUnit, group.orderKind, true);
                }
            }
            // Idle members go back to their places around the order tile, still heading for the target.
            const bool ranged = isRangedGroup(*this, group);
            for (std::size_t i = 0; i < group.members.size(); ++i) {
                Unit* unit = m_units.get(group.members[i]);
                if (unit == nullptr || !isIdleMember(*unit) ||
                    (ranged && holdForShot(group, i, *target, false, false))) {
                    continue;
                }
                const auto* before = std::get_if<MemberOrderTask>(&unit->task);
                const EntityId<Unit> attacking = before != nullptr ? before->attackingUnit : EntityId<Unit>{};
                orderMember(group, i);
                if (auto* order = std::get_if<MemberOrderTask>(&unit->task)) {
                    order->attackingUnit = attacking;
                }
            }
            return;
        }
        // The target is gone: the member of its group nearest the leader, the lower index on a tie, or the
        // end of the order without a turn (the attack has no order direction).
        const Group* targets = m_groups.get(group.targetGroup);
        EntityId<Unit> nearest;
        if (leader != nullptr && targets != nullptr && m_groups.isAlive(group.targetGroup) &&
            isEnemy(*this, group.owner, targets->owner)) {
            std::int64_t best = 0;
            for (const EntityId<Unit> id : targets->members) {
                const Unit* member = m_units.get(id);
                if (member == nullptr || !m_units.isAlive(id) || isDeadOrDying(*member)) {
                    continue;
                }
                const std::int64_t dx = std::int64_t{member->tile.x} - leader->tile.x;
                const std::int64_t dy = std::int64_t{member->tile.y} - leader->tile.y;
                if (nearest.empty() || dx * dx + dy * dy < best) {
                    nearest = id;
                    best = dx * dx + dy * dy;
                }
            }
        }
        if (!nearest.empty()) {
            issueGroupAttack(group, nearest, group.orderKind, true);
            return;
        }
        for (const EntityId<Unit> member : group.members) {
            if (Unit* unit = m_units.get(member); unit != nullptr) {
                unit->task = NoTask{};
            }
        }
        group.order = GroupOrder::None;
        group.targetUnit = {};
        group.targetGroup = {};
    }

    bool World::holdForShot(const Group& group, std::size_t index, const Unit& target, bool minimum,
                            bool aiming, bool forced) {
        Unit* unit = m_units.get(group.members[index]);
        if (unit == nullptr) {
            return false;
        }
        const TilePos at = target.logicalTile();
        const std::int64_t dx = std::int64_t{at.x} - unit->next.x;
        const std::int64_t dy = std::int64_t{at.y} - unit->next.y;
        const std::int64_t max100 = m_unitDefinitions.combat.ranged.maxRange100;
        const bool inRange =
            minimum ? withinRangedRange(*this, *unit, at) : 10000 * (dx * dx + dy * dy) <= max100 * max100;
        if (unit->logicalTile() != slotOf(group, index) && !inRange) {
            return false;
        }
        const auto* stay = std::get_if<StayAction>(&unit->action);
        const bool standing = stay != nullptr && !stay->locked;
        const Direction face =
            standing ? tileDirection(unit->next, target.next, unit->direction) : group.direction;
        unit->task = MemberOrderTask{.pending = standing || aiming ? PendingOrder::None : PendingOrder::Walk,
                                     .orderTile = unit->next,
                                     .exact = true,
                                     .faceDir = face,
                                     .departTick = 0,
                                     .forced = forced,
                                     .attackingUnit = {},
                                     .current = MemberOrder::Walk,
                                     .targetHouse = {},
                                     .houseAttackPhase = MemberOrderTask::kNoHousePhase,
                                     .houseAttackTick = 0,
                                     .stormDelay = 0,
                                     .faceAny = false,
                                     .traded = false};
        if (standing && unit->direction != face) {
            unit->direction = face;
            unit->action = StayAction{.ticksLeft = m_unitDefinitions.group.turnStay, .locked = false};
            stand(*unit);
        }
        return true;
    }

    void World::checkOrderDone(Group& group) {
        if (group.order != GroupOrder::WalkTo) {
            return;
        }
        const data::GroupRules& rules = m_unitDefinitions.group;
        const std::uint16_t limit = pushbackLimit(static_cast<std::uint32_t>(group.members.size()), rules);
        bool executed = true;
        for (std::size_t i = 0; i < group.members.size(); ++i) {
            Unit* unit = m_units.get(group.members[i]);
            if (unit == nullptr) {
                continue;
            }
            // Per member, as in KaM Remake: a correction earlier in this check can already exhaust the limit.
            const bool limitReached = group.pushbackCount > limit;
            const bool idle = isIdleMember(*unit);
            const bool done = isOrderDone(*unit);
            executed = executed && idle && (done || limitReached);
            if (done) {
                // Each member turns as soon as it stands on its slot, without waiting for the rest.
                const auto* order = std::get_if<MemberOrderTask>(&unit->task);
                const Direction face = order != nullptr ? order->faceDir : group.direction;
                if (idle && unit->direction != face) {
                    unit->direction = face;
                    unit->action = StayAction{.ticksLeft = rules.turnStay, .locked = false};
                    stand(*unit);
                }
            } else if (!limitReached && idle) {
                // Pushed off or blocked: back to the slot, a bounded number of times per order. A member
                // waiting for its row's departure still holds its pending order, so it is neither idle nor
                // done: never corrected, never counted against the limit (ADR-0012 pkt 9).
                orderMember(group, i, true);
                if (group.pushbackCount < std::numeric_limits<std::uint16_t>::max()) {
                    ++group.pushbackCount;
                }
            }
        }
        if (!executed) {
            return;
        }
        // KaM Remake OrderNone: the formation stands, facing the order direction, members given up on too.
        for (const EntityId<Unit> member : group.members) {
            if (Unit* unit = m_units.get(member); unit != nullptr) {
                if (unit->direction != group.direction) {
                    unit->direction = group.direction;
                    stand(*unit);
                }
                unit->task = NoTask{};
            }
        }
        group.order = GroupOrder::None;
    }

}
