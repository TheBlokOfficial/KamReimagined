#include <kr/sim/combat_detect.hpp>
#include <kr/sim/combat_policy.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <variant>
#include <vector>

namespace kr::sim {

    namespace {

        using core::Fixed;

        // A slot already killed in the pool still reads as a unit until the sweep, so check it too.
        bool goneOrDying(const World& world, EntityId<Unit> id, const Unit& unit) noexcept {
            return !world.units().isAlive(id) || isDeadOrDying(unit);
        }

        // Squared distance in raw Fixed units squared (Q32.32), exact: |dx|, |dy| < 2^26 on any map.
        std::int64_t distanceSquared(Fixed dx, Fixed dy) noexcept {
            return std::int64_t{dx.raw()} * dx.raw() + std::int64_t{dy.raw()} * dy.raw();
        }

        // (r100 / 100)^2 in Q32.32 times 10000, exact: r100 <= 2000 (combat.json) keeps it below 2^55.
        std::int64_t scaledRangeSquared(std::int32_t range100) noexcept {
            return (std::int64_t{range100} * range100) << (2 * Fixed::kFractionBits);
        }

        // d <= r: the squared distance is an integer in Q32.32, so comparing it with floor(r^2) is exact.
        bool withinRange(std::int64_t squared, std::int32_t range100) noexcept {
            return squared <= scaledRangeSquared(range100) / 10000;
        }

        // d >= r, compared with ceil(r^2) for the same reason.
        bool atLeastRange(std::int64_t squared, std::int32_t range100) noexcept {
            return squared >= (scaledRangeSquared(range100) + 9999) / 10000;
        }

        // Round(r100 / 100) with ties to even, like Delphi's Round. Precondition: r100 >= 0.
        std::int32_t roundRange(std::int32_t range100) noexcept {
            const std::int32_t whole = range100 / 100;
            const std::int32_t rest = range100 % 100;
            return rest > 50 || (rest == 50 && (whole & 1) != 0) ? whole + 1 : whole;
        }

        // The archer's sector by its facing, towards (dx, dy) from its tile: the straight directions include
        // the axes between them and the diagonals (E: |dy| <= dx), the diagonals are open quadrants.
        bool inSector(Direction facing, std::int32_t dx, std::int32_t dy) noexcept {
            switch (facing) {
            case Direction::N:
                return std::abs(dx) <= -dy;
            case Direction::NE:
                return dx > 0 && dy < 0;
            case Direction::E:
                return std::abs(dy) <= dx;
            case Direction::SE:
                return dx > 0 && dy > 0;
            case Direction::S:
                return std::abs(dx) <= dy;
            case Direction::SW:
                return dx < 0 && dy > 0;
            case Direction::W:
                return std::abs(dy) <= -dx;
            case Direction::NW:
                return dx < 0 && dy < 0;
            }
            return false;
        }

        bool isDiagonalNeighbour(TilePos a, TilePos b) noexcept {
            return areNeighbours(a, b) && a.x != b.x && a.y != b.y;
        }

    }

    PositionF positionF(const Unit& unit) noexcept {
        const auto axis = [&unit](std::int32_t from, std::int32_t to) {
            const Fixed start = Fixed::fromInt(from);
            if (unit.stepTotal == 0) {
                return start;
            }
            return start + Fixed::fromRatio((to - from) * std::int32_t{unit.step}, unit.stepTotal);
        };
        return {axis(unit.tile.x, unit.next.x), axis(unit.tile.y, unit.next.y)};
    }

    namespace {

        // The scan of findEnemy for a living seeker. A `stormRange100` above 0 is a melee seeker's range in
        // every direction (findStormEnemy).
        std::optional<EntityId<Unit>> scanForEnemy(const World& world, EntityId<Unit> seekerId,
                                                   const Unit* seeker, core::RandomStream& rng,
                                                   std::int32_t stormRange100) {
            const auto* order = std::get_if<MemberOrderTask>(&seeker->task);
            const bool ranged = stormRange100 == 0 && isRangedUnit(world, *seeker);
            const data::MeleeRules& melee = world.unitDefinitions().combat.melee;
            const data::RangedRules& shot = world.unitDefinitions().combat.ranged;
            const std::int32_t reach100 = ranged ? std::int32_t{shot.maxRange100}
                                          : stormRange100 > 0
                                              ? stormRange100
                                              : std::max(melee.searchRange100, melee.diagonalSearchRange100);
            const std::int32_t reach = roundRange(reach100 + 100);
            // The seeker stands on a node when it looks for a fight, so tile == next.
            const TilePos from = seeker->tile;
            const PassabilityCache& map = world.passability();
            const std::int32_t x0 = std::max(from.x - reach, 0);
            const std::int32_t x1 = std::min(from.x + reach, map.width() - 1);
            const std::int32_t y0 = std::max(from.y - reach, 0);
            const std::int32_t y1 = std::min(from.y + reach, map.height() - 1);

            std::vector<EntityId<Unit>> warriors;
            std::vector<EntityId<Unit>> civilians;
            const auto& types = world.unitDefinitions().types.types;
            for (std::int32_t y = y0; y <= y1; ++y) {
                for (std::int32_t x = x0; x <= x1; ++x) {
                    const EntityId<Unit> id = world.unitAt({x, y});
                    const Unit* target = id.empty() || id == seekerId ? nullptr : world.units().get(id);
                    if (target == nullptr || !isEnemy(world, seeker->owner, target->owner) ||
                        goneOrDying(world, id, *target) || !isVisible(*target) ||
                        !fullyRevealed(world, seeker->owner, target->next)) {
                        continue;
                    }
                    bool inRange = false;
                    if (ranged) {
                        const std::int32_t dx = target->next.x - from.x;
                        const std::int32_t dy = target->next.y - from.y;
                        const std::int64_t squared = distanceSquared(Fixed::fromInt(dx), Fixed::fromInt(dy));
                        inRange = atLeastRange(squared, shot.minRange100) &&
                                  withinRange(squared, shot.maxRange100) &&
                                  inSector(seeker->direction, dx, dy);
                    } else {
                        const PositionF position = positionF(*target);
                        const std::int64_t squared = distanceSquared(position.x - Fixed::fromInt(from.x),
                                                                     position.y - Fixed::fromInt(from.y));
                        const std::int32_t range100 = stormRange100 > 0 ? stormRange100
                                                      : isDiagonalNeighbour(from, target->next)
                                                          ? melee.diagonalSearchRange100
                                                          : melee.searchRange100;
                        inRange = atLeastRange(squared, melee.minRange100) && withinRange(squared, range100);
                    }
                    if (!inRange || !canFightDiagonal(world, from, *target)) {
                        continue;
                    }
                    const auto index = static_cast<std::size_t>(target->type);
                    const bool warrior = index < types.size() && types[index].kind == data::UnitKind::Warrior;
                    (warrior ? warriors : civilians).push_back(id);
                }
            }

            // Only a warrior stops a stay of a house attack (combat.md E14); a civilian met on the march
            // does.
            const bool attackingHouse = order != nullptr && order->current == MemberOrder::AttackHouse &&
                                        std::holds_alternative<StayAction>(seeker->action);
            const std::vector<EntityId<Unit>>& pool =
                warriors.empty() && !attackingHouse ? civilians : warriors;
            if (pool.empty()) {
                return std::nullopt;
            }
            return pool[static_cast<std::size_t>(rng.below(static_cast<std::int32_t>(pool.size())))];
        }

    }

    std::optional<EntityId<Unit>> findEnemy(const World& world, EntityId<Unit> seekerId,
                                            core::RandomStream& rng) {
        static_assert(kRandomTargets, "findEnemy has no nearest-target branch (S8)");
        const Unit* seeker = world.units().get(seekerId);
        const auto* order = seeker == nullptr ? nullptr : std::get_if<MemberOrderTask>(&seeker->task);
        if (seeker == nullptr || goneOrDying(world, seekerId, *seeker) ||
            !canInterruptAction(world, *seeker, order != nullptr && order->forced)) {
            return std::nullopt;
        }
        // A walking archer does not shoot (ADR-0011 pkt 4); the attack on a house comes with its task.
        if (isRangedUnit(world, *seeker) &&
            (seeker->isBusy() || std::holds_alternative<WalkAction>(seeker->action))) {
            return std::nullopt;
        }
        return scanForEnemy(world, seekerId, seeker, rng, 0);
    }

    std::optional<EntityId<Unit>> findStormEnemy(const World& world, EntityId<Unit> seekerId,
                                                 core::RandomStream& rng) {
        const Unit* seeker = world.units().get(seekerId);
        const std::int32_t range100 = world.unitDefinitions().combat.melee.stormSearchRange100;
        if (seeker == nullptr || goneOrDying(world, seekerId, *seeker) || range100 == 0) {
            return std::nullopt;
        }
        return scanForEnemy(world, seekerId, seeker, rng, range100);
    }

    bool withinRangedRange(const World& world, const Unit& unit, TilePos tile) noexcept {
        const data::RangedRules& shot = world.unitDefinitions().combat.ranged;
        const std::int64_t squared =
            distanceSquared(Fixed::fromInt(tile.x - unit.next.x), Fixed::fromInt(tile.y - unit.next.y));
        return atLeastRange(squared, shot.minRange100) && withinRange(squared, shot.maxRange100);
    }

    bool enemyCheckDue(std::uint32_t tick, EntityId<Unit> id, std::uint32_t every) noexcept {
        return every != 0 && (tick + id.slot) % every == 0;
    }

}
