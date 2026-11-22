#include "unit_condition.hpp"

#include <kr/core/fixed.hpp>
#include <kr/core/isqrt.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/data/combat_rules.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/projectile.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <utility>

using kr::core::Fixed;
using kr::core::ReadError;
using kr::sim::Direction;
using kr::sim::EntityId;
using kr::sim::Projectile;
using kr::sim::Terrain;
using kr::sim::TilePos;
using kr::sim::Unit;
using kr::sim::UnitType;
using kr::sim::World;

namespace {

    constexpr UnitType kBowman{0};
    constexpr std::uint64_t kSeed = 5; // a fixed match seed
    constexpr auto kArrow = kr::data::ProjectileKind::Arrow;

    // Storehouse plan: position (x, y) covers x-2..x, y-2..y.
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

    // The arrow of the shipped combat.json (combat-projectiles.md §1, §2): speed 0.75 +- 0.05, jitter 0.26,
    // house jitter 0.6, x2 for a moving target; ranged range 4..10.99.
    kr::sim::UnitDefinitions definitions() {
        kr::sim::UnitDefinitions definitions;
        definitions.combat.ranged.minRange100 = 400;
        definitions.combat.ranged.maxRange100 = 1099;
        definitions.combat.projectiles.predictDiagonal100 = 100;
        definitions.combat.projectiles.types[static_cast<std::size_t>(kArrow)] = {.speed1e4 = 7500,
                                                                                  .speedJitter1e4 = 500,
                                                                                  .arcBase1e4 = 16000,
                                                                                  .arcRandom1e4 = 5000,
                                                                                  .jitter1e4 = 2600,
                                                                                  .houseJitter1e4 = 6000,
                                                                                  .predictJitter100 = 200};
        kr::data::UnitTypeDefinition bowman;
        bowman.key = "bowman";
        bowman.kind = kr::data::UnitKind::Warrior;
        bowman.groupType = kr::data::UnitGroupType::Ranged;
        definitions.types.types.push_back(bowman);
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.types.rules.decayPeriod = 10; // units.json: 1 point per 10 ticks
        definitions.stats.resize(1);
        return definitions;
    }

    World makeWorld() {
        return World(Terrain(32, 32), kSeed, houseTypes(), definitions());
    }

    EntityId<Unit> place(World& world, std::uint8_t owner, TilePos tile) {
        const EntityId<Unit> id = world.insertUnit(kBowman, owner, tile, Direction::E, kFedCondition);
        REQUIRE_FALSE(id.empty());
        return id;
    }

    const Projectile& fired(const World& world, EntityId<Projectile> id) {
        const Projectile* projectile = world.projectiles().get(id);
        REQUIRE(projectile != nullptr);
        return *projectile;
    }

    std::uint64_t stateHash(const World& world) {
        kr::core::StateHasher hasher;
        world.hashState(hasher);
        return hasher.value();
    }

    // |a - b| in raw Fixed units, floor.
    std::int64_t rawDistance(kr::sim::PositionF a, kr::sim::PositionF b) {
        const std::int64_t dx = std::int64_t{a.x.raw()} - b.x.raw();
        const std::int64_t dy = std::int64_t{a.y.raw()} - b.y.raw();
        return kr::core::isqrt(static_cast<std::uint64_t>(dx * dx + dy * dy));
    }

    // A world with one shot in flight at a unit and one at a house, fired in different ticks.
    struct Battle {
        World world = makeWorld();
        EntityId<Projectile> atUnit;
        EntityId<Projectile> atHouse;
    };

    Battle battle() {
        Battle battle;
        World& world = battle.world;
        const EntityId<Unit> shooter = place(world, 0, {5, 10});
        const EntityId<Unit> target = place(world, 1, {14, 10});
        const EntityId<kr::sim::House> house = world.insertBuiltHouse(0, 1, 10, 20);
        REQUIRE_FALSE(house.empty());
        world.tick();
        battle.atUnit = world.fireProjectile(shooter, target, kArrow);
        world.tick();
        battle.atHouse = world.fireProjectile(shooter, house, kArrow);
        REQUIRE_FALSE(battle.atUnit.empty());
        REQUIRE_FALSE(battle.atHouse.empty());
        return battle;
    }

    // Ticks until the shot is gone and returns the tick it went in, its landing tick (ADR-0011 pkt 8).
    std::uint32_t landingTick(World& world, EntityId<Projectile> id) {
        for (int tick = 0; tick < 100 && world.projectiles().get(id) != nullptr; ++tick) {
            world.tick();
        }
        REQUIRE(world.projectiles().get(id) == nullptr);
        return world.tickCount();
    }

}

// combat.md E8 C33, C34: a standing target is hit within the +-0.26 jitter square; a nearer one gets the
// shot at the minimum range, on the line to it.
TEST_CASE("A shot at a standing unit lands in the jitter square or at the minimum range",
          "[sim][projectile]") {
    World world = makeWorld();
    const EntityId<Unit> shooter = place(world, 0, {5, 10});
    const EntityId<Unit> far = place(world, 1, {15, 10});
    const EntityId<Unit> near = place(world, 1, {5, 13});
    const Fixed jitter = Fixed::fromRatio(2600, 10000) + Fixed::fromRaw(4); // floor roundings of the aim
    const kr::sim::PositionF from{Fixed::fromInt(5), Fixed::fromInt(10)};
    for (int shot = 0; shot < 50; ++shot) {
        world.tick(); // a new tick, a new stream
        INFO("shot " << shot);
        const Projectile& atFar = fired(world, world.fireProjectile(shooter, far, kArrow));
        CHECK(atFar.from == from);
        CHECK((atFar.target.x - Fixed::fromInt(15)).abs() <= jitter);
        CHECK((atFar.target.y - Fixed::fromInt(10)).abs() <= jitter);
        CHECK(atFar.fireTick == world.tickCount());

        const Projectile& atNear = fired(world, world.fireProjectile(shooter, near, kArrow));
        CHECK(std::abs(rawDistance(atNear.target, from) - 4 * Fixed::kOneRaw) <= 4);
        CHECK(atNear.target.y > Fixed::fromInt(13)); // beyond the target, not beside the shooter
    }
}

TEST_CASE("A shot at a house lands within the house jitter of one of its plan tiles", "[sim][projectile]") {
    const Battle state = battle();
    const Projectile& shot = fired(state.world, state.atHouse);
    // Plan tiles x 8..10, y 18..20, each +-0.6.
    const Fixed jitter = Fixed::fromRatio(6000, 10000);
    CHECK(shot.target.x >= Fixed::fromInt(8) - jitter);
    CHECK(shot.target.x <= Fixed::fromInt(10) + jitter);
    CHECK(shot.target.y >= Fixed::fromInt(18) - jitter);
    CHECK(shot.target.y <= Fixed::fromInt(20) + jitter);
    CHECK(shot.arc >= Fixed{});
}

// ADR-0011 pkt 8, projectile-launch-offset.md §2: heightScale 0.03 is per Remake height unit and our terrain
// stores them x1.7, so a shot over height 85 (Remake 50) lifts 85 * 3/170 = 1.5 tiles, as the terrain and its
// units do, not 85 * 0.03 = 2.55.
TEST_CASE("A shot over raised terrain is lifted on screen by the terrain's height scale",
          "[sim][projectile]") {
    kr::sim::UnitDefinitions rules = definitions();
    rules.combat.projectiles.heightScale1e4 = 300;
    Terrain raised(32, 32);
    for (std::int32_t y = 0; y < raised.vertexHeight(); ++y) {
        for (std::int32_t x = 0; x < raised.vertexWidth(); ++x) {
            raised.setVertexHeight(x, y, 85);
        }
    }
    World flat(Terrain(32, 32), kSeed, houseTypes(), rules);
    World high(std::move(raised), kSeed, houseTypes(), rules);
    std::array<const Projectile*, 2> shots{};
    std::size_t index = 0;
    for (World* world : {&flat, &high}) {
        const EntityId<Unit> shooter = place(*world, 0, {5, 10});
        const EntityId<Unit> target = place(*world, 1, {14, 10});
        world->tick();
        shots[index++] = &fired(*world, world->fireProjectile(shooter, target, kArrow));
    }
    const Projectile& low = *shots[0];
    const Projectile& lifted = *shots[1];
    REQUIRE(lifted.target == low.target);
    const std::int64_t lift = Fixed::fromRatio(3, 2).raw();
    CHECK(lifted.screenStart.x == low.screenStart.x);
    CHECK(std::abs(std::int64_t{low.screenStart.y.raw()} - lifted.screenStart.y.raw() - lift) <= 1);
    CHECK(lifted.screenEnd.x == low.screenEnd.x);
    CHECK(std::abs(std::int64_t{low.screenEnd.y.raw()} - lifted.screenEnd.y.raw() - lift) <= 1);
}

// combat-projectiles.md §4 (4a, 4b): an animal next to the target house can be the nearest unit to a landing
// shot, but never takes it, even with friendly fire on; the shot falls through to the house.
TEST_CASE("A shot landing by an animal never hurts it, even with friendly fire", "[sim][projectile]") {
    kr::sim::UnitDefinitions rules = definitions();
    rules.combat.projectiles.friendlyFire = true;
    rules.combat.projectiles.maxHitRadius100 = 100;
    rules.stats[0].hitPoints = 100;
    rules.stats[0].attack = 100;
    World world(Terrain(32, 32), kSeed, houseTypes(), std::move(rules));
    const EntityId<Unit> shooter = place(world, 0, {5, 10});
    const EntityId<Unit> animal = place(world, kr::sim::kNatureOwner, {9, 21}); // under plan tile (9, 20)
    const EntityId<kr::sim::House> house = world.insertBuiltHouse(0, 1, 10, 20);
    REQUIRE_FALSE(house.empty());
    const std::int16_t hitPoints = world.units().get(animal)->hitPoints;

    EntityId<Projectile> last;
    for (int shot = 0; shot < 40; ++shot) {
        world.tick();
        last = world.fireProjectile(shooter, house, kArrow);
        REQUIRE_FALSE(last.empty());
    }
    static_cast<void>(landingTick(world, last));
    REQUIRE(world.units().isAlive(animal));
    CHECK(world.units().get(animal)->hitPoints == hitPoints);
    CHECK(world.houses().get(house)->damage > 0);
}

// ADR-0011 pkt 1: the projectile pool is state, so a shot in flight survives a save and enters the hash.
TEST_CASE("Projectiles in flight survive saveWorld and loadWorld", "[sim][projectile][save]") {
    const Battle state = battle();
    const auto bytes = kr::sim::saveWorld(state.world);

    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(bytes, loaded) == ReadError::None);
    CHECK(stateHash(loaded) == stateHash(state.world));
    CHECK(kr::sim::saveWorld(loaded) == bytes);
    for (const EntityId<Projectile> id : {state.atUnit, state.atHouse}) {
        CHECK(fired(loaded, id) == fired(state.world, id));
        REQUIRE(id.slot < loaded.projectileSnapshot().size());
        CHECK(loaded.projectileSnapshot().generation[id.slot] == id.generation);
    }
}

TEST_CASE("The same seed and shots give the same projectiles and hash", "[sim][projectile][determinism]") {
    const Battle first = battle();
    const Battle second = battle();
    CHECK(fired(first.world, first.atUnit) == fired(second.world, second.atUnit));
    CHECK(fired(first.world, first.atHouse) == fired(second.world, second.atHouse));
    CHECK(stateHash(first.world) == stateHash(second.world));

    // Firing changes nothing but the projectile pool, so the shot itself is hashed.
    World world = makeWorld();
    const EntityId<Unit> shooter = place(world, 0, {5, 10});
    const EntityId<Unit> target = place(world, 1, {14, 10});
    world.tick();
    const std::uint64_t before = stateHash(world);
    REQUIRE_FALSE(world.fireProjectile(shooter, target, kArrow).empty());
    CHECK(stateHash(world) != before);
}

// ADR-0011 pkt 8: the flight is state, so a loaded world lands the shot in the tick the saved one does.
TEST_CASE("A shot in flight lands in the same tick after saveWorld and loadWorld",
          "[sim][projectile][save]") {
    Battle state = battle();
    const Projectile shot = fired(state.world, state.atUnit);
    REQUIRE(shot.flightTicks > 2);
    const std::uint32_t landing = shot.fireTick + shot.flightTicks - 1;
    REQUIRE(landing > state.world.tickCount());

    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(state.world), loaded) == ReadError::None);
    CHECK(landingTick(state.world, state.atUnit) == landing);
    CHECK(landingTick(loaded, state.atUnit) == landing);
    CHECK(stateHash(loaded) == stateHash(state.world));
}

TEST_CASE("The same seed and shots give the same hash in every tick of the flight",
          "[sim][projectile][determinism]") {
    Battle first = battle();
    Battle second = battle();
    REQUIRE(fired(first.world, first.atUnit).flightTicks > 2);
    for (int tick = 0; tick < 100 && first.world.projectiles().size() > 0; ++tick) {
        first.world.tick();
        second.world.tick();
        INFO("tick " << first.world.tickCount());
        CHECK(stateHash(first.world) == stateHash(second.world));
        CHECK(first.world.projectiles().size() == second.world.projectiles().size());
    }
    CHECK(first.world.projectiles().size() == 0);
}

// ADR-0011 pkt 8: the landing's hit-test, proximity roll and damage draw only from the shot's own stream, so
// two worlds with the same shots hash the same in every tick and the target loses the same hit points.
TEST_CASE("The same seed and shots give the same hash in every tick when the shots hit a unit",
          "[sim][projectile][determinism]") {
    kr::sim::UnitDefinitions rules = definitions();
    rules.combat.projectiles.maxHitRadius100 = 100;
    rules.combat.projectiles.friendlyFire = true;
    rules.combat.ranged.types = {{.unitType = 0, .projectile = kArrow}};
    rules.stats[0].hitPoints = 100;
    rules.stats[0].attack = 100;
    World first(Terrain(32, 32), kSeed, houseTypes(), rules);
    World second(Terrain(32, 32), kSeed, houseTypes(), rules);
    const EntityId<Unit> shooter = place(first, 0, {5, 10});
    const EntityId<Unit> target = place(first, 1, {14, 10});
    REQUIRE(place(second, 0, {5, 10}) == shooter);
    REQUIRE(place(second, 1, {14, 10}) == target);
    REQUIRE(first.units().get(target)->hitPoints == 100);

    for (int tick = 0; tick < 30; ++tick) {
        first.tick();
        second.tick();
        if (tick < 5) {
            REQUIRE_FALSE(first.fireProjectile(shooter, target, kArrow).empty());
            REQUIRE_FALSE(second.fireProjectile(shooter, target, kArrow).empty());
        }
        INFO("tick " << first.tickCount());
        CHECK(stateHash(first) == stateHash(second));
    }
    CHECK(first.projectiles().size() == 0);
    CHECK(first.units().get(target)->hitPoints < 100);
    CHECK(first.units().get(target)->hitPoints == second.units().get(target)->hitPoints);
}
