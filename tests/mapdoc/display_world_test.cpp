#include "mapdoc_support.hpp"

#include <kr/core/state_hasher.hpp>

#include <array>
#include <string_view>
#include <tuple>
#include <vector>

using namespace kr;
using namespace kr::mapdoc;

namespace {

    std::uint64_t stateHash(const sim::World& world) {
        core::StateHasher hasher;
        world.hashState(hasher);
        return hasher.value();
    }

}

TEST_CASE("A display world equals the world built from its document", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const content::MapDocument document = testing::furnishedMap();
    const DisplayWorld first(document, testing::gameData().sim, content::testing::testLogger());
    const DisplayWorld second(document, testing::gameData().sim, content::testing::testLogger());

    content::OriginalMap map = document.map;
    sim::World reference = content::buildWorld(map, testing::gameData().sim, content::kDefaultGeneratedSeed,
                                               content::testing::testLogger());
    for (std::size_t hand = 0; hand < content::kMaxPlayers; ++hand) {
        reference.releaseAllHouses(static_cast<std::uint8_t>(hand));
    }
    reference.commitTerrainEdits();

    CHECK(stateHash(first.world()) == stateHash(second.world()));
    CHECK(stateHash(first.world()) == stateHash(reference));
}

TEST_CASE("A blocking object painted through a stroke closes and reopens the tile", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document = EditorDocument::flat(16, 16, testing::rules());
    DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    int blocking = 0;
    while (blocking < sim::Terrain::kNoObject &&
           !display.world().passabilityRules().allBlocked(static_cast<std::uint8_t>(blocking))) {
        ++blocking;
    }
    REQUIRE(blocking < sim::Terrain::kNoObject);
    const auto walkable = [&] {
        return display.world().passability().passable(8, 8, sim::Passability::Walk);
    };
    REQUIRE(walkable());

    Stroke& stroke = document.beginStroke();
    paint(stroke, display.world(), ObjectBrush{.object = static_cast<std::uint8_t>(blocking)},
          {.shape = Shape::Circle, .size = 0}, {8, 8}, 16, false);
    display.mirror(document.data(), stroke.takeChange());
    display.settle();
    CHECK_FALSE(walkable());

    display.mirror(document.data(), document.cancelStroke());
    display.settle();
    CHECK(walkable());
}

namespace {

    constexpr std::int32_t kVillageEdge = 64;

    std::uint8_t houseType(std::string_view key) {
        const auto& types = testing::gameData().sim.houseTypes.types;
        const auto found = std::ranges::find(types, key, &data::HouseTypeDefinition::key);
        REQUIRE(found != types.end());
        return found->id;
    }

    sim::UnitType unitType(std::string_view key) {
        const auto& types = testing::gameData().sim.unitDefinitions.types.types;
        const auto found = std::ranges::find(types, key, &data::UnitTypeDefinition::key);
        REQUIRE(found != types.end());
        return static_cast<sim::UnitType>(found->id);
    }

    std::uint8_t wineObject() {
        for (const data::FieldStage& stage : testing::gameData().sim.fieldStages.wine) {
            if (!stage.keepObject) {
                return stage.object;
            }
        }
        FAIL("no wine stage writes an object");
        return 0;
    }

    // Houses with wares, recruits and repair, a group, loose units and an animal, corn and wine fields, a
    // revealed disc and an AI hand. Hand 1 has one house and one unit.
    content::MapDocument villageMap() {
        content::OriginalMap map{.terrain = sim::Terrain(kVillageEdge, kVillageEdge),
                                 .look = {},
                                 .houses = {},
                                 .playerColors = content::defaultPlayerColors(testing::gameData().import),
                                 .units = {},
                                 .groups = {},
                                 .groupOrders = {},
                                 .alliances = {},
                                 .houseLocks = {},
                                 .fields = {}};
        content::MissionHouse store{.type = houseType("store"), .owner = 0, .x = 10, .y = 12};
        store.stock[0] = 40;
        store.stock[3] = 7;
        content::MissionHouse barracks{.type = houseType("barracks"), .owner = 0, .x = 20, .y = 12};
        barracks.recruits = 3;
        content::MissionHouse sawmill{.type = houseType("sawmill"), .owner = 0, .x = 30, .y = 12};
        const auto& economy = testing::gameData().sim.houseEconomy[sawmill.type];
        sawmill.input[economy.inputs.at(0)] = 2;
        sawmill.output[economy.outputs.at(0)] = 3;
        sawmill.repair = true;
        map.houses = {store, barracks, sawmill, {.type = houseType("school"), .owner = 1, .x = 45, .y = 40}};
        map.units = {{.type = unitType("serf"), .owner = 0, .tile = {8, 20}},
                     {.type = unitType("serf"), .owner = 0, .tile = {9, 20}, .direction = sim::Direction::N},
                     {.type = unitType("wolf"), .owner = sim::kNatureOwner, .tile = {50, 8}},
                     {.type = unitType("serf"), .owner = 1, .tile = {40, 50}}};
        for (std::uint32_t i = 0; i < map.units.size(); ++i) {
            map.units[i].command = i;
        }
        map.groups = {{.command = 10,
                       .owner = 0,
                       .unitsPerRow = 2,
                       .members = {{.type = unitType("militia"), .tile = {20, 30}},
                                   {.type = unitType("militia"), .tile = {21, 30}}}}};
        map.terrain.setTileObject(12, 25, wineObject());
        map.fields = {{.tile = {10, 25}, .kind = sim::FieldKind::Corn, .stage = 0},
                      {.tile = {12, 25}, .kind = sim::FieldKind::Wine, .stage = 0},
                      {.tile = {14, 25}, .kind = sim::FieldKind::Corn, .stage = 1}};
        map.clearUps = {{.hand = 0, .at = {55, 55}, .radius = 4}};
        map.aiSetups[1].emplace();
        return content::MapDocument{.map = std::move(map)};
    }

    // Every field of the two worlds that a player or a placement check can see, ids aside. Goals, events
    // and march orders depend on the whole set of entities and are not compared, nor is the start condition
    // of a unit inside a house, which is drawn from its pool slot.
    void requireSameWorld(const sim::World& edited, const sim::World& rebuilt) {
        const sim::Terrain& a = edited.terrain();
        const sim::Terrain& b = rebuilt.terrain();
        REQUIRE(std::ranges::equal(a.heights(), b.heights()));
        REQUIRE(std::ranges::equal(a.kinds(), b.kinds()));
        REQUIRE(std::ranges::equal(a.objects(), b.objects()));
        REQUIRE(std::ranges::equal(a.overlays(), b.overlays()));
        REQUIRE(std::ranges::equal(a.locks(), b.locks()));
        REQUIRE(std::ranges::equal(a.tileBases(), b.tileBases()));
        REQUIRE(std::ranges::equal(a.mineSites(), b.mineSites()));
        REQUIRE(std::ranges::equal(a.deposits(), b.deposits()));

        int differing = 0;
        for (std::int32_t y = 0; y < a.height(); ++y) {
            for (std::int32_t x = 0; x < a.width(); ++x) {
                for (std::size_t i = 0; i < sim::kPassabilityCount; ++i) {
                    const auto p = static_cast<sim::Passability>(i);
                    differing +=
                        edited.passability().passable(x, y, p) != rebuilt.passability().passable(x, y, p) ||
                        edited.passability().walkConnectAt(x, y, p) !=
                            rebuilt.passability().walkConnectAt(x, y, p);
                }
                if (x > 0 && y > 0) {
                    differing += edited.passability().canStepDiagonal({x - 1, y - 1}, {x, y}) !=
                                 rebuilt.passability().canStepDiagonal({x - 1, y - 1}, {x, y});
                }
            }
        }
        REQUIRE(differing == 0);

        REQUIRE(std::ranges::equal(edited.fields(), rebuilt.fields()));
        REQUIRE(std::ranges::equal(edited.trees(), rebuilt.trees(), [](const auto& l, const auto& r) {
            return l.tile == r.tile && l.age == r.age;
        }));

        const auto houses = [](const sim::World& world) {
            std::vector<sim::House> list;
            world.houses().forEachAlive([&](sim::EntityId<sim::House>, const sim::House& house) {
                sim::House copy = house;
                copy.worker = {};
                std::ranges::fill(copy.recruits, sim::EntityId<sim::Unit>{});
                list.push_back(std::move(copy));
            });
            std::ranges::sort(list, {}, [](const sim::House& h) { return std::tuple{h.y, h.x}; });
            return list;
        };
        REQUIRE(houses(edited) == houses(rebuilt));

        const auto units = [](const sim::World& world) {
            std::vector<sim::Unit> list;
            const sim::UnitSnapshotView view = world.unitSnapshot();
            std::size_t drawn = 0;
            world.units().forEachAlive([&](sim::EntityId<sim::Unit> id, const sim::Unit& unit) {
                REQUIRE(view.current.generation.at(id.slot) == id.generation);
                if (!unit.insideHouse) {
                    REQUIRE(world.unitAt(unit.tile) == id);
                }
                sim::Unit copy = unit;
                copy.group = {};
                copy.home = {};
                copy.insideOf = {};
                copy.equippedIn = {};
                if (unit.insideHouse) {
                    copy.condition = 0;
                }
                list.push_back(std::move(copy));
            });
            for (const std::uint32_t generation : view.current.generation) {
                drawn += generation != 0 ? 1U : 0U;
            }
            REQUIRE(drawn == world.units().size());
            std::ranges::sort(list, {}, [](const sim::Unit& u) {
                return std::tuple{u.insideHouse, u.tile.y, u.tile.x, u.owner, u.type};
            });
            return list;
        };
        REQUIRE(units(edited) == units(rebuilt));

        const auto groups = [](const sim::World& world) {
            std::vector<std::tuple<std::uint8_t, sim::Direction, std::uint8_t, std::vector<std::int32_t>>>
                list;
            world.groups().forEachAlive([&](sim::EntityId<sim::Group>, const sim::Group& group) {
                std::vector<std::int32_t> tiles;
                for (const sim::EntityId<sim::Unit> member : group.members) {
                    const sim::TilePos tile = world.units().get(member)->tile;
                    tiles.push_back(tile.y * world.terrain().width() + tile.x);
                }
                const std::int32_t leader = tiles.front();
                std::ranges::sort(tiles);
                tiles.push_back(leader);
                list.emplace_back(group.owner, group.direction, group.unitsPerRow, std::move(tiles));
            });
            std::ranges::sort(list);
            return list;
        };
        REQUIRE(groups(edited) == groups(rebuilt));

        for (std::size_t i = 0; i < content::kMaxPlayers; ++i) {
            const auto hand = static_cast<std::uint8_t>(i);
            INFO("hand " << i);
            REQUIRE(edited.handStats(hand) == rebuilt.handStats(hand));
            REQUIRE(std::ranges::equal(edited.fog().exploredBits(hand), rebuilt.fog().exploredBits(hand)));
            REQUIRE(edited.fog().knowsAll(hand) == rebuilt.fog().knowsAll(hand));
        }
    }

    DisplayWorld displayOf(const content::MapDocument& document) {
        return DisplayWorld(document, testing::gameData().sim, content::testing::testLogger());
    }

    void requireMatchesRebuild(DisplayWorld& display, const content::MapDocument& document) {
        display.settle();
        const DisplayWorld rebuilt = displayOf(document);
        requireSameWorld(display.world(), rebuilt.world());
        REQUIRE(display.builds() == 1);
    }

    // Removes element `index` of `list`, puts it back, and once more each, as an edit, its undo and redo
    // reach the display world.
    template <class T>
    void eraseAndRestore(content::MapDocument& document, DisplayWorld& display,
                         std::vector<T> content::OriginalMap::* list, std::size_t index) {
        const T value = (document.map.*list)[index];
        const auto at = static_cast<std::ptrdiff_t>(index);
        for (int round = 0; round < 2; ++round) {
            INFO("round " << round);
            (document.map.*list).erase((document.map.*list).begin() + at);
            display.mirror(document, Change{.terrain = {}, .removed = {value}});
            requireMatchesRebuild(display, document);
            (document.map.*list).insert((document.map.*list).begin() + at, value);
            display.mirror(document, Change{.terrain = {}, .added = {value}});
            requireMatchesRebuild(display, document);
        }
    }

}

TEST_CASE("Erasing, restoring and erasing again matches a rebuilt display world", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    content::MapDocument document = villageMap();
    DisplayWorld display = displayOf(document);
    REQUIRE(display.world().houses().size() == document.map.houses.size());
    REQUIRE(display.world().units().size() == 9); // 4 loose, 3 recruits, 2 members
    REQUIRE(display.world().fields().size() == document.map.fields.size());

    for (std::size_t i = 0; i < document.map.houses.size(); ++i) {
        INFO("house " << i);
        eraseAndRestore(document, display, &content::OriginalMap::houses, i);
    }
    for (std::size_t i = 0; i < document.map.units.size(); ++i) {
        INFO("unit " << i);
        eraseAndRestore(document, display, &content::OriginalMap::units, i);
    }
    for (std::size_t i = 0; i < document.map.fields.size(); ++i) {
        INFO("field " << i);
        eraseAndRestore(document, display, &content::OriginalMap::fields, i);
    }
}

TEST_CASE("Erasing a hand's last house and unit matches a rebuilt display world", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    content::MapDocument document = villageMap();
    DisplayWorld display = displayOf(document);
    const content::MissionHouse house = document.map.houses.back();
    const content::MissionUnit unit = document.map.units.back();
    document.map.houses.pop_back();
    document.map.units.pop_back();
    display.mirror(document, Change{.terrain = {}, .removed = {house, unit}});
    requireMatchesRebuild(display, document);
}

TEST_CASE("A field erased together with its crop object takes the document's tile", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    content::MapDocument document = villageMap();
    DisplayWorld display = displayOf(document);
    const content::MissionField wine = document.map.fields[1];
    document.map.fields.erase(document.map.fields.begin() + 1);
    document.map.terrain.setTileObject(wine.tile.x, wine.tile.y, sim::Terrain::kNoObject);
    Change change{.terrain = {}, .removed = {wine}};
    change.terrain.include(wine.tile.x, wine.tile.y, sim::TerrainDirtyMask::Object);
    display.mirror(document, change);
    requireMatchesRebuild(display, document);
}

TEST_CASE("A display world that left something out of its document is rebuilt on an erase", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    content::MapDocument document = villageMap();
    content::MissionUnit second = document.map.units[0];
    second.command = 4;
    document.map.units.push_back(second);
    DisplayWorld display = displayOf(document);
    document.map.units.pop_back();
    display.mirror(document, Change{.terrain = {}, .removed = {second}});
    CHECK(display.builds() == 2);

    // A house over a field would cost the field in a build, so it is not inserted in place.
    content::MissionHouse house = document.map.houses[0];
    house.x = document.map.fields[0].tile.x;
    house.y = document.map.fields[0].tile.y;
    document.map.houses.push_back(house);
    display.mirror(document, Change{.terrain = {}, .added = {house}});
    CHECK(display.builds() == 3);
}

TEST_CASE("Replacing a house's start values matches a rebuilt display world", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    content::MapDocument document = villageMap();
    DisplayWorld display = displayOf(document);
    // The barracks and the sawmill: between them they hold every start value.
    for (const std::size_t index : {std::size_t{1}, std::size_t{2}}) {
        INFO("house " << index);
        const content::MissionHouse before = document.map.houses[index];
        content::MissionHouse after = before;
        after.damage = 30;
        after.deliveryMode = sim::DeliveryMode::Closed;
        after.closedForWorker = index == 2;
        if (index == 1) {
            after.rallyPoint = sim::TilePos{5, 40};
        }
        document.map.houses[index] = after;
        display.mirror(document, Change{.terrain = {}, .removed = {before}, .added = {after}});
        requireMatchesRebuild(display, document);
    }
}

// The mask of unlocked types is hashed state that a world with every house released never shows.
TEST_CASE("Erasing the only releasing house locks its types again", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const auto& types = testing::gameData().sim.houseTypes.types;
    const auto released = std::ranges::find_if(types, [](const auto& t) { return t.releasedBy.has_value(); });
    REQUIRE(released != types.end());
    content::OriginalMap map = testing::furnishedMap().map;
    sim::World world = content::buildWorld(map, testing::gameData().sim, content::kDefaultGeneratedSeed,
                                           content::testing::testLogger());
    REQUIRE_FALSE(world.houseUnlocked(0, released->id));
    const auto releasing = static_cast<std::uint8_t>(*released->releasedBy);
    const sim::EntityId<sim::House> first = world.insertBuiltHouse(releasing, 0, 20, 14);
    const sim::EntityId<sim::House> second = world.insertBuiltHouse(releasing, 0, 26, 14);
    REQUIRE(world.houseUnlocked(0, released->id));
    REQUIRE(world.eraseHouse(first));
    CHECK(world.houseUnlocked(0, released->id));
    REQUIRE(world.eraseHouse(second));
    CHECK_FALSE(world.houseUnlocked(0, released->id));
}
