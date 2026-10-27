#include <kr/core/isqrt.hpp>
#include <kr/core/random.hpp>
#include <kr/sim/rng_domain.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <variant>

namespace kr::sim {

    namespace {

        using core::Fixed;

        // The new projectile's one stream (ADR-0011 pkt 2), keyed by the slot it will take and never the
        // shooter's, so a shot draws from no unit's stream. Its first draw is always the speed (P §3).
        core::RandomStream projectileRandom(std::uint64_t seed, std::uint32_t slot,
                                            std::uint32_t tick) noexcept {
            return core::RandomStream(
                core::RngKey{.seed = seed,
                             .domain = static_cast<std::uint16_t>(RngDomain::Projectile),
                             .salt = 0,
                             .subject = slot,
                             .nonce = tick});
        }

        // Data fields x10000 (combat.json projectiles) as Fixed.
        Fixed fromData1e4(std::int32_t value) noexcept {
            return Fixed::fromRatio(value, 10000);
        }

        // |(x, y)|, floor, exact for every pair of Fixed components (uint64 holds both squares).
        Fixed length(Fixed x, Fixed y) noexcept {
            const auto square = [](Fixed value) {
                const auto magnitude = static_cast<std::uint64_t>(std::abs(std::int64_t{value.raw()}));
                return magnitude * magnitude;
            };
            return Fixed::fromRaw(static_cast<std::int32_t>(core::isqrt(square(x) + square(y))));
        }

        // value * (d' - min) / (max - min): the part of `value` the clamped distance d' earns; 0 when the
        // range is a single distance.
        Fixed rangeShare(Fixed clamped, Fixed minRange, Fixed maxRange, Fixed value) noexcept {
            return maxRange > minRange ? mulDiv(clamped - minRange, value, maxRange - minRange) : Fixed{};
        }

        // V (combat.md E8): a target stepping along a walk moves one tile per stepTotal ticks; the diagonal
        // components times predictDiagonal100 / 100 (ADR-0011 pkt 16, #21). Zero for any other target.
        PositionF movement(const Unit& unit, std::int32_t predictDiagonal100) noexcept {
            if (!std::holds_alternative<WalkAction>(unit.action) || !unit.isStepping() ||
                unit.stepTotal == 0) {
                return {};
            }
            const TilePos to = neighbour({0, 0}, unit.direction);
            const std::int32_t scale = isDiagonal(unit.direction) ? predictDiagonal100 : 100;
            const std::int32_t ticks = std::int32_t{unit.stepTotal} * 100;
            return {Fixed::fromRatio(to.x * scale, ticks), Fixed::fromRatio(to.y * scale, ticks)};
        }

        // The flight time t of A t^2 + 2 B' t + C = 0 (P §4): the smaller root when both are positive, 0
        // when both are negative or there is none, else the larger. Remake's B = 2 B' and D = 4 (B'^2 - A C)
        // cancel out of the roots, so the discriminant is B'^2 - A C, in int64 Q32.32: with |P| < 181 tiles
        // every product stays far below 2^62.
        Fixed interceptTime(PositionF p, PositionF v, Fixed speed) noexcept {
            const Fixed a = v.x * v.x + v.y * v.y - speed * speed;
            const Fixed b = p.x * v.x + p.y * v.y;
            const Fixed c = p.x * p.x + p.y * p.y;
            const std::int64_t discriminant =
                std::int64_t{b.raw()} * b.raw() - std::int64_t{a.raw()} * c.raw();
            if (a == Fixed{} || discriminant < 0) {
                return {};
            }
            const Fixed root = Fixed::fromRaw(
                static_cast<std::int32_t>(core::isqrt(static_cast<std::uint64_t>(discriminant))));
            const Fixed first = (-b + root) / a;
            const Fixed second = (-b - root) / a;
            if (first > Fixed{} && second > Fixed{}) {
                return core::min(first, second);
            }
            if (first < Fixed{} && second < Fixed{}) {
                return {};
            }
            return core::max(first, second);
        }

        // p clamped to [0, width - 0.01] x [0, height - 0.01] (P §5): its tile is in the map, so the four
        // vertices around it are too.
        PositionF clampToMap(const Terrain& terrain, PositionF p) noexcept {
            const Fixed margin = Fixed::fromRatio(1, 100);
            return {std::clamp(p.x, Fixed{}, Fixed::fromInt(terrain.width()) - margin),
                    std::clamp(p.y, Fixed{}, Fixed::fromInt(terrain.height()) - margin)};
        }

        // The terrain height at a point in the map, bilinear between the vertices of its tile (P §5).
        Fixed heightAt(const Terrain& terrain, PositionF p) noexcept {
            const std::int32_t x = p.x.toInt();
            const std::int32_t y = p.y.toInt();
            const Fixed fx = p.x - p.x.floor();
            const Fixed fy = p.y - p.y.floor();
            const auto vertex = [&terrain](std::int32_t vx, std::int32_t vy) {
                return Fixed::fromInt(terrain.heightAt(vx, vy));
            };
            const auto lerp = [](Fixed a, Fixed b, Fixed t) { return a + (b - a) * t; };
            return lerp(lerp(vertex(x, y), vertex(x + 1, y), fx),
                        lerp(vertex(x, y + 1), vertex(x + 1, y + 1), fx), fy);
        }

        // P §5 hY: a point on screen, in tiles, with the terrain height taken off y.
        PositionF screenPoint(const Terrain& terrain, PositionF p, std::int32_t heightScale1e4) noexcept {
            const Fixed lift =
                mulDiv(heightAt(terrain, p), Fixed::fromInt(heightScale1e4), Fixed::fromInt(10000));
            return {p.x, p.y - lift};
        }

        // The flight fields (ADR-0011 pkt 8, P §5): the screen points, their distance L and
        // flightTicks = max(ceil(L / s), 1). The start is offset by the shooter's direction (index 0 is
        // the Remake's dirNA, which a unit never faces); the end point is clamped for the screen only, so
        // the landing point stays as aimed.
        void startFlight(Projectile& shot, Direction direction, const Terrain& terrain,
                         const data::ProjectileRules& rules) noexcept {
            const data::ProjectileStartOffset& offset =
                rules.types[static_cast<std::size_t>(shot.type)]
                    .startOffset[static_cast<std::size_t>(direction) + 1];
            const PositionF start =
                screenPoint(terrain, clampToMap(terrain, shot.from), rules.heightScale1e4);
            const PositionF end =
                screenPoint(terrain, clampToMap(terrain, shot.target), rules.heightScale1e4);
            shot.screenStart = {start.x + fromData1e4(offset.x1e4), start.y + fromData1e4(offset.y1e4)};
            shot.screenEnd = {end.x + Fixed::fromRatio(1, 2), end.y + Fixed::fromRatio(1, 2)};
            shot.length =
                length(shot.screenEnd.x - shot.screenStart.x, shot.screenEnd.y - shot.screenStart.y);
            const std::int64_t speed = std::max(shot.speed.raw(), 1);
            const std::int64_t ticks = (std::int64_t{shot.length.raw()} + speed - 1) / speed;
            shot.flightTicks = static_cast<std::uint16_t>(std::clamp<std::int64_t>(ticks, 1, UINT16_MAX));
        }

    }

    EntityId<Projectile> World::fireProjectile(EntityId<Unit> shooterId, EntityId<Unit> targetId,
                                               data::ProjectileKind type) {
        const Unit* shooter = m_units.get(shooterId);
        const Unit* target = m_units.get(targetId);
        // An animal never shoots; its hand would not load (Projectile::visit).
        if (shooter == nullptr || target == nullptr || shooter->owner >= kMaxPlayers ||
            m_projectiles.capacityLeft() == 0) {
            return {};
        }
        const data::ProjectileRules& rules = m_unitDefinitions.combat.projectiles;
        const data::ProjectileTypeRules& kind = rules.types[static_cast<std::size_t>(type)];
        const Fixed minRange = Fixed::fromRatio(m_unitDefinitions.combat.ranged.minRange100, 100);
        const Fixed maxRange = Fixed::fromRatio(m_unitDefinitions.combat.ranged.maxRange100, 100);
        core::RandomStream random = projectileRandom(m_seed, m_projectiles.nextSlot(), m_tick);

        const PositionF from = positionF(*shooter);
        const PositionF at = positionF(*target);
        const PositionF p{at.x - from.x, at.y - from.y};
        assert(length(p.x, p.y) < Fixed::fromInt(181) && "fireProjectile: C = P.P overflows Q16.16");
        const PositionF v = movement(*target, rules.predictDiagonal100);
        const Fixed speed = fromData1e4(kind.speed1e4) + random.signedFixed(fromData1e4(kind.speedJitter1e4));
        const Fixed time = interceptTime(p, v, speed);
        if (time == Fixed{}) {
            return {};
        }

        const Fixed jitter =
            fromData1e4(kind.jitter1e4) +
            mulDiv(length(v.x, v.y), Fixed::fromInt(kind.predictJitter100), Fixed::fromInt(100));
        PositionF aim{p.x + v.x * time, p.y + v.y * time};
        aim.x += random.signedFixed(jitter);
        aim.y += random.signedFixed(jitter);
        Fixed distance = length(aim.x, aim.y);
        const Fixed clamped = std::clamp(distance, minRange, maxRange);
        if (distance == Fixed{}) {
            // The point is the shooter itself: the clamped distance along the way it faces (combat.md E8).
            const TilePos facing = neighbour({0, 0}, shooter->direction);
            aim = {Fixed::fromInt(facing.x), Fixed::fromInt(facing.y)};
            distance = length(aim.x, aim.y);
        }
        PositionF landing{from.x + mulDiv(aim.x, clamped, distance),
                          from.y + mulDiv(aim.y, clamped, distance)};
        // Drawn before the ally check and from the clamped distance, whatever that check decides (pkt 7).
        const Fixed arc =
            rangeShare(clamped, minRange, maxRange,
                       fromData1e4(kind.arcBase1e4) + random.signedFixed(fromData1e4(kind.arcRandom1e4)));

        const TilePos tile{landing.x.roundToInt(), landing.y.roundToInt()};
        if (m_terrain.containsTile(tile.x, tile.y)) {
            const Unit* holder = m_units.get(unitAt(tile));
            if (holder != nullptr && alliance(shooter->owner, holder->owner) == Alliance::Ally) {
                landing = at;
            }
        }
        Projectile shot{.type = type,
                        .shooter = shooterId,
                        .shooterHand = shooter->owner,
                        .from = from,
                        .target = landing,
                        .speed = speed,
                        .fireTick = m_tick,
                        .arc = arc};
        startFlight(shot, shooter->direction, m_terrain, rules);
        return m_projectiles.create(shot);
    }

    EntityId<Projectile> World::fireProjectile(EntityId<Unit> shooterId, EntityId<House> targetId,
                                               data::ProjectileKind type) {
        const Unit* shooter = m_units.get(shooterId);
        const House* house = m_houses.get(targetId);
        if (shooter == nullptr || house == nullptr || shooter->owner >= kMaxPlayers ||
            m_projectiles.capacityLeft() == 0) {
            return {};
        }
        const data::ProjectileTypeRules& kind =
            m_unitDefinitions.combat.projectiles.types[static_cast<std::size_t>(type)];
        const Fixed minRange = Fixed::fromRatio(m_unitDefinitions.combat.ranged.minRange100, 100);
        const Fixed maxRange = Fixed::fromRatio(m_unitDefinitions.combat.ranged.maxRange100, 100);
        core::RandomStream random = projectileRandom(m_seed, m_projectiles.nextSlot(), m_tick);

        const Fixed speed = fromData1e4(kind.speed1e4) + random.signedFixed(fromData1e4(kind.speedJitter1e4));
        // P §7: a random tile of the plan, row by row, then column; a loaded house has a known type.
        const data::HousePlan& plan = m_houseTypes.types[house->type].plan;
        std::int32_t cells = 0;
        for (const auto& row : plan) {
            cells +=
                static_cast<std::int32_t>(std::count_if(row.begin(), row.end(), [](data::HousePlanTile tile) {
                    return tile != data::HousePlanTile::None;
                }));
        }
        std::int32_t pick = random.below(std::max(cells, 1));
        TilePos cell{house->x, house->y};
        for (std::size_t row = 0; row < data::kHousePlanSize; ++row) {
            for (std::size_t column = 0; column < data::kHousePlanSize; ++column) {
                if (plan[row][column] != data::HousePlanTile::None && pick-- == 0) {
                    cell = {house->x + static_cast<std::int32_t>(column) -
                                static_cast<std::int32_t>(data::kHousePlanPositionColumn),
                            house->y + static_cast<std::int32_t>(row) -
                                static_cast<std::int32_t>(data::kHousePlanPositionRow)};
                }
            }
        }

        const Fixed jitter = fromData1e4(kind.houseJitter1e4);
        PositionF landing{Fixed::fromInt(cell.x), Fixed::fromInt(cell.y)};
        landing.x += random.signedFixed(jitter);
        landing.y += random.signedFixed(jitter);
        const PositionF from = positionF(*shooter);
        // The distance is clamped for the arc only; the point keeps it (P §7).
        const Fixed clamped = std::clamp(length(landing.x - from.x, landing.y - from.y), minRange, maxRange);
        const Fixed arc = core::max(rangeShare(clamped, minRange, maxRange, fromData1e4(kind.arcBase1e4)) +
                                        random.signedFixed(fromData1e4(kind.arcRandom1e4)),
                                    Fixed{});
        Projectile shot{.type = type,
                        .shooter = shooterId,
                        .shooterHand = shooter->owner,
                        .from = from,
                        .target = landing,
                        .speed = speed,
                        .fireTick = m_tick,
                        .arc = arc};
        startFlight(shot, shooter->direction, m_terrain, m_unitDefinitions.combat.projectiles);
        return m_projectiles.create(shot);
    }

    // Phase 7 (ADR-0011 pkt 2, 8), by increasing slot: a shot lands in tick fireTick + flightTicks - 1, as
    // its first flight step is the tick it was fired in. The landing has no effect yet; the sweep frees the
    // slot. `<=`, not `==`: a shot fired outside tick() lands in the next tick rather than never.
    void World::updateProjectiles() {
        m_projectiles.forEachAlive([this](EntityId<Projectile> id, const Projectile& projectile) {
            if (std::uint64_t{projectile.fireTick} + projectile.flightTicks <= std::uint64_t{m_tick} + 1) {
                m_projectiles.kill(id);
            }
        });
    }

}
