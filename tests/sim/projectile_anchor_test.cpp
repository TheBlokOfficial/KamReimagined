// Anchor tests for projectile aiming, flight and landing (ADR-0011 pkt 7-8, combat.md E8-E9, C33-C43). Shots
// are fired through World::fireProjectile; the ranged FightAction does not exist yet.
#include <kr/core/fixed.hpp>
#include <kr/data/combat_rules.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/combat_detect.hpp>
#include <kr/sim/projectile.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <variant>
#include <vector>

using kr::core::Fixed;
using kr::data::ProjectileKind;
using kr::sim::Direction;
using kr::sim::EntityId;
using kr::sim::PositionF;
using kr::sim::Projectile;
using kr::sim::Terrain;
using kr::sim::TilePos;
using kr::sim::Unit;
using kr::sim::UnitType;
using kr::sim::World;

namespace {

    // Types: 0 bowman (attack 60), 1 crossbowman (120), 2 rogue (60), 3 militia (defence 1), 4 axe fighter
    // (2), 5 sword fighter (3), 6 knight (3), 7 deer. The shield (arrow 1, bolt 0.5, rock 1) covers 4..6.
    constexpr std::array<int, 8> kAttack{60, 120, 60, 0, 0, 0, 0, 0};
    constexpr std::array<int, 8> kDefence{0, 0, 0, 1, 2, 3, 3, 0};
    constexpr int kMilitia = 3;
    constexpr int kHitPoints = 30000;

    // Options of the rules. `exact` removes every random scatter, so the landing point is the aim's centre.
    struct Setup {
        bool exact = false;
        bool friendlyFire = false;
        std::uint16_t jitter1e4 = 0; // 0 keeps the shipped value of each kind
        std::uint16_t speed1e4 = 0;  // 0 keeps the shipped value of each kind
        std::uint16_t predictDiagonal100 = 100;
        std::uint16_t stepTicks = 10; // of a militia, straight and diagonal
    };

    kr::sim::UnitDefinitions definitions(const Setup& setup) {
        kr::sim::UnitDefinitions defs;
        defs.combat.ranged.minRange100 = 400;
        defs.combat.ranged.maxRange100 = 1099;
        defs.combat.ranged.types = {{.unitType = 0, .projectile = ProjectileKind::Arrow},
                                    {.unitType = 1, .projectile = ProjectileKind::Bolt},
                                    {.unitType = 2, .projectile = ProjectileKind::SlingRock}};
        auto& rules = defs.combat.projectiles;
        rules.friendlyFire = setup.friendlyFire;
        rules.predictDiagonal100 = setup.predictDiagonal100;
        rules.maxHitRadius100 = 100;
        rules.heightScale1e4 = 300;
        rules.shield.unitTypes = {4, 5, 6};
        rules.shield.factor1e4 = {10000, 5000, 10000};
        const std::array<kr::data::ProjectileTypeRules, 3> shipped{{
            {.speed1e4 = 7500,
             .speedJitter1e4 = 500,
             .arcBase1e4 = 16000,
             .arcRandom1e4 = 5000,
             .jitter1e4 = 2600,
             .houseJitter1e4 = 6000,
             .predictJitter100 = 200},
            {.speed1e4 = 7500,
             .speedJitter1e4 = 500,
             .arcBase1e4 = 14000,
             .arcRandom1e4 = 4000,
             .jitter1e4 = 2900,
             .houseJitter1e4 = 6000,
             .predictJitter100 = 200},
            {.speed1e4 = 6000,
             .speedJitter1e4 = 500,
             .arcBase1e4 = 25000,
             .arcRandom1e4 = 10000,
             .jitter1e4 = 2600,
             .houseJitter1e4 = 6000,
             .predictJitter100 = 200},
        }};
        for (std::size_t kind = 0; kind < shipped.size(); ++kind) {
            auto type = shipped[kind];
            type.startOffset.fill({7000, 3000}); // the shipped arrow offset for a shooter facing E
            if (setup.exact) {
                type.jitter1e4 = type.speedJitter1e4 = type.predictJitter100 = 0;
            }
            type.jitter1e4 = setup.jitter1e4 != 0 ? setup.jitter1e4 : type.jitter1e4;
            type.speed1e4 = setup.speed1e4 != 0 ? setup.speed1e4 : type.speed1e4;
            rules.types[kind] = type;
        }
        for (int id = 0; id < 8; ++id) {
            kr::data::UnitTypeDefinition type;
            type.id = static_cast<std::uint8_t>(id);
            type.key = "type" + std::to_string(id);
            type.kind = id == 7 ? kr::data::UnitKind::Animal : kr::data::UnitKind::Warrior;
            if (id != 7) {
                type.groupType = id < 3 ? kr::data::UnitGroupType::Ranged : kr::data::UnitGroupType::Melee;
            }
            defs.types.types.push_back(type);
            kr::data::UnitStats stats;
            stats.hitPoints = kHitPoints;
            stats.attack = static_cast<std::int16_t>(kAttack[id]);
            stats.defence = static_cast<std::int16_t>(kDefence[id]);
            defs.stats.push_back(stats);
        }
        defs.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        defs.stepTicks.resize(8);
        defs.stepTicks[kMilitia] = {.straight = setup.stepTicks, .diagonal = setup.stepTicks};
        defs.combatTraits.resize(8);
        defs.combatTraits[kMilitia].dieCount.fill(200); // a corpse that outlasts every test
        return defs;
    }

    kr::data::HouseTypeTable houseTypes() {
        kr::data::HouseTypeTable table;
        kr::data::HousePlan plan{};
        for (std::size_t row = 1; row < kr::data::kHousePlanSize; ++row) {
            for (std::size_t column = 0; column < 3; ++column) {
                plan[row][column] = kr::data::HousePlanTile::House;
            }
        }
        table.types.push_back({.id = 0, .key = "storehouse", .scriptId = 0, .plan = plan});
        return table;
    }

    World makeWorld(const Setup& setup = {}) {
        return World(Terrain(32, 32), 7, houseTypes(), definitions(setup));
    }

    EntityId<Unit> place(World& world, std::uint8_t owner, int type, TilePos tile,
                         Direction direction = Direction::E) {
        const EntityId<Unit> id =
            world.insertUnit(UnitType{static_cast<std::uint8_t>(type)}, owner, tile, direction, 100);
        REQUIRE_FALSE(id.empty());
        return id;
    }

    double toDouble(Fixed value) {
        return value.raw() / 65536.0;
    }

    // Round half to even of a Fixed, from its raw bits (E8 "roundHalfEven").
    int roundedTile(Fixed value) {
        const std::int64_t floor = std::int64_t{value.raw()} >> 16;
        const std::int64_t fraction = value.raw() & 0xFFFF;
        if (fraction != 0x8000) {
            return static_cast<int>(fraction > 0x8000 ? floor + 1 : floor);
        }
        return static_cast<int>(floor % 2 == 0 ? floor : floor + 1);
    }

    // Fires `count` shots in one fresh tick and returns copies of the ones that exist.
    std::vector<Projectile> volley(World& world, EntityId<Unit> shooter, EntityId<Unit> target,
                                   ProjectileKind kind, int count) {
        world.tick();
        std::vector<Projectile> shots;
        for (int i = 0; i < count; ++i) {
            const Projectile* shot = world.projectiles().get(world.fireProjectile(shooter, target, kind));
            if (shot != nullptr) {
                shots.push_back(*shot);
            }
        }
        return shots;
    }

    void landAll(World& world) {
        for (int tick = 0; tick < 100 && world.projectiles().size() > 0; ++tick) {
            world.tick();
        }
        REQUIRE(world.projectiles().size() == 0);
    }

    // Hit points a target at `tile` loses to `shots` shots from a shooter of `shooterType` at (5, 10).
    int hitPointsLost(const Setup& setup, int shooterType, ProjectileKind kind, int victimType,
                      std::uint8_t victimOwner, TilePos tile, int shots) {
        World world = makeWorld(setup);
        const EntityId<Unit> shooter = place(world, 0, shooterType, {5, 10});
        const EntityId<Unit> victim = place(world, victimOwner, victimType, tile);
        for (int done = 0; done < shots; done += 1000) {
            volley(world, shooter, victim, kind, std::min(1000, shots - done));
        }
        landAll(world);
        return kHitPoints - world.units().get(victim)->hitPoints;
    }

    // The A t^2 + 2 B t + C = 0 interception of P Â§4 in doubles, the smaller positive root.
    std::array<double, 2> expectedOffset(std::array<double, 2> p, std::array<double, 2> v, double speed) {
        const double a = v[0] * v[0] + v[1] * v[1] - speed * speed;
        const double b = p[0] * v[0] + p[1] * v[1];
        const double c = p[0] * p[0] + p[1] * p[1];
        const double root = std::sqrt(b * b - a * c);
        const double t1 = (-b + root) / a;
        const double t2 = (-b - root) / a;
        const double t = std::min(t1 > 0 ? t1 : 1e9, t2 > 0 ? t2 : 1e9);
        return {p[0] + v[0] * t, p[1] + v[1] * t};
    }

    // A walker (militia of owner 1) mid-step east, south or south-east of (15, 10), shot at from (5, 10).
    struct Walker {
        World world;
        EntityId<Unit> shooter;
        EntityId<Unit> target;
    };

    Walker walker(const Setup& setup, Direction direction) {
        Walker walker{makeWorld(setup), {}, {}};
        result.shooter = place(result.world, 0, 0, {5, 10});
        result.target = place(result.world, 1, kMilitia, {15, 10});
        const std::array<Direction, 4> route{direction, direction, direction, direction};
        REQUIRE(result.world.walkUnit(result.target, route));
        result.world.tick();
        const Unit* unit = result.world.units().get(result.target);
        REQUIRE(std::holds_alternative<kr::sim::WalkAction>(unit->action));
        REQUIRE(unit->stepTotal == setup.stepTicks);
        return result;
    }

}

// C33: a standing target 10 tiles east, 10 000 shots, uniform within the jitter square; Bolt jitter is wider.
TEST_CASE("Shots at a standing target scatter uniformly within the jitter square",
          "[sim][projectile][slow]") {
    for (const auto& [kind, shooterType, jitter] :
         {std::tuple{ProjectileKind::Arrow, 0, 0.26}, std::tuple{ProjectileKind::Bolt, 1, 0.29}}) {
        World world = makeWorld();
        const EntityId<Unit> shooter = place(world, 0, shooterType, {5, 10});
        const EntityId<Unit> target = place(world, 1, kMilitia, {15, 10});
        double sumX = 0;
        double sumY = 0;
        double widest = 0;
        int count = 0;
        for (int batch = 0; batch < 5; ++batch) {
            for (const Projectile& shot : volley(world, shooter, target, kind, 2000)) {
                const double dx = toDouble(shot.target.x) - 15;
                const double dy = toDouble(shot.target.y) - 10;
                CHECK(std::abs(dx) <= jitter + 1e-3);
                CHECK(std::abs(dy) <= jitter + 1e-3);
                sumX += dx;
                sumY += dy;
                widest = std::max({widest, std::abs(dx), std::abs(dy)});
                ++count;
            }
        }
        REQUIRE(count == 10000);
        CHECK(std::abs(sumX / count) < 0.01);
        CHECK(std::abs(sumY / count) < 0.01);
        CHECK(widest > jitter - 0.01); // the whole square is used
    }
}

// C34 (ADR-0011 pkt 18: 10.99 from the shooter, no "on the line" condition), C36b: a target beyond the range
// is shot at 10.99; a target on the map edge, where the jitter leaves the map, still gets a shot.
TEST_CASE("A shot at a far target lands at the maximum range, also at the map edge", "[sim][projectile]") {
    World world = makeWorld();
    const EntityId<Unit> shooter = place(world, 0, 0, {5, 10});
    const EntityId<Unit> far = place(world, 1, kMilitia, {20, 10});
    for (const Projectile& shot : volley(world, shooter, far, ProjectileKind::Arrow, 200)) {
        const double dx = toDouble(shot.target.x) - 5;
        const double dy = toDouble(shot.target.y) - 10;
        CHECK(std::abs(std::hypot(dx, dy) - 10.99) < 1e-3);
    }

    const EntityId<Unit> edgeShooter = place(world, 0, 0, {10, 0}, Direction::W);
    const EntityId<Unit> edge = place(world, 1, kMilitia, {0, 0});
    const auto shots = volley(world, edgeShooter, edge, ProjectileKind::Arrow, 200);
    REQUIRE(shots.size() == 200);
    for (const Projectile& shot : shots) {
        CHECK(shot.flightTicks >= 1);
    }
}

// C35: a target walking across the line of fire (step of 10 ticks): the spread grows to 0.26 + |V| * 2 = 0.46
// and the centre moves by V * t, with the interception of P Â§4.
TEST_CASE("Shots at a target walking across the line lead it and scatter wider", "[sim][projectile]") {
    Walker w = walker({}, Direction::S);
    const PositionF at = kr::sim::positionF(*w.world.units().get(w.target));
    const std::array<double, 2> p{toDouble(at.x) - 5, toDouble(at.y) - 10};
    double widest = 0;
    double sumX = 0;
    double sumY = 0;
    double centreShift = 0;
    const auto shots = volley(w.world, w.shooter, w.target, ProjectileKind::Arrow, 3000);
    REQUIRE(shots.size() == 3000);
    for (const Projectile& shot : shots) {
        const auto centre = expectedOffset(p, {0, 0.1}, toDouble(shot.speed));
        const double dx = toDouble(shot.target.x) - 5 - centre[0];
        const double dy = toDouble(shot.target.y) - 10 - centre[1];
        CHECK(std::abs(dx) <= 0.46 + 2e-3);
        CHECK(std::abs(dy) <= 0.46 + 2e-3);
        widest = std::max({widest, std::abs(dx), std::abs(dy)});
        sumX += dx;
        sumY += dy;
        centreShift += centre[1] - p[1];
    }
    CHECK(widest > 0.40);
    CHECK(std::abs(sumX / 3000) < 0.03);
    CHECK(std::abs(sumY / 3000) < 0.03);
    CHECK(centreShift / 3000 > 1.2); // V * t, about 0.1 * 13 ticks
}

// ADR-0011 pkt 18 "wyprzedzenie celu idacego ukosnie (#21)": the diagonal components of V are scaled by
// predictDiagonal100 (the original's 70, ours 100).
TEST_CASE("The lead of a diagonally walking target follows predictDiagonal100", "[sim][projectile]") {
    for (const std::uint16_t scale : {std::uint16_t{100}, std::uint16_t{70}}) {
        Walker w = walker({.exact = true, .predictDiagonal100 = scale, .stepTicks = 14}, Direction::SE);
        const PositionF at = kr::sim::positionF(*w.world.units().get(w.target));
        const double step = scale / 100.0 / 14;
        const auto centre = expectedOffset({toDouble(at.x) - 5, toDouble(at.y) - 10}, {step, step}, 0.75);
        const auto shots = volley(w.world, w.shooter, w.target, ProjectileKind::Arrow, 1);
        REQUIRE(shots.size() == 1);
        INFO("predictDiagonal100 " << scale);
        CHECK(std::abs(toDouble(shots[0].target.x) - 5 - centre[0]) < 2e-3);
        CHECK(std::abs(toDouble(shots[0].target.y) - 10 - centre[1]) < 2e-3);
    }
}

// Q3 and P Â§4: no interception time means no projectile. A = 0 (a step of 1 tick at speed 1) and a target
// running away faster than the shot (both roots negative).
TEST_CASE("No projectile is fired when there is no interception", "[sim][projectile]") {
    for (const std::uint16_t speed : {std::uint16_t{10000}, std::uint16_t{5000}}) {
        Walker w = walker({.exact = true, .speed1e4 = speed, .stepTicks = 1}, Direction::E);
        w.world.tick();
        INFO("speed1e4 " << speed);
        CHECK(w.world.fireProjectile(w.shooter, w.target, ProjectileKind::Arrow).empty());
    }
}

// C36: a shot whose point would fall on a tile held by an ally of the shooter lands exactly on the target.
TEST_CASE("A shot aimed onto an ally's tile lands on the target instead", "[sim][projectile]") {
    World world = makeWorld({.jitter1e4 = 15000});
    const EntityId<Unit> shooter = place(world, 0, 0, {5, 10});
    const EntityId<Unit> target = place(world, 1, kMilitia, {15, 10});
    const std::array<TilePos, 4> allies{{{14, 10}, {16, 10}, {15, 9}, {15, 11}}};
    for (const TilePos tile : allies) {
        place(world, 0, kMilitia, tile);
    }
    int onTarget = 0;
    int scattered = 0;
    for (int batch = 0; batch < 3; ++batch) {
        for (const Projectile& shot : volley(world, shooter, target, ProjectileKind::Arrow, 1000)) {
            const TilePos tile{roundedTile(shot.target.x), roundedTile(shot.target.y)};
            CHECK(std::ranges::find(allies, tile) == allies.end());
            const bool exact = shot.target == PositionF{Fixed::fromInt(15), Fixed::fromInt(10)};
            onTarget += exact ? 1 : 0;
            scattered += exact ? 0 : 1;
        }
    }
    CHECK(onTarget > 100);
    CHECK(scattered > 100);
}

// C38: flat terrain, the shooter faces E, the shipped start offset; a shot flies about L / speed ticks.
TEST_CASE("Flight time on flat terrain follows the distance and the projectile speed", "[sim][projectile]") {
    struct Case {
        ProjectileKind kind;
        int tileX;
        std::uint32_t low;
        std::uint32_t high;
    };
    for (const Case& c : {Case{ProjectileKind::Arrow, 9, 5, 6}, Case{ProjectileKind::Arrow, 15, 13, 15},
                          Case{ProjectileKind::Arrow, 20, 14, 16}, // beyond the range: 10.99
                          Case{ProjectileKind::SlingRock, 15, 16, 18}}) {
        World world = makeWorld();
        const EntityId<Unit> shooter = place(world, 0, 0, {5, 10});
        const EntityId<Unit> target = place(world, 1, kMilitia, {c.tileX, 10});
        for (const Projectile& shot : volley(world, shooter, target, c.kind, 300)) {
            INFO("tile x " << c.tileX << " flightTicks " << shot.flightTicks);
            CHECK(shot.flightTicks >= c.low);
            CHECK(shot.flightTicks <= c.high);
        }
    }
}

// C39, C40, C41: the share of shots that wound is (1 - d) * (dmg + 1) / 101 with dmg from attack, defence
// and shield; a target further than the minimum range from the point gets a smaller share.
TEST_CASE("The hit rate follows damage, proximity and friendly fire", "[sim][projectile][slow]") {
    struct Case {
        int shooter;
        ProjectileKind kind;
        int victim;
        int damage;
    };
    constexpr int kShots = 10000;
    for (const Case& c :
         {Case{0, ProjectileKind::Arrow, kMilitia, 60}, Case{0, ProjectileKind::Arrow, 4, 20},
          Case{1, ProjectileKind::Bolt, 4, 48}, Case{1, ProjectileKind::Bolt, 5, 34},
          Case{1, ProjectileKind::Bolt, kMilitia, 120}, Case{2, ProjectileKind::SlingRock, 6, 15}}) {
        const int lost = hitPointsLost({.exact = true, .friendlyFire = true}, c.shooter, c.kind, c.victim, 1,
                                       {15, 10}, kShots);
        INFO("victim " << c.victim << " damage " << c.damage);
        const double expected = std::min(c.damage + 1, 101) / 101.0;
        CHECK(std::abs(lost / double{kShots} - expected) <= 0.02);
        if (c.damage >= 100) {
            CHECK(lost == kShots); // a sure hit
        }
    }
    // C40: the target stands 4 - sqrt(13) = 0.39 from the point (3 tiles east, 2 south, pushed out to 4).
    const double d = 4 - std::sqrt(13.0);
    const int near = hitPointsLost({.exact = true}, 0, ProjectileKind::Arrow, kMilitia, 1, {8, 12}, kShots);
    CHECK(std::abs(near / double{kShots} - (1 - d) * 61 / 101) <= 0.02);
    // C41: an own unit at the point is hurt with friendlyFire, not without it.
    const Setup friendly{.exact = true, .friendlyFire = true};
    CHECK(hitPointsLost(friendly, 0, ProjectileKind::Arrow, kMilitia, 0, {15, 10}, kShots) > 5000);
    CHECK(hitPointsLost({.exact = true}, 0, ProjectileKind::Arrow, kMilitia, 0, {15, 10}, kShots) == 0);
}

// C42, C43: with no unit near, each shot whose point rounds to a plan tile costs the house 1 point; animals
// and corpses near the point change nothing (#23); a living unit that takes or spares the shot shields the
// house.
TEST_CASE("A house takes the shots that no valid unit absorbs", "[sim][projectile]") {
    enum class Around { Nothing, AnimalsAndCorpses, LivingUnits };
    const auto housePoints = [](Around around) {
        World world = makeWorld();
        const EntityId<Unit> shooter = place(world, 0, 0, {5, 10});
        const EntityId<kr::sim::House> house = world.insertBuiltHouse(0, 1, 10, 20);
        REQUIRE_FALSE(house.empty());
        std::vector<EntityId<Unit>> corpses;
        for (int y = 17; y <= 21 && around != Around::Nothing; ++y) {
            for (int x = 7; x <= 11; ++x) {
                const bool even = (x + y) % 2 == 0;
                if (around == Around::AnimalsAndCorpses && even) {
                    place(world, kr::sim::kNatureOwner, 7, {x, y});
                } else {
                    const EntityId<Unit> unit = place(world, 1, kMilitia, {x, y});
                    if (around == Around::AnimalsAndCorpses) {
                        world.kill(unit, 0);
                    }
                }
            }
        }
        world.tick();
        world.tick();
        int expected = 0;
        for (int i = 0; i < 600; ++i) {
            const Projectile* shot =
                world.projectiles().get(world.fireProjectile(shooter, house, ProjectileKind::Arrow));
            REQUIRE(shot != nullptr);
            const int x = roundedTile(shot->target.x);
            const int y = roundedTile(shot->target.y);
            expected += x >= 8 && x <= 10 && y >= 18 && y <= 20 ? 1 : 0;
        }
        landAll(world);
        const kr::sim::House* hit = world.houses().get(house);
        REQUIRE(hit != nullptr);
        return std::pair{hit->damage, expected};
    };
    const auto [bare, expected] = housePoints(Around::Nothing);
    CHECK(bare == expected);
    CHECK(bare > 300);
    CHECK(housePoints(Around::AnimalsAndCorpses).first == bare);
    CHECK(housePoints(Around::LivingUnits).first == 0);
}
