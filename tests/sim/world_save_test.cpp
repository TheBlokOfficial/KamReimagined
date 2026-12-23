#include "fog_setup.hpp"
#include "unit_condition.hpp"

#include <kr/core/archive.hpp>
#include <kr/core/binary_stream.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/map_object_rules.hpp>
#include <kr/data/movement_rules.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/event_state.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <variant>
#include <vector>

using kr::core::ReadError;
using kr::sim::Direction;
using kr::sim::EntityId;
using kr::sim::Group;
using kr::sim::OrderSource;
using kr::sim::Terrain;
using kr::sim::TilePos;
using kr::sim::UnitType;
using kr::sim::World;

namespace {

    constexpr UnitType kSoldier{0};
    constexpr UnitType kWolf{1};
    constexpr std::uint64_t kSeed = 3; // a fixed match seed

    // Storehouse plan: position (x, y) covers x-2..x, y-2..y.
    kr::data::HouseTypeTable houseTypes() {
        kr::data::HouseTypeTable table;
        kr::data::HousePlan plan{};
        for (std::size_t row = 1; row < 4; ++row) {
            for (std::size_t column = 0; column < 3; ++column) {
                plan[row][column] = kr::data::HousePlanTile::House;
            }
        }
        plan[3][1] = kr::data::HousePlanTile::Entrance;
        table.types.push_back(
            {.id = 0, .key = "store", .scriptId = 11, .plan = plan, .mine = kr::data::MineKind::None});
        return table;
    }

    kr::sim::UnitDefinitions unitDefinitions() {
        kr::sim::UnitDefinitions definitions;
        for (std::uint8_t id = 0; id < 2; ++id) {
            kr::data::UnitTypeDefinition type;
            type.id = id;
            type.key = "type_" + std::to_string(id);
            definitions.types.types.push_back(type);
        }
        definitions.types.types[1].kind = kr::data::UnitKind::Animal;
        definitions.types.types[1].passability = kr::data::UnitPassability::Wolf;
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.types.rules.decayPeriod = 10; // units.json: 1 point per 10 ticks
        definitions.stats.resize(2);
        definitions.stepTicks = {{10, 14, 7, 9}, {6, 9, 4, 6}};
        definitions.pathCost = {.straight = 10, .diagonal = 14, .unit = 15, .locked = 200, .offRoad = 25};
        definitions.walk.closestTileDepth = 256;
        definitions.group = {.orderDoneEvery = 7,
                             .fightCheckEvery = 5,
                             .pushbackPerMember100 = 250,
                             .pushbackExponent100 = 107,
                             .turnStay = 50};
        definitions.animal = {
            .initialStay = 10, .turnRange = 10, .sideWeight = 6, .otherWeight = 1, .stuckTicks = 200};
        return definitions;
    }

    // A storehouse of health 10 and the house attack of the shipped combat.json (combat.md E14): 2 a
    // strike, a 6-tick swing and recovery from frame 6, reach 1 and its check 1.42.
    kr::sim::UnitDefinitions houseAttackDefinitions() {
        kr::sim::UnitDefinitions definitions = unitDefinitions();
        definitions.houseMaxHealth = {10};
        definitions.combat.houseAttack = {.meleeDamage = 2,
                                          .swingTicks = 6,
                                          .recoverTicks = 6,
                                          .recoverStartStep = 6,
                                          .meleeReach100 = 100,
                                          .meleeCheck100 = 142};
        definitions.walk.attackHouseRetry = 10;
        return definitions;
    }

    kr::sim::PassabilityRules passabilityRules() {
        const auto kinds =
            kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
        REQUIRE(kinds.ok());
        const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        return {kinds.table, objects};
    }

    // Species 0 (age3 == full) and 1 of the shipped map_objects.json, with its ages; falls of 5 frames.
    kr::sim::TreeRules treeRules() {
        const std::array<kr::data::TreeSpecies, 2> species{
            {{88, 89, 90, 90, 91, 37}, {97, 98, 99, 100, 101, 41}}};
        std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        objects[91].frameCount = 5;
        objects[101].frameCount = 5;
        return {species, {.age1 = 1, .age2 = 12, .age3 = 25, .full = 40}, {}, objects};
    }

    // Two corn stages that keep the tile's object and two wine stages with their crop objects 54 and 55; the
    // second stage of each is ripe.
    kr::data::FieldStages fieldStages() {
        return {
            .corn = {{.tile = 10, .keepObject = true}, {.tile = 11, .keepObject = true, .fromAge = 255}},
            .wine = {{.tile = 20, .object = 54, .fromAge = 1}, {.tile = 21, .object = 55, .fromAge = 255}}};
    }

    World terrainSetupWorld() {
        return World(Terrain(8, 8), kSeed, houseTypes(), unitDefinitions(), passabilityRules(), treeRules(),
                     std::vector<kr::data::HouseEconomy>{}, fieldStages());
    }

    std::pair<std::size_t, bool> savedLogisticsFlag(const std::vector<std::byte>& bytes, std::uint32_t tick) {
        kr::core::BinaryReader reader(bytes);
        REQUIRE(reader.readHeader(kr::sim::kWorldSaveMagic, kr::sim::kWorldSaveVersion) ==
                kr::sim::kWorldSaveVersion);
        REQUIRE(reader.expectMarker("world"));
        CHECK(reader.readU32() == tick);
        CHECK(reader.readU64() == kSeed);
        const auto offset = reader.position();
        const auto pending = reader.readBool();
        REQUIRE(reader.ok());
        return {offset, pending};
    }

    // ADR-0025's import of a Remake ADD_LOST_GOAL: hand 0 survives while it has a completed store (type 0).
    kr::sim::Goal survivingGoal() {
        return {.kind = kr::sim::GoalKind::Survive,
                .nodes = {{.kind = kr::sim::ConditionKind::Count,
                           .op = kr::sim::CompareOp::AtLeast,
                           .hand = 0,
                           .value = 1,
                           .houses = 1}}};
    }

    // ADR-0025's import of a Remake ADD_GOAL: hand 1 wins once hand 0 has no soldier or has lost.
    kr::sim::Goal defeatGoal() {
        using kr::sim::ConditionKind;
        return {.kind = kr::sim::GoalKind::Victory,
                .nodes = {{.kind = ConditionKind::Any, .size = 3},
                          {.kind = ConditionKind::Count, .op = kr::sim::CompareOp::Equal, .units = 1},
                          {.kind = ConditionKind::Outcome, .outcome = kr::sim::HandOutcome::Lost}}};
    }

    World makeWorld(Terrain terrain = Terrain(16, 16)) {
        return World(std::move(terrain), kSeed, houseTypes(), unitDefinitions(), passabilityRules(),
                     treeRules());
    }

    // Idle soldiers outside any group on every neighbour of `tile`, so a wolf there vanishes after its stay.
    void surround(World& world, TilePos tile) {
        for (std::int32_t code = 0; code < kr::sim::kDirectionCount; ++code) {
            const TilePos around = kr::sim::neighbour(tile, static_cast<Direction>(code));
            REQUIRE_FALSE(world.insertUnit(kSoldier, 0, around, Direction::S, kFedCondition).empty());
        }
    }

    // Never ticked, so what it holds does not follow simulation behaviour: a tree, a store and a house with
    // an input, a delivery between them, a group with members and an order past the map edge, a unit, a
    // field, a hand controller and a goal. worldSchemaFingerprint() adds the unit variants and free slots
    // itself.
    World schemaWorld() {
        Terrain terrain(16, 16);
        terrain.setTileObject(1, 10, 88);
        terrain.setTileObject(2, 10, 90);
        kr::data::HouseTypeTable types = houseTypes();
        types.types[0].accepts = kr::data::HouseAccepts::Any;
        types.types.push_back(types.types[0]);
        types.types[1].id = 1;
        types.types[1].key = "mill";
        types.types[1].accepts = kr::data::HouseAccepts::None;
        std::vector<kr::data::HouseEconomy> economy(2);
        economy[1].inputs = {0};
        World world =
            withMapExplored(World(std::move(terrain), kSeed, std::move(types), unitDefinitions(),
                                  passabilityRules(), treeRules(), std::move(economy), fieldStages()));
        REQUIRE(world.fellTree({2, 10}));
        REQUIRE(world.insertMissionField({10, 2}, kr::sim::FieldKind::Corn, 1));
        world.setHandController(1, kr::sim::HandController::Ai);
        const EntityId<kr::sim::House> store = world.insertBuiltHouse(0, 0, 14, 14);
        const EntityId<kr::sim::House> mill = world.insertBuiltHouse(1, 0, 6, 6);
        REQUIRE(world.addStoreWares(store, 0, 1));
        REQUIRE_FALSE(world.openDelivery(store, 0, mill).empty());
        const std::vector<World::MemberPlacement> members{
            {kSoldier, {7, 12}, 100}, {kSoldier, {8, 12}, 101}, {kSoldier, {9, 12}, 102}};
        const EntityId<Group> group = world.insertGroup(0, Direction::N, 3, members);
        REQUIRE_FALSE(group.empty());
        REQUIRE(world.orderGroupWalk(group, {16, 12}, Direction::N, OrderSource::Player));
        REQUIRE_FALSE(world.insertUnit(kWolf, kr::sim::kNatureOwner, {3, 3}, Direction::S, 0).empty());
        REQUIRE_FALSE(world.placeHousePlan(0, 0, 10, 9).empty());
        REQUIRE_FALSE(world.addFieldPlan(0, {2, 14}, kr::sim::PlanKind::Road).empty());
        REQUIRE(world.setGoals(0, {survivingGoal()}));
        return world;
    }

    // A world the simulation ran in, for the round trip: a marching group, idle soldiers, steering wolves, a
    // wolf about to vanish and the freed slot of one that vanished in tick 11.
    World fixtureWorld() {
        World world = makeWorld();
        world.setHandController(1, kr::sim::HandController::Ai);
        world.setAlliance(1, 0, kr::sim::Alliance::Ally); // one side only
        REQUIRE_FALSE(world.insertBuiltHouse(0, 0, 14, 14).empty());
        const std::vector<World::MemberPlacement> members{
            {kSoldier, {7, 12}, 100}, {kSoldier, {8, 12}, 101}, {kSoldier, {9, 12}, 102}};
        const EntityId<Group> group = world.insertGroup(0, Direction::N, 3, members);
        REQUIRE_FALSE(group.empty());
        REQUIRE_FALSE(world.insertUnit(kWolf, kr::sim::kNatureOwner, {3, 3}, Direction::S, 0).empty());
        surround(world, {3, 3});
        REQUIRE_FALSE(world.insertUnit(kWolf, kr::sim::kNatureOwner, {12, 3}, Direction::S, 0).empty());
        world.tick();
        // Its stay ends in tick 11, when the first wolf is swept, so it holds its VanishTask after it.
        REQUIRE_FALSE(world.insertUnit(kWolf, kr::sim::kNatureOwner, {3, 8}, Direction::S, 0).empty());
        surround(world, {3, 8});
        while (world.tickCount() < 10) {
            world.tick();
        }
        REQUIRE(world.orderGroupWalk(group, {8, 4}, Direction::N, OrderSource::Player));
        world.tick();
        return world;
    }

    std::uint64_t stateHash(const World& world) {
        kr::core::StateHasher hasher;
        world.hashState(hasher);
        return hasher.value();
    }

    // The bytes House::visit writes for `house`: its record inside a world save.
    std::vector<std::byte> houseRecord(const kr::sim::House& house) {
        kr::core::BinaryWriter writer;
        kr::core::SaveArchive archive(writer);
        kr::sim::House::visit(archive, house);
        return writer.takeBuffer();
    }

    std::vector<std::byte> handStatsRecord(const kr::sim::HandStats& stats) {
        kr::core::BinaryWriter writer;
        kr::core::SaveArchive archive(writer);
        kr::sim::HandStats::visit(archive, stats);
        return writer.takeBuffer();
    }

    std::vector<std::byte> housePlanRecord(const kr::sim::HousePlan& plan) {
        kr::core::BinaryWriter writer;
        kr::core::SaveArchive archive(writer);
        kr::sim::HousePlan::visit(archive, plan);
        return writer.takeBuffer();
    }

    std::vector<std::byte> eventStateRecord(const kr::sim::EventState& state) {
        kr::core::BinaryWriter writer;
        kr::core::SaveArchive archive(writer);
        kr::sim::EventState::visit(archive, state);
        return writer.takeBuffer();
    }

    // Replaces the only occurrence of `from` in `bytes` with `to`, of the same size.
    void replaceOnce(std::vector<std::byte>& bytes, const std::vector<std::byte>& from,
                     const std::vector<std::byte>& to) {
        REQUIRE(from.size() == to.size());
        const auto found = std::ranges::search(bytes, from);
        REQUIRE(found.begin() != bytes.end());
        REQUIRE(std::ranges::search(found.end(), bytes.end(), from.begin(), from.end()).empty());
        std::ranges::copy(to, found.begin());
    }

    struct SaveVersion {
        std::uint32_t version;
        std::uint64_t fingerprint; // worldSchemaFingerprint(schemaWorld()) of that version
    };

    // Append-only: one row per kWorldSaveVersion, never edited once committed.
    constexpr std::array kSaveVersions{
        SaveVersion{1, 0x1591'47CE'6F24'4665ULL},
        SaveVersion{2, 0xB1AC'F6F1'8EBD'FE9BULL}, // alliances (ADR-0011 pkt 3)
        SaveVersion{
            3, 0xDE4A'63CC'BA46'1317ULL}, // movement mode, slot reservations, depart tick, lanes (ADR-0012)
        SaveVersion{4, 0xDC46'7E98'4BBA'AA83ULL}, // flow route, start, potential, progress, detour (ADR-0013)
        SaveVersion{5, 0x8596'AD78'7381'2FB3ULL}, // hpRegenFrom, DieTask (ADR-0011 pkt 9-10)
        SaveVersion{6, 0xF5EC'D67F'C9DA'C48FULL}, // StayAction anim, animate (ADR-0011 pkt 1, 15)
        SaveVersion{7, 0x8537'FB9E'2208'3DBEULL}, // FightAction (ADR-0011 pkt 1, 5)
        SaveVersion{8, 0xA679'D6AE'139E'61CEULL}, // Group offenders, pruneGrace (ADR-0011 pkt 11)
        SaveVersion{9, 0x4D48'B4D6'DA99'C99AULL}, // projectile pool (ADR-0011 pkt 7)
        SaveVersion{
            10, 0x08E3'B5AD'1E8D'71EEULL}, // MemberOrderTask Fight, forced, attackingUnit (ADR-0011 pkt 11)
        SaveVersion{11, 0xB53C'C27C'3C06'3E8FULL}, // House damage (ADR-0011 pkt 8)
        SaveVersion{12, 0x1EA6'BB66'443E'A6EDULL}, // WalkAction house, AbandonWalkAction (ADR-0011 pkt 13)
        SaveVersion{13, 0x9D8D'C8BA'ABF5'EAB1ULL}, // Group AttackUnit, targets, followTicker, facing (pkt 12)
        SaveVersion{14, 0x6C3F'079D'6F5F'F341ULL}, // Unit lastShotTick (ADR-0011 pkt 6)
        SaveVersion{15, 0xEDE3'4944'F687'CB39ULL}, // Group AttackHouse, targetHouse (ADR-0011 pkt 13)
        SaveVersion{16, 0x3B8C'9CF6'A271'4E25ULL}, // member's house attack: current, targetHouse, phase, tick
        SaveVersion{17, 0xCE24'06F3'37EC'48F4ULL}, // StormAction, Storm orders, stormDelay, faceAny (pkt 14)
        SaveVersion{18, 0x4638'7B4D'9D3F'6B0BULL}, // Standard2 only: no movement mode, flow state,
                                                   // reservations, MemberOrderTask traded (deviation #28)
        SaveVersion{19, 0xE744'BDCA'38E7'D69DULL}, // WalkAction route mode (ADR-0015 pkt 11)
        SaveVersion{20, 0xDB3D'BCBC'9F46'3614ULL}, // tree ages (economy-g1-production.md T9)
        SaveVersion{21, 0xA556'5423'8F51'7AC5ULL}, // falling trees (economy-g1-production.md T6)
        SaveVersion{22, 0x7A07'5D92'1E2A'48FFULL}, // house economy state (economy-g1-production.md H1-H7)
        SaveVersion{23, 0x115D'E2C2'2B15'D0B7ULL}, // Unit home, insideHouse (economy-g1-production.md W6)
        // GoHomeTask, Unit thought (economy-g1-production.md W1-W8)
        SaveVersion{24, 0x4D09'4F5A'4E8C'DA37ULL},
        SaveVersion{25, 0x522D'EBA7'A9AF'7292ULL}, // WorkTask (economy-g1-production.md C1, C2)
        SaveVersion{26, 0x4D35'2C3C'0FA9'3865ULL}, // WorkTask Field phase and plan (T1-T4)
        SaveVersion{27, 0x1187'497F'7C0E'1891ULL}, // WorkTask lostCycle (economy-g1-production.md C5)
        // reservedOut, reserved, delivery pool (economy-g1-logistics.md L4, L21)
        SaveVersion{28, 0xFCB4'F8E7'FDB6'C563ULL},
        SaveVersion{29, 0xF386'0D37'73B0'757BULL}, // DeliverTask (economy-g1-logistics.md L21)
        // Unit insideOf, DeliverTask phases, Delivery pickedUp (economy-g1-logistics.md L18)
        SaveVersion{30, 0xE50F'2FF8'D86A'2FDCULL},
        SaveVersion{31, 0xC697'E204'05BD'3E40ULL}, // House workAnimStart (house-render.md §3.2)
        SaveVersion{32,
                    0x9F44'FD77'7087'8784ULL}, // House buildState, progress, entranceHadRoad (ADR-0018 pkt 4)
        SaveVersion{33, 0x708B'5609'5B11'F3B0ULL}, // field registry (ADR-0018 pkt 10)
        SaveVersion{34, 0xB56A'C91C'B1FE'30DBULL}, // terrain ore bits (economy-g2-construction.md P8)
        SaveVersion{35, 0xF9A3'C255'77BF'BF4BULL}, // house and field plan pools (ADR-0018 pkt 3, 15)
        SaveVersion{36, 0xD7C1'B30F'6646'878DULL}, // hand house locks (economy-g2-construction.md K1)
        SaveVersion{37, 0xC615'233E'2B2A'4F25ULL}, // BuildTask, plan builder links (ADR-0018 pkt 3, 8)
        SaveVersion{38,
                    0x270B'404D'00F4'F969ULL}, // BuildTask site, dig phase (economy-g2-construction.md S4-S7)
        SaveVersion{
            39,
            0x067B'E1C6'113C'6216ULL}, // BuildTask hit spots and cycle (economy-g2-construction.md S12, S13)
        SaveVersion{
            40, 0x0ABB'2647'B23C'06CEULL}, // House and BuildTask repair (economy-g2-construction.md R1, R2)
        SaveVersion{41, 0x4117'D71F'79CE'F847ULL}, // BuildTask FieldWork tile, step, wareDemand (F1, F9)
        SaveVersion{42, 0xA6D3'9B50'DAF3'98FFULL}, // Delivery targetUnit, BuildTask wareInTransit (L3)
        SaveVersion{43, 0xE834'3C7F'77AF'C727ULL}, // DeliverTask aim (economy-g2-construction.md L6)
        SaveVersion{44, 0xDAA9'986D'6DF3'DB93ULL}, // House ware orders (economy-g3-production.md O2, O6)
        SaveVersion{45, 0xE4A6'8EB0'156F'7B5EULL}, // Terrain deposit byte (economy-g3-production.md D1)
        SaveVersion{46, 0x7852'5681'9E91'A54AULL}, // Field age and stubble (economy-g3-production.md F1)
        SaveVersion{47, 0x8487'FC88'755D'1FFAULL}, // WorkTask retarget (economy-g3-production.md W5)
        SaveVersion{48, 0x4FF1'CA2C'D559'6E4AULL}, // House beast ages (economy-g3-production.md B1)
        SaveVersion{49, 0xEC72'0CBE'16E1'D7E6ULL}, // House exhaustion reason (economy-g3-production.md E1)
        SaveVersion{
            50, 0xA694'6188'2EBB'7DEBULL}, // School queue, unit condition phase (economy-g4-people.md S1, C1)
        SaveVersion{51,
                    0x5BB2'FE02'EFE0'04CFULL}, // Hand school and barracks choice (economy-g4-people.md X1)
        SaveVersion{52, 0xEDDD'17DF'D210'8E9FULL}, // Barracks recruit list (economy-g4-people.md B2)
        SaveVersion{53, 0xD573'B90A'E405'AFB7ULL}, // Equipped warrior joins a group on exit (B6)
        SaveVersion{54, 0x70DB'9146'7B83'1363ULL}, // Barracks rally point, warrior's barracks (B7)
        SaveVersion{55, 0xA0B6'2201'25B8'A264ULL}, // Inn eaters, EatTask (I5)
        SaveVersion{56, 0x4992'35BF'90A3'43ACULL}, // Food demands, Unit foodRequested (ADR-0020 §10)
        SaveVersion{57, 0x489C'7CB1'2AE0'B814ULL}, // Unit deliveryHold after a food hand-over (ADR-0020 §10)
        SaveVersion{58, 0x50D5'F4EC'8AA8'5A8AULL}, // HungryWalkTask (economy-g4-people.md I8)
        SaveVersion{59, 0xE279'03D1'3A50'3EC2ULL}, // Market state (economy-g5-market-panel.md M5)
        SaveVersion{60, 0x6A2A'F0F6'D4EB'7D5AULL}, // Market Out reservations, in-flight count (M8, M10)
        SaveVersion{61, 0xD54D'C18C'3BC0'5D82ULL}, // HandStats (economy-g5-market-panel.md ST1)
        SaveVersion{62, 0x4501'D55A'CE11'EB26ULL}, // House delivery mode (economy-g5-market-panel.md D2)
        SaveVersion{63, 0x44C0'9948'9AAD'F2EEULL}, // DeliverTask forced (economy-g5-market-panel.md D6)
        SaveVersion{64, 0xFF22'C5D5'D7E3'D8FEULL}, // Store accept flags (economy-g5-market-panel.md D8)
        SaveVersion{65,
                    0x3A1A'A83A'3120'DEFAULL}, // Barracks recruit accept flag (economy-g5-market-panel.md D7)
        SaveVersion{66, 0xC47E'D477'B4A1'EDEAULL}, // Ware distribution, delivery closing
                                                   // (economy-g5-market-panel.md R1, R4)
        SaveVersion{67,
                    0x42D5'16BA'5D32'561AULL}, // TakeOut input reservations (economy-g5-market-panel.md D5)
        SaveVersion{68, 0xAE0E'DBC1'4604'8036ULL}, // House closed for worker (economy-g5-market-panel.md D9)
        SaveVersion{69, 0x931B'17BB'EA62'2506ULL}, // Store and barracks take-out flags (D5, D8)
        SaveVersion{70, 0x0C88'2E15'F107'771AULL}, // House woodcutterMode (P10)
        SaveVersion{71, 0xA310'94BB'E1EF'482EULL}, // World m_logisticsDirty (risk audit, logistics)
        SaveVersion{72, 0xC030'D02A'1C03'7D8CULL}, // Fingerprint covers projectiles, id lists, empty tasks
        SaveVersion{73, 0x75AC'DEF7'9796'2D1BULL}, // No departTick or group lanes (ADR-0012 rules removed)
        SaveVersion{74, 0x7C9A'D884'5FA7'7F87ULL}, // No pruneGrace (#22 reverted to KaM Remake)
        SaveVersion{75, 0x4AAD'DC3B'CE8A'40E7ULL}, // No MemberOrderTask traded (#28 reverted to KaM Remake)
        SaveVersion{76, 0xB0EE'4349'9E18'F1FAULL}, // World m_pending command queue (ADR-0024)
        SaveVersion{77, 0xB309'0C99'C09A'F4FAULL}, // World m_unlockRules (ADR-0026)
        SaveVersion{78, 0x3FA9'EAE1'194C'4BDAULL}, // World m_goals and m_outcomes (ADR-0025)
        SaveVersion{79, 0x072B'0CFC'DD1B'13F2ULL}, // HandStats result-row counters (ADR-0025 G5)
        SaveVersion{80, 0x4500'4B5F'5400'3D97ULL}, // waresProduced and the chart history (ADR-0025 G6)
        SaveVersion{81, 0x5A46'8F7B'0053'A5ECULL}, // FogState (ADR-0029 S1)
        SaveVersion{82,
                    0xA616'174F'6A30'303DULL}, // FogState per hand, no fog groups (directed alliance sharing)
        SaveVersion{83, 0xCCAF'8C98'756D'6E97ULL}, // FogState seenHouses records (ADR-0029 S6)
        SaveVersion{84, 0x7D5A'7B7C'59BE'E8F5ULL}, // FogState seenTiles memory (ADR-0029 S9a)
        SaveVersion{85, 0xE2D9'9D3B'BAC1'F770ULL}, // FogState seenVertices memory (ADR-0029 S9b)
        SaveVersion{86, 0x86EE'F861'E96B'C445ULL}, // mission events and message logs (ADR-0031 E2)
        SaveVersion{87, 0xEA4B'DB46'EA38'582FULL}, // event actions walk and attackHouse (ADR-0031 E4a)
        SaveVersion{88, 0x8226'7357'BEFF'B0EFULL}, // Group hungerTimer (B-039a)
        SaveVersion{89, 0x9ABC'3B23'7B69'E3D1ULL}, // FogState knowsAll (ADR-0030 S3f)
        SaveVersion{90, 0x7EAE'8099'EB18'B8D2ULL}, // event filter attacked, actions halt and attackUnit (E5b)
        SaveVersion{91, 0xA6CE'CEEE'B664'4582ULL}, // OrderGroupFeed hungryOnly (enemy-ai S4c)
        SaveVersion{92, 0x0890'6CE3'928F'792BULL}, // DefeatHand command (8.2a)
        SaveVersion{93, 0x0056'B746'F021'A20FULL}, // HandLeft (was DefeatHand) and Surrender commands (8.2r1)
        SaveVersion{94, 0x7A5D'DE30'2DCC'939CULL}, // World m_absentHands and HandAbsent command (8.9j-a)
        SaveVersion{95, 0x7990'0D30'B2EA'E504ULL}, // Terrain ground and target per vertex
        SaveVersion{96, 0x26CA'6784'739A'4008ULL}, // World unit and trade locks per hand
        SaveVersion{97, 0xA497'2E2D'353B'ACCDULL}, // Terrain road owner per tile
        SaveVersion{98, 0x1270'997B'8F73'2DCFULL}, // command indices without the terrain edits
    };
}

TEST_CASE("A road's owner is saved and part of the state hash", "[sim][save]") {
    World original = fixtureWorld();
    original.terrainState().setOverlay(1, 1, kr::sim::TileOverlay::Road);
    original.commitTerrainEdits();
    const std::uint64_t neutral = stateHash(original);
    original.terrainState().setRoadOwner(1, 1, 3);
    CHECK(stateHash(original) != neutral);

    const auto bytes = kr::sim::saveWorld(original);
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(bytes, loaded) == ReadError::None);
    CHECK(loaded.terrain().roadOwnerAt(1, 1) == 3);
    CHECK(stateHash(loaded) == stateHash(original));
}

TEST_CASE("An AI hand's fog knowledge flag is saved and part of the state hash", "[sim][save][fog]") {
    World original = fixtureWorld();
    const std::uint64_t unflagged = stateHash(original);
    original.setFogKnowsAll(1, true);
    CHECK(stateHash(original) != unflagged);

    const auto bytes = kr::sim::saveWorld(original);
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(bytes, loaded) == ReadError::None);
    CHECK(loaded.fog().knowsAll(1));
    CHECK_FALSE(loaded.fog().knowsAll(0)); // hand 1 sees 0 as Ally, and the flag is not shared
    CHECK(stateHash(loaded) == stateHash(original));
    CHECK(kr::sim::saveWorld(loaded) == bytes);
}

TEST_CASE("A felled tree's pending stump and a planted tree survive a round trip (economy-g1-production T6)",
          "[sim][save]") {
    Terrain terrain(16, 16);
    // The storehouse at (6, 6) has its entrance in row 6; tile SE of it and one far from any house.
    const std::int32_t entranceX = 6 + houseTypes().types[0].entranceOffsetX();
    terrain.setTileObject(entranceX + 1, 7, 90);
    terrain.setTileObject(10, 2, 100);
    World original = makeWorld(std::move(terrain));
    REQUIRE_FALSE(original.insertBuiltHouse(0, 0, 6, 6).empty());
    original.tick();

    CHECK_FALSE(original.fellTree({0, 0}));
    REQUIRE(original.fellTree({entranceX + 1, 7}));
    REQUIRE(original.fellTree({10, 2}));
    CHECK_FALSE(original.fellTree({10, 2})); // a stump is no tree
    REQUIRE(original.plantTree({1, 1}, 97));
    CHECK_FALSE(original.plantTree({1, 1}, 88)); // the tile holds a tree
    CHECK_FALSE(original.plantTree({2, 1}, 98)); // no sapling
    REQUIRE(original.lastEvents().size() == 2);
    CHECK(std::get<kr::sim::TreeFelled>(original.lastEvents()[1]) == kr::sim::TreeFelled{{10, 2}, 101});
    CHECK(original.terrain().objectAt(entranceX + 1, 7) == 37);
    CHECK(original.terrain().objectAt(1, 1) == 97);

    const auto bytes = kr::sim::saveWorld(original);
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(bytes, loaded) == ReadError::None);
    CHECK(stateHash(loaded) == stateHash(original));
    CHECK(kr::sim::saveWorld(loaded) == bytes);

    // Felled after tick 1, so the 5-frame falls end in tick 1 + 4 (economy-trees §2.2).
    while (loaded.tickCount() < 4) {
        original.tick();
        loaded.tick();
    }
    CHECK(loaded.terrain().objectAt(entranceX + 1, 7) == 37);
    while (loaded.tickCount() < 210) {
        original.tick();
        loaded.tick();
        if (loaded.tickCount() == 5) {
            CHECK(loaded.terrain().objectAt(entranceX + 1, 7) == kr::sim::Terrain::kNoObject);
            CHECK(loaded.terrain().objectAt(10, 2) == 41);
        }
    }
    CHECK(stateHash(loaded) == stateHash(original));
    using kr::sim::TreeAge;
    // Tile 17 grew once, in tick 17.
    CHECK(std::vector<TreeAge>(loaded.trees().begin(), loaded.trees().end()) ==
          std::vector<TreeAge>{{17, 2}});
}

TEST_CASE("Growing trees are saved, loaded and grow the same after a load (economy-g1-production T7-T9)",
          "[sim][save]") {
    // Each stage of the map takes its age (T8); 90 is age3 and full of species 0, so it is full.
    Terrain terrain(16, 16);
    terrain.setTileObject(1, 0, 88); // age1: 1
    terrain.setTileObject(2, 0, 89); // age2: 12
    terrain.setTileObject(3, 0, 90); // full: 40
    terrain.setTileObject(4, 0, 99); // age3 of species 1: 25
    World original = makeWorld(std::move(terrain));
    using kr::sim::TreeAge;
    const std::vector<TreeAge> start{{1, 1}, {2, 12}, {3, 40}, {4, 25}};
    CHECK(std::vector<TreeAge>(original.trees().begin(), original.trees().end()) == start);

    // Tile i grows in ticks i, i + 200, ...: 10 steps by tick 2000, 15 by tick 3000.
    while (original.tickCount() < 2000) {
        original.tick();
    }
    const auto bytes = kr::sim::saveWorld(original);
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(bytes, loaded) == ReadError::None);
    CHECK(stateHash(loaded) == stateHash(original));
    CHECK(kr::sim::saveWorld(loaded) == bytes);

    while (original.tickCount() < 3000) {
        original.tick();
        loaded.tick();
    }
    CHECK(stateHash(loaded) == stateHash(original));
    const std::vector<TreeAge> end{{1, 16}, {2, 27}, {3, 40}, {4, 40}};
    CHECK(std::vector<TreeAge>(loaded.trees().begin(), loaded.trees().end()) == end);
    // Stages change at ages 12, 25 and 40 (T7).
    CHECK(loaded.terrain().objectAt(1, 0) == 89);
    CHECK(loaded.terrain().objectAt(2, 0) == 90);
    CHECK(loaded.terrain().objectAt(3, 0) == 90);
    CHECK(loaded.terrain().objectAt(4, 0) == 100);
}

TEST_CASE("Fields placed between ticks close the tiles before a tick reads them, the same after a save",
          "[sim][save]") {
    // A load rebuilds the passability with every field, so the live world must not run a tick on a cache
    // that lacks the fields placed since the last one: a wolf hemmed in by them would step out live only.
    using kr::sim::Passability;
    const auto makeFieldWorld = [] {
        return World(Terrain(16, 16), kSeed, houseTypes(), unitDefinitions(), passabilityRules(), treeRules(),
                     std::vector<kr::data::HouseEconomy>{}, fieldStages());
    };
    // Every tick of the wolf's first stay and first steps, so one save falls just before a step.
    for (std::uint32_t saveTick = 0; saveTick < 24; ++saveTick) {
        CAPTURE(saveTick);
        World original = makeFieldWorld();
        const EntityId<kr::sim::Unit> wolf =
            original.insertUnit(kWolf, kr::sim::kNatureOwner, {8, 8}, Direction::S, 0);
        REQUIRE_FALSE(wolf.empty());
        while (original.tickCount() < saveTick) {
            original.tick();
        }
        const TilePos at = original.units().get(wolf)->tile;
        TilePos field{};
        for (std::int32_t code = 0; code < kr::sim::kDirectionCount; ++code) {
            field = kr::sim::neighbour(at, static_cast<Direction>(code));
            REQUIRE(original.placeField(field, kr::sim::FieldKind::Corn, 0, false));
        }
        const auto bytes = kr::sim::saveWorld(original);
        World loaded = makeFieldWorld();
        REQUIRE(kr::sim::loadWorld(bytes, loaded) == ReadError::None);
        CHECK_FALSE(loaded.passability().passable(field.x, field.y, Passability::Wolf));
        if (saveTick == 0) {
            // Setup ends with finishSetup(), so what reads the world before tick 1 sees the fields too.
            original.finishSetup();
            CHECK_FALSE(original.passability().passable(field.x, field.y, Passability::Wolf));
        }
        while (original.tickCount() < saveTick + 40) {
            original.tick();
            loaded.tick();
            REQUIRE(stateHash(loaded) == stateHash(original));
        }
    }
}

TEST_CASE("Both terrain setup windows preserve the tick-zero world bytes", "[sim][save][terrain]") {
    // Both setup windows give this same archive, recorded with world save version 98. A mismatch means the
    // bytes of a setup world changed; replace the file only for an intended change, never to make a refactor
    // pass. On a version bump, write the bytes before finishSetup() once from a temporary dump and confirm
    // that they differ from the old file only by the format change.
    const auto path = std::filesystem::path(KR_TEST_SAVES_DIR) / "terrain_setup_v98.bin";
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    INFO(path);
    REQUIRE(input);
    const auto size = input.tellg();
    REQUIRE(size > 0);
    std::vector<std::byte> baseline(static_cast<std::size_t>(size));
    input.seekg(0);
    REQUIRE(input.read(reinterpret_cast<char*>(baseline.data()), static_cast<std::streamsize>(size)));
    const auto compare = [&](const std::vector<std::byte>& bytes) {
        REQUIRE(bytes.size() == baseline.size());
        const auto firstDifference = std::ranges::mismatch(baseline, bytes).in1;
        INFO("First differing byte offset " << (firstDifference - baseline.begin()));
        REQUIRE(firstDifference == baseline.end());
    };

    World world = terrainSetupWorld();
    const TilePos corn{1, 1};
    REQUIRE(world.passability().passable(corn.x, corn.y, kr::sim::Passability::Wolf));
    REQUIRE(world.placeField(corn, kr::sim::FieldKind::Corn, 0, false));
    REQUIRE(world.placeField({2, 1}, kr::sim::FieldKind::Wine, 255, false));
    CHECK(world.passability().passable(corn.x, corn.y, kr::sim::Passability::Wolf));
    REQUIRE(world.tickCount() == 0);
    {
        INFO("Before finishSetup");
        compare(kr::sim::saveWorld(world));
    }
    world.finishSetup();
    CHECK_FALSE(world.passability().passable(corn.x, corn.y, kr::sim::Passability::Wolf));
    REQUIRE(world.tickCount() == 0);
    INFO("After finishSetup");
    compare(kr::sim::saveWorld(world));
}

TEST_CASE("Replacing a ripe field marks logistics even when the field is unchanged", "[sim][save][terrain]") {
    World world = terrainSetupWorld();
    const TilePos tile{1, 1};
    REQUIRE(world.placeField(tile, kr::sim::FieldKind::Wine, 255, false));
    world.tick();
    const auto field = world.fieldAt(tile);
    const auto object = world.terrain().objectAt(tile.x, tile.y);
    const auto hash = stateHash(world);
    auto before = kr::sim::saveWorld(world);
    const auto [offset, beforePending] = savedLogisticsFlag(before, 1);
    REQUIRE_FALSE(beforePending);

    REQUIRE(world.placeField(tile, kr::sim::FieldKind::Wine, 255, false));
    CHECK(world.fieldAt(tile) == field);
    CHECK(world.terrain().objectAt(tile.x, tile.y) == object);
    CHECK(stateHash(world) != hash);
    const auto after = kr::sim::saveWorld(world);
    CHECK(savedLogisticsFlag(after, 1) == std::pair{offset, true});
    before[offset] = std::byte{1};
    CHECK(after == before);
    // Settling the writes must hand the pending mark over to the saved flag.
    world.finishSetup();
    CHECK(kr::sim::saveWorld(world) == after);

    world.tick();
    CHECK(world.lastTerrainDirty().mask == kr::sim::TerrainDirtyMask::Field);
}

TEST_CASE("A rejected field probe leaves the settled footprint intact", "[sim][save][terrain]") {
    World world = terrainSetupWorld();
    REQUIRE_FALSE(world.insertBuiltHouse(0, 0, 4, 4).empty());
    world.tick();
    const TilePos tile{3, 3};
    REQUIRE(world.terrain().lockAt(tile.x, tile.y) == kr::sim::TileLock::House);
    const auto hash = stateHash(world);
    const auto object = world.terrain().objectAt(tile.x, tile.y);
    REQUIRE(object != fieldStages().wine.back().object);
    const auto flags = world.passability().flagsAt(tile.x, tile.y);
    REQUIRE_FALSE(savedLogisticsFlag(kr::sim::saveWorld(world), 1).second);

    REQUIRE_FALSE(world.placeField(tile, kr::sim::FieldKind::Wine, 255, false));
    CHECK(world.terrain().objectAt(tile.x, tile.y) == object);
    CHECK(world.passability().flagsAt(tile.x, tile.y) == flags);
    CHECK(stateHash(world) == hash);
    world.tick();
    CHECK(world.lastTerrainDirty().empty());
}

TEST_CASE("saveWorld and loadWorld give the same state and bytes", "[sim][save]") {
    const World original = fixtureWorld();
    const auto bytes = kr::sim::saveWorld(original);

    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(bytes, loaded) == ReadError::None);
    CHECK(stateHash(loaded) == stateHash(original));
    CHECK(kr::sim::saveWorld(loaded) == bytes);
    CHECK(loaded.alliance(1, 0) == kr::sim::Alliance::Ally);
    CHECK(loaded.alliance(0, 1) == kr::sim::Alliance::Enemy);
}

TEST_CASE("A world saved between destroyHouse and the sweep loads and ticks the same (B-026)",
          "[sim][save]") {
    World original = makeWorld();
    const EntityId<kr::sim::House> house = original.insertBuiltHouse(0, 0, 14, 14);
    REQUIRE_FALSE(house.empty());
    original.tick();
    original.destroyHouse(house, 0); // outside tick(): the house stays Dying until the next sweep

    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(original), loaded) == ReadError::None);
    CHECK(stateHash(loaded) == stateHash(original));
    loaded.tick();
    original.tick();
    CHECK(stateHash(loaded) == stateHash(original));
}

TEST_CASE("Queued commands are saved, hashed and applied in their order after a load (ADR-0024)",
          "[sim][save]") {
    World world = makeWorld();
    const std::vector<World::MemberPlacement> members{
        {kSoldier, {7, 12}, 100}, {kSoldier, {8, 12}, 101}, {kSoldier, {9, 12}, 102}};
    const EntityId<Group> group = world.insertGroup(0, Direction::N, 3, members);
    REQUIRE_FALSE(group.empty());
    world.tick();
    const std::uint64_t idle = stateHash(world);
    // Two hands interleaved; within hand 0 the halt after the walk is what decides the outcome.
    world.enqueue(0, kr::sim::OrderGroupWalk{.group = group, .tile = {16, 12}, .direction = Direction::E});
    world.enqueue(1, kr::sim::PlaceHousePlan{.type = 0, .x = 6, .y = 6});
    world.enqueue(kr::sim::HandLeft{.target = 2}); // hand-less
    world.enqueue(0, kr::sim::OrderGroupHalt{.group = group});
    world.enqueue(1, kr::sim::SchoolMove{.house = {}, .from = 3, .to = 3}); // dropped at apply, still saved
    CHECK(stateHash(world) != idle);

    const auto bytes = kr::sim::saveWorld(world);
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(bytes, loaded) == ReadError::None);
    CHECK(stateHash(loaded) == stateHash(world));
    CHECK(kr::sim::saveWorld(loaded) == bytes);

    for (int i = 0; i < 5; ++i) {
        world.tick();
        loaded.tick();
    }
    CHECK(stateHash(loaded) == stateHash(world));
    CHECK(loaded.groups().get(group)->order == world.groups().get(group)->order);
}

TEST_CASE("An attack order marches on the target's next tile and survives a round trip (ADR-0011 pkt 12)",
          "[sim][save]") {
    World world = withMapExplored(makeWorld());
    const std::vector<World::MemberPlacement> members{
        {kSoldier, {7, 12}, 100}, {kSoldier, {8, 12}, 101}, {kSoldier, {9, 12}, 102}};
    const EntityId<Group> group = world.insertGroup(0, Direction::N, 3, members);
    const EntityId<kr::sim::Unit> enemy = world.insertUnit(kSoldier, 1, {8, 4}, Direction::S, kFedCondition);
    REQUIRE_FALSE(enemy.empty());
    world.tick();
    REQUIRE(world.orderGroupAttackUnit(group, enemy, OrderSource::Player));
    const kr::sim::Group& attacking = *world.groups().get(group);
    const TilePos next = world.units().get(enemy)->next;
    CHECK(attacking.order == kr::sim::GroupOrder::AttackUnit);
    CHECK(attacking.orderTile == next);
    CHECK(attacking.targetUnit == enemy);
    CHECK_FALSE(attacking.orderFacing);
    const auto& leaderOrder =
        std::get<kr::sim::MemberOrderTask>(world.units().get(attacking.members[0])->task);
    CHECK(leaderOrder.orderTile == next);
    CHECK(leaderOrder.attackingUnit == enemy);
    world.tick();

    const auto bytes = kr::sim::saveWorld(world);
    World loaded = withMapExplored(makeWorld());
    REQUIRE(kr::sim::loadWorld(bytes, loaded) == ReadError::None);
    CHECK(stateHash(loaded) == stateHash(world));
    CHECK(kr::sim::saveWorld(loaded) == bytes);
    CHECK(loaded.groups().get(group)->targetUnit == enemy);
    // The targets are part of the hash.
    World other = withMapExplored(makeWorld());
    REQUIRE(kr::sim::loadWorld(bytes, other) == ReadError::None);
    REQUIRE(other.orderGroupHalt(group));
    CHECK(stateHash(other) != stateHash(loaded));
}

TEST_CASE("The alliances are hashed and a hand's own enemy bit is rejected", "[sim][save]") {
    const World original = makeWorld();
    World allied = makeWorld();
    allied.setAlliance(0, 1, kr::sim::Alliance::Ally);
    CHECK(stateHash(allied) != stateHash(original));

    // Hand 0's row is the only difference, so the first differing byte holds its bit 1; bit 0 shares it.
    const auto bytes = kr::sim::saveWorld(original);
    const auto alliedBytes = kr::sim::saveWorld(allied);
    REQUIRE(bytes.size() == alliedBytes.size());
    std::size_t row = 0;
    while (row < bytes.size() && bytes[row] == alliedBytes[row]) {
        ++row;
    }
    REQUIRE(row < bytes.size());
    REQUIRE((bytes[row] ^ alliedBytes[row]) == std::byte{0b10});

    auto selfEnemy = bytes;
    selfEnemy[row] |= std::byte{0b1};
    World target = makeWorld();
    const std::uint64_t before = stateHash(target);
    CHECK(kr::sim::loadWorld(selfEnemy, target) == ReadError::InvalidValue);
    CHECK(stateHash(target) == before);

    // Bit 27 is the first one past the 27 hands (u32 little-endian row, so bit 27 is bit 3 of byte 3).
    auto unknownHand = bytes;
    unknownHand[row + 3] |= std::byte{0b1000};
    World target2 = makeWorld();
    const std::uint64_t before2 = stateHash(target2);
    CHECK(kr::sim::loadWorld(unknownHand, target2) == ReadError::InvalidValue);
    CHECK(stateHash(target2) == before2);
}

TEST_CASE("The house locks are saved and hashed and an unknown mode or type bit is rejected (K1)",
          "[sim][save]") {
    const World original = makeWorld();
    World blocked = makeWorld();
    blocked.setHouseLock(0, 0, kr::sim::HouseLock::Blocked);
    CHECK(stateHash(blocked) != stateHash(original));
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(blocked), loaded) == ReadError::None);
    CHECK_FALSE(loaded.houseUnlocked(0, 0));
    CHECK(loaded.houseUnlocked(1, 0));
    CHECK(stateHash(loaded) == stateHash(blocked));

    // Hand 0's mode of type 0 is the only difference; the u32 of its unlocked bits comes right before it.
    const auto bytes = kr::sim::saveWorld(original);
    const auto blockedBytes = kr::sim::saveWorld(blocked);
    REQUIRE(bytes.size() == blockedBytes.size());
    std::size_t mode = 0;
    while (mode < bytes.size() && bytes[mode] == blockedBytes[mode]) {
        ++mode;
    }
    REQUIRE(mode < bytes.size());
    REQUIRE(blockedBytes[mode] == std::byte{1});

    auto unknownMode = bytes;
    unknownMode[mode] = std::byte{3};
    World target = makeWorld();
    const std::uint64_t before = stateHash(target);
    CHECK(kr::sim::loadWorld(unknownMode, target) == ReadError::InvalidValue);
    CHECK(stateHash(target) == before);
    auto unknownType = bytes; // bit 1: the table has one type
    unknownType[mode - 4] |= std::byte{0b10};
    CHECK(kr::sim::loadWorld(unknownType, target) == ReadError::InvalidValue);
}

TEST_CASE("The unlock rules are saved and hashed and a rule for an unknown type is rejected (ADR-0026)",
          "[sim][save]") {
    const World original = makeWorld();
    World ruled = makeWorld();
    ruled.setUnlockRule(0, 0, 0, kr::sim::HouseLock::Granted);
    CHECK(stateHash(ruled) != stateHash(original));
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(ruled), loaded) == ReadError::None);
    CHECK(stateHash(loaded) == stateHash(ruled));
    // The loaded rule still fires: completing a house of type 0 grants the blocked type 0.
    loaded.setHouseLock(0, 0, kr::sim::HouseLock::Blocked);
    REQUIRE_FALSE(loaded.insertBuiltHouse(0, 0, 14, 14).empty());
    CHECK(loaded.houseLock(0, 0) == kr::sim::HouseLock::Granted);

    // Hand 0's granted mask of type 0 is the only difference (u32 little-endian, bit 0 in its first byte).
    const auto bytes = kr::sim::saveWorld(original);
    const auto ruledBytes = kr::sim::saveWorld(ruled);
    REQUIRE(bytes.size() == ruledBytes.size());
    std::size_t mask = 0;
    while (mask < bytes.size() && bytes[mask] == ruledBytes[mask]) {
        ++mask;
    }
    REQUIRE(mask < bytes.size());
    REQUIRE(ruledBytes[mask] == std::byte{1});
    auto unknownType = ruledBytes; // bit 1: the table has one type
    unknownType[mask] |= std::byte{0b10};
    World target = makeWorld();
    const std::uint64_t before = stateHash(target);
    CHECK(kr::sim::loadWorld(unknownType, target) == ReadError::InvalidValue);
    CHECK(stateHash(target) == before);
    auto pastTable = ruledBytes; // the default mask of type 1, past the one-type table
    pastTable[mask + 8 + 4] |= std::byte{0b1};
    CHECK(kr::sim::loadWorld(pastTable, target) == ReadError::InvalidValue);
}

TEST_CASE("Goals and hand outcomes are saved, loaded and hashed (ADR-0025)", "[sim][save]") {
    using kr::sim::HandOutcome;
    World goalless = makeWorld();
    World world = makeWorld();
    REQUIRE_FALSE(goalless.insertBuiltHouse(0, 0, 14, 14).empty());
    REQUIRE_FALSE(world.insertBuiltHouse(0, 0, 14, 14).empty());
    CHECK_FALSE(world.setGoals(0, {{.kind = kr::sim::GoalKind::Survive, .nodes = {}}})); // no root node
    REQUIRE(world.setGoals(0, {survivingGoal()}));
    REQUIRE(world.setGoals(1, {defeatGoal()}));
    CHECK(stateHash(world) != stateHash(goalless));

    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(world), loaded) == ReadError::None);
    CHECK(stateHash(loaded) == stateHash(world));
    REQUIRE(loaded.goals(1).size() == 1);
    CHECK(loaded.goals(1)[0] == defeatGoal());

    // Hand 0 has its store but no soldier: it plays on, and hand 1 wins in the first tick, in both copies.
    world.tick();
    loaded.tick();
    CHECK(world.handOutcome(0) == HandOutcome::Playing);
    CHECK(world.handOutcome(1) == HandOutcome::Won);
    CHECK(std::ranges::count(world.lastEvents(), kr::sim::WorldEvent{kr::sim::HandWon{1}}) == 1);
    CHECK(stateHash(loaded) == stateHash(world));

    World decided = makeWorld();
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(world), decided) == ReadError::None);
    CHECK(decided.handOutcome(1) == HandOutcome::Won);
    CHECK(stateHash(decided) == stateHash(world));
    decided.tick(); // a decided hand is not judged again
    CHECK(std::ranges::count(decided.lastEvents(), kr::sim::WorldEvent{kr::sim::HandWon{1}}) == 0);
}

TEST_CASE("An absent hand is saved, loaded and hashed, and the same commands give the same state",
          "[sim][save]") {
    const auto absentWorld = [] {
        World world = makeWorld();
        REQUIRE_FALSE(world.insertBuiltHouse(0, 0, 14, 14).empty());
        world.setHandController(2, kr::sim::HandController::Ai);
        world.enqueue(kr::sim::HandAbsent{.target = 1});
        world.enqueue(kr::sim::HandAbsent{.target = 2});   // an AI hand is never absent
        world.enqueue(kr::sim::HandAbsent{.target = 200}); // no such hand
        world.tick();
        return world;
    };
    World world = absentWorld();
    CHECK(world.handAbsent(1));
    CHECK_FALSE(world.handAbsent(0));
    CHECK_FALSE(world.handAbsent(2));
    CHECK_FALSE(world.handAbsent(200));

    World present = makeWorld();
    REQUIRE_FALSE(present.insertBuiltHouse(0, 0, 14, 14).empty());
    present.setHandController(2, kr::sim::HandController::Ai);
    present.tick();
    CHECK(stateHash(world) != stateHash(present));

    World twin = absentWorld();
    CHECK(stateHash(twin) == stateHash(world));

    const auto bytes = kr::sim::saveWorld(world);
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(bytes, loaded) == ReadError::None);
    CHECK(loaded.handAbsent(1));
    CHECK_FALSE(loaded.handAbsent(2));
    CHECK(stateHash(loaded) == stateHash(world));
    CHECK(kr::sim::saveWorld(loaded) == bytes);
    for (int tick = 0; tick < 5; ++tick) {
        world.tick();
        loaded.tick();
    }
    CHECK(loaded.handAbsent(1));
    CHECK(stateHash(loaded) == stateHash(world));
}

TEST_CASE(
    "Mission events and message logs are saved, loaded and hashed; a log with no fired message behind it "
    "is rejected (ADR-0031)",
    "[sim][save]") {
    using kr::sim::MissionEvent;
    const auto messageFrom = [](std::uint32_t tick, std::uint8_t hand, std::uint16_t text) {
        MissionEvent event;
        event.when.push_back(
            {.kind = kr::sim::ConditionKind::Time, .op = kr::sim::CompareOp::AtLeast, .value = tick});
        event.actions.emplace_back(kr::sim::MessageAction{.hand = hand, .text = text});
        return event;
    };
    const std::vector<MissionEvent> events{messageFrom(3, 0, 7), messageFrom(20, 1, 9)};
    World eventless = makeWorld();
    World world = makeWorld();
    CHECK_FALSE(world.setMissionEvents({MissionEvent{}})); // no action
    REQUIRE(world.setMissionEvents(events));
    CHECK(stateHash(world) != stateHash(eventless));
    while (world.tickCount() < 10) {
        world.tick();
    }
    const std::vector<kr::sim::MessageLogEntry> delivered(world.messageLog(0).begin(),
                                                          world.messageLog(0).end());
    REQUIRE(delivered.size() == 1);
    CHECK(delivered[0].text == 7);
    CHECK(world.messageLog(1).empty());

    // One event fired and one pending: both copies deliver the second in the same tick.
    const std::vector<std::byte> bytes = kr::sim::saveWorld(world);
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(bytes, loaded) == ReadError::None);
    CHECK(stateHash(loaded) == stateHash(world));
    CHECK(std::ranges::equal(loaded.messageLog(0), delivered));
    while (world.tickCount() < 25) {
        world.tick();
        loaded.tick();
    }
    REQUIRE(world.messageLog(1).size() == 1);
    CHECK(std::ranges::equal(loaded.messageLog(1), world.messageLog(1)));
    CHECK(stateHash(loaded) == stateHash(world));

    // The same block with the first event pending holds a log entry no fired message wrote.
    kr::sim::EventState saved;
    saved.events = events;
    saved.events[0].fired = true;
    saved.logs[0] = delivered;
    kr::sim::EventState unfired = saved;
    unfired.events[0].fired = false;
    std::vector<std::byte> broken = bytes;
    replaceOnce(broken, eventStateRecord(saved), eventStateRecord(unfired));
    World target = makeWorld();
    const std::uint64_t before = stateHash(target);
    CHECK(kr::sim::loadWorld(broken, target) == ReadError::InvalidValue);
    CHECK(stateHash(target) == before);
}

TEST_CASE("Group actions of mission events are saved, loaded and hashed; an absent group skips them",
          "[sim][save]") {
    using kr::sim::MissionEvent;
    const auto groupEvent = [](std::uint32_t tick, std::optional<kr::sim::Direction> facing) {
        MissionEvent event;
        event.when.push_back(
            {.kind = kr::sim::ConditionKind::Time, .op = kr::sim::CompareOp::AtLeast, .value = tick});
        const EntityId<kr::sim::Group> group{.slot = 3, .generation = 2};
        event.actions.emplace_back(
            kr::sim::GroupWalkAction{{.group = group, .tile = {5, 6}, .direction = facing}});
        event.actions.emplace_back(kr::sim::GroupAttackHouseAction{.group = group, .house = {7, 8}});
        return event;
    };
    World world = makeWorld();
    REQUIRE(world.setMissionEvents({groupEvent(2, kr::sim::Direction::S), groupEvent(20, std::nullopt)}));
    World turned = makeWorld();
    REQUIRE(turned.setMissionEvents({groupEvent(2, kr::sim::Direction::N), groupEvent(20, std::nullopt)}));
    CHECK(stateHash(world) != stateHash(turned));

    while (world.tickCount() < 5) {
        world.tick(); // the first event fires with no such group: skipped, nothing else changes
    }
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(world), loaded) == ReadError::None);
    CHECK(stateHash(loaded) == stateHash(world));
    while (world.tickCount() < 25) {
        world.tick();
        loaded.tick();
    }
    CHECK(stateHash(loaded) == stateHash(world));
}

TEST_CASE("An attacked filter with halt and attackUnit is saved, loaded and hashed; a malformed one is "
          "rejected (ADR-0031 E5b)",
          "[sim][save]") {
    using kr::sim::EventFilter;
    using kr::sim::EventFilterKind;
    using kr::sim::MissionEvent;
    const auto attackedEvent = [](EventFilter on) {
        MissionEvent event;
        event.when.push_back({.kind = kr::sim::ConditionKind::Time, .op = kr::sim::CompareOp::AtLeast});
        event.on = on;
        const EntityId<kr::sim::Group> group{.slot = 3, .generation = 2};
        event.actions.emplace_back(kr::sim::GroupHaltAction{.group = group});
        event.actions.emplace_back(kr::sim::GroupAttackUnitAction{.group = group});
        return event;
    };
    const EventFilter onFourByZero{.kind = EventFilterKind::Attacked, .hand = 4, .by = 0};
    World world = makeWorld();
    REQUIRE(world.setMissionEvents({attackedEvent(onFourByZero)}));
    World other = makeWorld();
    REQUIRE(other.setMissionEvents({attackedEvent({.kind = EventFilterKind::Attacked, .hand = 4, .by = 1})}));
    CHECK(stateHash(world) != stateHash(other));

    CHECK_FALSE(world.setMissionEvents({attackedEvent({})})); // attackUnit binds nothing
    CHECK_FALSE(
        world.setMissionEvents({attackedEvent({.kind = EventFilterKind::Attacked, .hand = 4, .by = 4})}));
    CHECK_FALSE(
        world.setMissionEvents({attackedEvent({.kind = EventFilterKind::Attacked,
                                               .hand = static_cast<std::uint8_t>(kr::sim::kMaxPlayers),
                                               .by = 0})}));
    CHECK_FALSE(world.setMissionEvents({attackedEvent({.kind = EventFilterKind::None, .hand = 4})}));

    while (world.tickCount() < 5) {
        world.tick(); // no unit is attacked: the event stays pending
    }
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(world), loaded) == ReadError::None);
    CHECK(stateHash(loaded) == stateHash(world));
}

TEST_CASE("A house's damage is saved, loaded and hashed", "[sim][save]") {
    World damaged = makeWorld();
    const EntityId<kr::sim::House> house = damaged.insertBuiltHouse(0, 0, 14, 14);
    REQUIRE_FALSE(house.empty());
    World intact = makeWorld();
    REQUIRE_FALSE(intact.insertBuiltHouse(0, 0, 14, 14).empty());
    damaged.damageHouse(house, 3, 1);
    CHECK(damaged.houses().get(house)->damage == 3);
    CHECK(stateHash(damaged) != stateHash(intact));

    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(damaged), loaded) == ReadError::None);
    CHECK(loaded.houses().get(house)->damage == 3);
    CHECK(stateHash(loaded) == stateHash(damaged));
}

TEST_CASE("A house's economy fields are saved, loaded and range-checked (economy-g1-production H1-H7)",
          "[sim][save]") {
    using kr::sim::House;
    using kr::sim::HouseWorkState;
    World world = makeWorld();
    const EntityId<House> id = world.insertBuiltHouse(0, 0, 14, 14);
    REQUIRE_FALSE(id.empty());
    const House& inserted = *world.houses().get(id);
    CHECK(inserted.unstaffedTicks == kr::sim::kHouseUnstaffedTicks);
    CHECK(inserted.workState == HouseWorkState::Empty);
    CHECK(inserted.worker.empty());
    CHECK(inserted.workAnimStart == 0); // a mission house counts from tick 0 (house-render.md §3.2)

    House house{.type = 2, .owner = 1, .x = 3, .y = 4, .damage = 5};
    house.wareIn = {1, 2, 3, 4};
    house.wareOut = {5, 6, 7, 8};
    house.openDemand = {1, 0, 2, 0};
    house.inTransitDemand = {0, 3, 0, 4};
    house.stock[0] = 9;
    house.stock[kr::sim::kWareCount - 1] = 300;
    house.worker = {.slot = 7, .generation = 2};
    house.workState = HouseWorkState::Work;
    house.workAnimStart = 70000;
    house.unstaffedTicks = 17;
    house.exhausted = kr::sim::HouseExhaustion::CannotCatch;
    house.order = {0, 999, 3, 0};
    house.lastOrderProduced = 4;
    house.orderCompletedShown = true;
    const auto load = [](const House& saved, House& loaded) {
        kr::core::BinaryWriter writer;
        kr::core::SaveArchive save(writer);
        House::visit(save, saved);
        kr::core::BinaryReader reader(writer.buffer());
        kr::core::LoadArchive archive(reader);
        House::visit(archive, loaded);
        return reader.error();
    };
    House loaded;
    REQUIRE(load(house, loaded) == ReadError::None);
    CHECK(loaded == house);

    House badState = house;
    badState.workState = static_cast<HouseWorkState>(3);
    CHECK(load(badState, loaded) == ReadError::InvalidValue);
    House badCounter = house;
    badCounter.unstaffedTicks = kr::sim::kHouseUnstaffedTicks + 1;
    CHECK(load(badCounter, loaded) == ReadError::InvalidValue);
    House badOrder = house; // O2: 0..999 per slot, lastOrderProduced 0..4
    badOrder.order[3] = 1000;
    CHECK(load(badOrder, loaded) == ReadError::InvalidValue);
    House badLast = house;
    badLast.lastOrderProduced = 5;
    CHECK(load(badLast, loaded) == ReadError::InvalidValue);
}

TEST_CASE("A market's state is saved, loaded and range-checked (economy-g5-market-panel M5)", "[sim][save]") {
    using kr::sim::House;
    House house{.type = 28, .owner = 2};
    house.stock[3] = 40;
    house.marketFrom = 3;
    house.marketTo = 27;
    house.marketAmount = kr::sim::kMaxMarketAmount;
    house.marketOut[27] = 65535;
    house.marketOutReserved[27] = 7;
    house.marketInFlight = kr::sim::kMaxMarketInFlight;
    const auto load = [](const House& saved, House& loaded) {
        kr::core::BinaryWriter writer;
        kr::core::SaveArchive save(writer);
        House::visit(save, saved);
        kr::core::BinaryReader reader(writer.buffer());
        kr::core::LoadArchive archive(reader);
        House::visit(archive, loaded);
        return reader.error();
    };
    House loaded;
    REQUIRE(load(house, loaded) == ReadError::None);
    CHECK(loaded == house);

    House badAmount = house;
    badAmount.marketAmount = kr::sim::kMaxMarketAmount + 1;
    CHECK(load(badAmount, loaded) == ReadError::InvalidValue);
    House sameWare = house; // M6: From and To differ
    sameWare.marketTo = 3;
    CHECK(load(sameWare, loaded) == ReadError::InvalidValue);
    House badWare = house;
    badWare.marketFrom = kr::sim::kWareCount;
    CHECK(load(badWare, loaded) == ReadError::InvalidValue);
    House amountWithoutPair = house; // M7: an amount only with both wares set
    amountWithoutPair.marketTo = kr::sim::kNoWare;
    CHECK(load(amountWithoutPair, loaded) == ReadError::InvalidValue);
    House overReserved = house; // L21: an Out reservation never exceeds Out
    overReserved.marketOutReserved[3] = 1;
    CHECK(load(overReserved, loaded) == ReadError::InvalidValue);
}

TEST_CASE("A house's delivery mode is saved, loaded and range-checked (economy-g5-market-panel D2)",
          "[sim][save]") {
    using kr::sim::DeliveryMode;
    using kr::sim::House;
    House house{.type = 11, .owner = 1};
    house.deliveryMode = DeliveryMode::Closed;
    house.pendingMode = DeliveryMode::Delivery;
    house.modeAt = 70000;
    const auto load = [](const House& saved, House& loaded) {
        kr::core::BinaryWriter writer;
        kr::core::SaveArchive save(writer);
        House::visit(save, saved);
        kr::core::BinaryReader reader(writer.buffer());
        kr::core::LoadArchive archive(reader);
        House::visit(archive, loaded);
        return reader.error();
    };
    House loaded;
    REQUIRE(load(house, loaded) == ReadError::None);
    CHECK(loaded == house);

    House badMode = house;
    badMode.pendingMode = static_cast<DeliveryMode>(3);
    CHECK(load(badMode, loaded) == ReadError::InvalidValue);
    House pendingWithoutTick = house; // a pending change always has its tick
    pendingWithoutTick.modeAt = 0;
    CHECK(load(pendingWithoutTick, loaded) == ReadError::InvalidValue);
}

TEST_CASE("A construction site is saved and hashed; load checks its footprint locks (ADR-0018 pkt 4-5)",
          "[sim][save]") {
    using kr::sim::BuildState;
    using kr::sim::House;
    using kr::sim::TileLock;
    World world = makeWorld();
    const EntityId<House> id = world.insertBuiltHouse(0, 0, 14, 14); // plan tiles x 12..14, y 12..14
    REQUIRE_FALSE(id.empty());
    const House done = *world.houses().get(id);
    CHECK(done.buildState == BuildState::Done);
    CHECK(done.progress == 0);
    CHECK_FALSE(done.entranceHadRoad);
    const std::vector<std::byte> saved = kr::sim::saveWorld(world);
    std::vector<std::byte> doneLocks;
    for (const std::uint8_t lock : world.terrain().locks()) {
        doneLocks.push_back(std::byte{lock});
    }
    // The save with the house in `state` and lock(x, y) on its plan tiles.
    const auto site = [&](BuildState state, auto lock) {
        House changed = done;
        changed.buildState = state;
        changed.progress = 75;
        changed.entranceHadRoad = true;
        std::vector<std::byte> locks = doneLocks;
        for (std::int32_t y = 12; y <= 14; ++y) {
            for (std::int32_t x = 12; x <= 14; ++x) {
                locks[world.terrain().tileIndex(x, y)] = std::byte{static_cast<std::uint8_t>(lock(x, y))};
            }
        }
        std::vector<std::byte> bytes = saved;
        replaceOnce(bytes, houseRecord(done), houseRecord(changed));
        replaceOnce(bytes, doneLocks, locks);
        if (state != BuildState::Done) { // a site counts as work in progress, not as a house
            const kr::sim::HandStats& stats = world.handStats(done.owner);
            kr::sim::HandStats siteStats = stats;
            kr::sim::HouseStats& counts = siteStats.houses[done.type];
            counts = {.quantity = 0, .wip = 1, .open = 0};
            replaceOnce(bytes, handStatsRecord(stats), handStatsRecord(siteStats));
        }
        return bytes;
    };
    const auto all = [](TileLock lock) { return [lock](std::int32_t, std::int32_t) { return lock; }; };
    const auto load = [](const std::vector<std::byte>& bytes) {
        World target = makeWorld();
        return kr::sim::loadWorld(bytes, target);
    };

    const auto wood = site(BuildState::Wood, all(TileLock::Digged));
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(wood, loaded) == ReadError::None);
    const House& loadedSite = *loaded.houses().get(id);
    CHECK(loadedSite.buildState == BuildState::Wood);
    CHECK(loadedSite.progress == 75);
    CHECK(loadedSite.entranceHadRoad);
    CHECK(kr::sim::saveWorld(loaded) == wood);
    CHECK(stateHash(loaded) != stateHash(world));
    CHECK(loaded.houseAt({13, 13}) == id);

    const auto partlyDug = [](std::int32_t x, std::int32_t y) {
        return x == 12 && y == 12 ? TileLock::Digged : TileLock::Fenced;
    };
    CHECK(load(site(BuildState::Fenced, partlyDug)) == ReadError::None);
    CHECK(load(site(BuildState::Fenced, all(TileLock::House))) == ReadError::InvalidValue);
    CHECK(load(site(BuildState::Wood, partlyDug)) == ReadError::InvalidValue);
    CHECK(load(site(BuildState::Stone, all(TileLock::House))) == ReadError::None);
    CHECK(load(site(BuildState::Done, [](std::int32_t x, std::int32_t y) {
              return x == 13 && y == 13 ? TileLock::Digged : TileLock::House;
          })) == ReadError::InvalidValue);

    // A Fenced tile outside every plan; a RoadWork or FieldWork lock no builder's field work holds.
    Terrain stray(16, 16);
    stray.setTileLock(2, 2, TileLock::Fenced);
    CHECK(load(kr::sim::saveWorld(makeWorld(stray))) == ReadError::InvalidValue);
    Terrain road(16, 16);
    road.setTileLock(2, 2, TileLock::RoadWork);
    CHECK(load(kr::sim::saveWorld(makeWorld(road))) == ReadError::InvalidValue);
    Terrain field(16, 16);
    field.setTileLock(3, 2, TileLock::FieldWork);
    CHECK(load(kr::sim::saveWorld(makeWorld(field))) == ReadError::InvalidValue);
}

TEST_CASE("Plans are saved, hashed and indexed again on load; a builder that is no unit is rejected "
          "(ADR-0018 pkt 3, 15)",
          "[sim][save]") {
    World world = withMapExplored(makeWorld());
    const EntityId<kr::sim::HousePlan> house = world.placeHousePlan(0, 0, 6, 6); // tiles x 4..6, y 4..6
    REQUIRE_FALSE(house.empty());
    REQUIRE_FALSE(world.addFieldPlan(1, {10, 10}, kr::sim::PlanKind::Corn).empty());
    const std::vector<std::byte> bytes = kr::sim::saveWorld(world);
    World loaded = withMapExplored(makeWorld());
    REQUIRE(kr::sim::loadWorld(bytes, loaded) == ReadError::None);
    CHECK(stateHash(loaded) == stateHash(world));
    CHECK(kr::sim::saveWorld(loaded) == bytes);
    for (const TilePos tile : {TilePos{5, 5}, TilePos{6, 6}, TilePos{10, 10}, TilePos{1, 1}}) {
        CHECK(std::ranges::equal(loaded.plansAt(tile), world.plansAt(tile)));
    }
    CHECK(loaded.plansAt({5, 5}).size() == 1);

    // The world has no units, so a plan naming a builder has no BuildTask at the other end.
    const kr::sim::HousePlan plan = *world.housePlans().get(house);
    kr::sim::HousePlan built = plan;
    built.builder = EntityId<kr::sim::Unit>{.slot = 0, .generation = 1};
    std::vector<std::byte> broken = bytes;
    replaceOnce(broken, housePlanRecord(plan), housePlanRecord(built));
    World target = withMapExplored(makeWorld());
    CHECK(kr::sim::loadWorld(broken, target) == ReadError::InvalidValue);
}

// Scenario files cannot express builders yet, so the builder link is tested on a world built by hand.
TEST_CASE("A builder walking to its plan is saved and loaded; a one-sided or shared link is rejected "
          "(ADR-0018 pkt 3, 8)",
          "[sim][save]") {
    using kr::sim::HousePlan;
    const auto builderWorld = [] {
        kr::sim::UnitDefinitions definitions = unitDefinitions();
        definitions.types.types[0].key = "builder";
        return withMapExplored(World(Terrain(16, 16), kSeed, houseTypes(), std::move(definitions),
                                     passabilityRules(), treeRules()));
    };
    World world = builderWorld();
    const EntityId<kr::sim::Unit> builder =
        world.insertUnit(kSoldier, 0, {12, 12}, Direction::S, kFedCondition);
    const EntityId<HousePlan> plan = world.placeHousePlan(0, 0, 6, 6);
    const EntityId<HousePlan> other = world.placeHousePlan(0, 0, 12, 6);
    REQUIRE(world.assignBuilder(builder, plan));
    world.tick();
    REQUIRE(std::holds_alternative<kr::sim::BuildTask>(world.units().get(builder)->task));
    REQUIRE(world.housePlans().get(plan)->builder == builder);

    const std::vector<std::byte> bytes = kr::sim::saveWorld(world);
    World loaded = builderWorld();
    REQUIRE(kr::sim::loadWorld(bytes, loaded) == ReadError::None);
    CHECK(stateHash(loaded) == stateHash(world));
    CHECK(kr::sim::saveWorld(loaded) == bytes);

    const auto load = [&](const HousePlan& from, const HousePlan& to) {
        std::vector<std::byte> broken = bytes;
        replaceOnce(broken, housePlanRecord(from), housePlanRecord(to));
        World target = builderWorld();
        return kr::sim::loadWorld(broken, target);
    };
    // The plan forgets its builder while the builder's task still targets it.
    HousePlan cleared = *world.housePlans().get(plan);
    cleared.builder = {};
    CHECK(load(*world.housePlans().get(plan), cleared) == ReadError::InvalidValue);
    // A second plan names the same builder.
    HousePlan shared = *world.housePlans().get(other);
    shared.builder = builder;
    CHECK(load(*world.housePlans().get(other), shared) == ReadError::InvalidValue);
}

TEST_CASE(
    "The field registry is saved and hashed; load checks order and the wine crop object (ADR-0018 pkt 10)",
    "[sim][save]") {
    using kr::sim::FieldEntry;
    using kr::sim::FieldKind;
    const auto fieldWorld = [](Terrain terrain) {
        return World(std::move(terrain), kSeed, houseTypes(), unitDefinitions(), passabilityRules(),
                     treeRules(), {}, fieldStages());
    };
    Terrain terrain(16, 16);
    terrain.setTileObject(5, 5, 55);
    World world = fieldWorld(terrain);
    REQUIRE(world.insertMissionField({5, 5}, FieldKind::Wine, 1));
    REQUIRE(world.insertMissionField({2, 2}, FieldKind::Corn, 0));
    REQUIRE(world.insertMissionField({2, 2}, FieldKind::Corn, 1));     // replaces the entry on its tile
    CHECK_FALSE(world.insertMissionField({6, 6}, FieldKind::Wine, 0)); // no crop object
    const std::vector<FieldEntry> expected{{.tile = 2 * 16 + 2, .kind = FieldKind::Corn, .age = 255},
                                           {.tile = 5 * 16 + 5, .kind = FieldKind::Wine, .age = 255}};
    REQUIRE(std::ranges::equal(world.fields(), expected));

    const std::vector<std::byte> saved = kr::sim::saveWorld(world);
    World loaded = fieldWorld(Terrain(1, 1));
    REQUIRE(kr::sim::loadWorld(saved, loaded) == ReadError::None);
    CHECK(std::ranges::equal(loaded.fields(), expected));
    CHECK(loaded.fieldAt({2, 2}) == expected[0]);
    CHECK(stateHash(loaded) == stateHash(world));
    CHECK(stateHash(loaded) != stateHash(fieldWorld(terrain)));

    // The bytes FieldEntry records take in a save: tile (u32 little-endian), kind, age, stubble.
    const auto record = [](const FieldEntry& entry) {
        std::vector<std::byte> bytes;
        for (int shift = 0; shift < 32; shift += 8) {
            bytes.push_back(static_cast<std::byte>((entry.tile >> shift) & 0xFFU));
        }
        bytes.push_back(static_cast<std::byte>(entry.kind));
        bytes.push_back(static_cast<std::byte>(entry.age));
        bytes.push_back(static_cast<std::byte>(entry.stubble ? 1 : 0));
        return bytes;
    };
    const auto concat = [](std::vector<std::byte> a, const std::vector<std::byte>& b) {
        a.insert(a.end(), b.begin(), b.end());
        return a;
    };
    const auto load = [&](const std::vector<std::byte>& bytes) {
        World target = fieldWorld(Terrain(1, 1));
        return kr::sim::loadWorld(bytes, target);
    };
    std::vector<std::byte> unsorted = saved;
    replaceOnce(unsorted, concat(record(expected[0]), record(expected[1])),
                concat(record(expected[1]), record(expected[0])));
    CHECK(load(unsorted) == ReadError::InvalidValue);
    std::vector<std::byte> bareWine = saved;
    const FieldEntry wine{.tile = expected[0].tile, .kind = FieldKind::Wine, .age = 255};
    replaceOnce(bareWine, concat(record(expected[0]), record(expected[1])),
                concat(record(wine), record(expected[1])));
    CHECK(load(bareWine) == ReadError::InvalidValue);
    std::vector<std::byte> youngWine = saved; // wine age 0 shows no stage
    replaceOnce(youngWine, record(expected[1]), record({.tile = expected[1].tile, .kind = FieldKind::Wine}));
    CHECK(load(youngWine) == ReadError::InvalidValue);
}

TEST_CASE("A worker inside its house is saved and loaded; a one-sided link is rejected (economy-g1 W6)",
          "[sim][save]") {
    using kr::sim::House;
    using kr::sim::Unit;
    // The storehouse takes type 0 as its worker; its entrance is in the plan's bottom row.
    const auto economyWorld = [] {
        kr::data::HouseEconomy economy;
        economy.worker = 0;
        return World(Terrain(16, 16), kSeed, houseTypes(), unitDefinitions(), passabilityRules(), treeRules(),
                     {economy});
    };
    const auto staffed = [&](bool link) {
        World world = economyWorld();
        const EntityId<House> house = world.insertBuiltHouse(0, 0, 14, 14);
        REQUIRE_FALSE(house.empty());
        const TilePos below{14 + world.houseTypes().types[0].entranceOffsetX(), 15};
        const EntityId<Unit> worker = world.insertUnit(kSoldier, 0, below, Direction::S, kFedCondition);
        REQUIRE_FALSE(worker.empty());
        if (link) {
            REQUIRE(world.assignWorker(worker, house));
        }
        return std::pair{std::move(world), std::pair{worker, below}};
    };

    auto [original, ids] = staffed(true);
    const auto [worker, below] = ids;
    // GoHome takes the worker in through enterHouse, a step N onto the entrance (economy-house-go-in-out.md
    // Q1); a bare enterHouse would leave it without a task outside, so GoHome would start a walk under it.
    for (int i = 0; i < 50 && !original.units().get(worker)->insideHouse; ++i) {
        original.tick();
    }
    REQUIRE(original.units().get(worker)->insideHouse);
    CHECK(original.unitAt(below).empty());
    const auto bytes = kr::sim::saveWorld(original);
    World loaded = economyWorld();
    REQUIRE(kr::sim::loadWorld(bytes, loaded) == ReadError::None);
    CHECK(stateHash(loaded) == stateHash(original));
    CHECK(loaded.units().get(worker)->insideHouse);
    CHECK(loaded.unitAt(below).empty());
    REQUIRE(loaded.leaveHouse(worker));
    CHECK(loaded.unitAt(below) == worker);

    // The last bytes the link changes are the unit's home: clearing them leaves house.worker one-sided.
    const auto linked = kr::sim::saveWorld(staffed(true).first);
    const auto unlinked = kr::sim::saveWorld(staffed(false).first);
    REQUIRE(linked.size() == unlinked.size());
    std::size_t last = linked.size();
    while (last > 0 && linked[last - 1] == unlinked[last - 1]) {
        --last;
    }
    REQUIRE(last >= 8);
    auto oneSided = linked;
    std::copy(unlinked.begin() + static_cast<std::ptrdiff_t>(last - 8),
              unlinked.begin() + static_cast<std::ptrdiff_t>(last),
              oneSided.begin() + static_cast<std::ptrdiff_t>(last - 8));
    World target = economyWorld();
    const std::uint64_t before = stateHash(target);
    CHECK(kr::sim::loadWorld(oneSided, target) == ReadError::InvalidValue);
    CHECK(stateHash(target) == before);
}

TEST_CASE("A unit with no home steps into any house, saves inside it and steps out (economy-g1 L18)",
          "[sim][save]") {
    using kr::sim::House;
    using kr::sim::Unit;
    // No worker posts, so nothing sends the unit home.
    World original = makeWorld();
    const EntityId<House> house = original.insertBuiltHouse(0, 0, 14, 14);
    REQUIRE_FALSE(house.empty());
    const TilePos below{14 + original.houseTypes().types[0].entranceOffsetX(), 15};
    const EntityId<Unit> visitor = original.insertUnit(kSoldier, 0, below, Direction::S, kFedCondition);
    REQUIRE_FALSE(visitor.empty());
    REQUIRE(original.enterHouse(visitor, house));
    CHECK(original.units().get(visitor)->insideOf == house);
    for (int i = 0; i < 50 && !original.units().get(visitor)->insideHouse; ++i) {
        original.tick();
    }
    REQUIRE(original.units().get(visitor)->insideHouse);
    CHECK(original.units().get(visitor)->home.empty());
    CHECK(original.units().get(visitor)->insideOf == house);
    CHECK(original.unitAt(below).empty());

    const auto bytes = kr::sim::saveWorld(original);
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(bytes, loaded) == ReadError::None);
    CHECK(stateHash(loaded) == stateHash(original));
    REQUIRE(loaded.leaveHouse(visitor));
    CHECK_FALSE(loaded.units().get(visitor)->insideHouse);
    CHECK(loaded.units().get(visitor)->insideOf.empty());
    CHECK(loaded.unitAt(below) == visitor);

    // P2 by insideOf: a destroyed house puts its visitor out too.
    original.destroyHouse(house, 0);
    CHECK_FALSE(original.units().get(visitor)->insideHouse);
    CHECK(original.units().get(visitor)->insideOf.empty());
    CHECK(original.unitAt(original.units().get(visitor)->tile) == visitor);
}

TEST_CASE("A unit stepping out of a house passes one stepping in, each holding its own tile", "[sim]") {
    using kr::sim::House;
    using kr::sim::Unit;
    World world = makeWorld();
    const EntityId<House> house = world.insertBuiltHouse(0, 0, 14, 14);
    REQUIRE_FALSE(house.empty());
    const TilePos entrance{14 + world.houseTypes().types[0].entranceOffsetX(), 14};
    const TilePos below{entrance.x, 15};
    const EntityId<Unit> leaver = world.insertUnit(kSoldier, 0, below, Direction::S, kFedCondition);
    REQUIRE_FALSE(leaver.empty());
    REQUIRE(world.enterHouse(leaver, house));
    for (int i = 0; i < 50 && !world.units().get(leaver)->insideHouse; ++i) {
        world.tick();
    }
    REQUIRE(world.units().get(leaver)->insideHouse);
    const EntityId<Unit> visitor = world.insertUnit(kSoldier, 0, below, Direction::N, kFedCondition);
    REQUIRE_FALSE(visitor.empty());
    REQUIRE(world.enterHouse(visitor, house));

    // Every map's play broke here: the step out freed the entrance the visitor held, and the occupancy
    // grid diverged from the units (world.cpp's debug check).
    REQUIRE(world.leaveHouse(leaver));
    CHECK(world.unitAt(entrance) == visitor);
    CHECK(world.unitAt(below) == leaver);
    // The visitor is free, so it steps out again the tick after it gets in (economy-g4-people.md §2): check
    // it in the tick it is inside.
    for (int i = 0; i < 50 && !world.units().get(visitor)->insideHouse; ++i) {
        world.tick();
    }
    CHECK(world.units().get(visitor)->insideHouse);
    CHECK(world.unitAt(entrance).empty());
    CHECK(world.unitAt(below) == leaver);
    for (int i = 0; i < 50 && world.units().get(leaver)->isStepping(); ++i) {
        world.tick();
    }
    CHECK(world.unitAt(below) == leaver);
    CHECK(world.units().get(leaver)->tile == below);
}

TEST_CASE("loadWorld rejects a corrupt save and leaves the world unchanged", "[sim][save]") {
    using Bytes = std::vector<std::byte>;
    const Bytes good = kr::sim::saveWorld(fixtureWorld());
    const auto setU32 = [](Bytes& bytes, std::size_t offset, std::uint32_t value) {
        for (std::size_t i = 0; i < 4; ++i) {
            bytes[offset + i] = static_cast<std::byte>((value >> (8 * i)) & 0xFFU);
        }
    };
    const auto rejects = [&](const Bytes& bytes, ReadError expected) {
        World target = makeWorld();
        const std::uint64_t before = stateHash(target);
        const ReadError error = kr::sim::loadWorld(bytes, target);
        if (expected == ReadError::None) {
            CHECK(error != ReadError::None);
        } else {
            CHECK(error == expected);
        }
        CHECK(stateHash(target) == before);
    };

    Bytes badMagic = good;
    setU32(badMagic, 0, kr::sim::kWorldSaveMagic ^ 1U);
    rejects(badMagic, ReadError::BadMagic);

    // v2, without the movement mode, v3, without the flow state, and v4, without hit point regeneration
    // and deaths, are not migrated (ADR-0012 pkt 1, ADR-0013 pkt 1, ADR-0011 pkt 1).
    for (const std::uint32_t version : {0U, 2U, 3U, 4U, kr::sim::kWorldSaveVersion + 1, 0xFFFF'FFFFU}) {
        INFO("version " << version);
        Bytes bytes = good;
        setU32(bytes, 4, version);
        rejects(bytes, ReadError::UnsupportedVersion);
    }

    Bytes trailing = good;
    trailing.push_back(std::byte{0});
    rejects(trailing, ReadError::InvalidValue);

    // Any error will do for a cut stream; the cuts hit the header, the middle and the last byte.
    for (const std::size_t size : {std::size_t{0}, std::size_t{7}, good.size() / 2, good.size() - 1}) {
        INFO("truncated to " << size);
        rejects(Bytes(good.begin(), good.begin() + static_cast<std::ptrdiff_t>(size)), ReadError::None);
    }
}

TEST_CASE("A walk to a house is saved, loaded and checked against the houses (ADR-0011 pkt 13)",
          "[sim][save]") {
    // Storehouse at (14, 14): cells x 12..14, y 12..14. The soldier walks 3 tiles to (11, 13).
    const auto walking = [](std::int32_t distance100) {
        World world = makeWorld();
        const EntityId<kr::sim::House> house = world.insertBuiltHouse(0, 0, 14, 14);
        REQUIRE_FALSE(house.empty());
        const EntityId<kr::sim::Unit> soldier =
            world.insertUnit(kSoldier, 0, {8, 13}, Direction::S, kFedCondition);
        REQUIRE_FALSE(soldier.empty());
        REQUIRE(world.walkUnitTo(soldier, house, distance100));
        return std::pair{std::move(world), std::pair{house, soldier}};
    };
    const auto walkOf = [](const World& world, EntityId<kr::sim::Unit> id) {
        const kr::sim::Unit* unit = world.units().get(id);
        REQUIRE(unit != nullptr);
        const auto* walk = std::get_if<kr::sim::WalkAction>(&unit->action);
        REQUIRE(walk != nullptr);
        return *walk;
    };

    const auto [original, ids] = walking(100);
    const auto [house, soldier] = ids;
    CHECK(walkOf(original, soldier).house == house);
    CHECK(walkOf(original, soldier).route.size() == 3);
    const auto bytes = kr::sim::saveWorld(original);

    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(bytes, loaded) == ReadError::None);
    CHECK(stateHash(loaded) == stateHash(original));
    CHECK(kr::sim::saveWorld(loaded) == bytes);
    CHECK(walkOf(loaded, soldier).house == house);

    // 101 has the goal tiles of 100, so the distance's low byte is the only difference; the house's id
    // follows the i32 distance as slot, then generation (u32 each).
    const auto otherBytes = kr::sim::saveWorld(walking(101).first);
    REQUIRE(bytes.size() == otherBytes.size());
    std::size_t distance = 0;
    while (distance < bytes.size() && bytes[distance] == otherBytes[distance]) {
        ++distance;
    }
    REQUIRE(distance + 12 <= bytes.size());
    REQUIRE(bytes[distance] == std::byte{100});
    const std::size_t generation = distance + 8;
    REQUIRE(bytes[generation] == static_cast<std::byte>(house.generation));

    auto noHouse = bytes;
    noHouse[generation] = static_cast<std::byte>(house.generation + 1);
    World target = makeWorld();
    const std::uint64_t before = stateHash(target);
    CHECK(kr::sim::loadWorld(noHouse, target) == ReadError::InvalidValue);
    CHECK(stateHash(target) == before);
}

TEST_CASE("A unit abandoning its walk mid-step is saved and loaded, and stands in the same tick",
          "[sim][save]") {
    World original = makeWorld();
    const EntityId<kr::sim::Unit> soldier =
        original.insertUnit(kSoldier, 0, {8, 13}, Direction::S, kFedCondition);
    REQUIRE_FALSE(soldier.empty());
    const std::array route{Direction::E, Direction::E, Direction::E};
    REQUIRE(original.walkUnit(soldier, route));
    original.tick();
    original.tick();
    const kr::sim::Unit* walker = original.units().get(soldier);
    REQUIRE(walker != nullptr);
    REQUIRE(walker->isStepping());
    const TilePos stepTile = walker->next;
    REQUIRE(original.abandonWalk(soldier));
    CHECK_FALSE(original.abandonWalk(soldier)); // no longer a walk

    const auto bytes = kr::sim::saveWorld(original);
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(bytes, loaded) == ReadError::None);
    CHECK(stateHash(loaded) == stateHash(original));
    CHECK(kr::sim::saveWorld(loaded) == bytes);

    const auto standing = [soldier](const World& world) {
        const kr::sim::Unit* unit = world.units().get(soldier);
        REQUIRE(unit != nullptr);
        return std::holds_alternative<kr::sim::StayAction>(unit->action);
    };
    bool stood = false;
    for (int tick = 0; tick < 30 && !stood; ++tick) {
        original.tick();
        loaded.tick();
        REQUIRE(stateHash(loaded) == stateHash(original));
        stood = standing(original);
        CHECK(standing(loaded) == stood);
    }
    REQUIRE(stood);
    const kr::sim::Unit* stopped = loaded.units().get(soldier);
    CHECK(stopped->tile == stepTile);
    CHECK_FALSE(stopped->isStepping());
}

TEST_CASE("The world save layout matches its version", "[sim][save]") {
    const std::uint64_t fingerprint = kr::sim::worldSchemaFingerprint(schemaWorld());
    INFO("The world save layout changed (fingerprint 0x"
         << std::hex << fingerprint << std::dec
         << "): bump sim::kWorldSaveVersion and append a row "
            "with the new fingerprint; never edit an existing "
            "row.");

    CHECK(kSaveVersions.size() == kr::sim::kWorldSaveVersion);
    CHECK(kSaveVersions.back().fingerprint == fingerprint);
    for (std::size_t row = 0; row < kSaveVersions.size(); ++row) {
        CHECK(kSaveVersions[row].version == row + 1);
        for (std::size_t other = row + 1; other < kSaveVersions.size(); ++other) {
            CHECK(kSaveVersions[row].fingerprint != kSaveVersions[other].fingerprint);
        }
    }
}

TEST_CASE("A destroyed house frees its tiles, ends the walks to it and the save loads (ADR-0011 pkt 13)",
          "[sim][save][combat]") {
    // Storehouse at (14, 14): cells x 12..14, y 12..14, plan rectangle x 12..15, y 11..14.
    const auto makeLimited = [] {
        kr::sim::UnitDefinitions definitions = unitDefinitions();
        definitions.houseMaxHealth = {10};
        return World(Terrain(16, 16), kSeed, houseTypes(), std::move(definitions), passabilityRules());
    };
    World world = makeLimited();
    const EntityId<kr::sim::House> house = world.insertBuiltHouse(0, 0, 14, 14);
    REQUIRE_FALSE(house.empty());
    const EntityId<kr::sim::Unit> soldier =
        world.insertUnit(kSoldier, 0, {8, 13}, Direction::S, kFedCondition);
    REQUIRE(world.walkUnitTo(soldier, house, 100));
    world.tick();
    REQUIRE(world.units().get(soldier)->isStepping());
    CHECK_FALSE(world.passability().passable(13, 13, kr::sim::Passability::Walk));

    world.damageHouse(house, 4, 1);
    CHECK(world.houses().isAlive(house));
    CHECK(world.houses().get(house)->damage == 4);
    // Clamped to maxHealth, which destroys the house.
    world.damageHouse(house, 9, 1);
    CHECK_FALSE(world.houses().isAlive(house));
    CHECK(world.houses().get(house)->damage == 10);
    const auto events = world.lastEvents();
    // Each hit by a hand also raises the owner's town attack alert at the house's position.
    const kr::sim::WorldEvent attacked{
        kr::sim::HandAttacked{.owner = 0, .kind = kr::sim::AlertKind::Town, .tile = {14, 14}}};
    REQUIRE(events.size() >= 5);
    CHECK(events[events.size() - 5] ==
          kr::sim::WorldEvent{kr::sim::HouseDamaged{.house = house, .owner = 0, .byHand = 1, .damage = 4}});
    CHECK(events[events.size() - 4] == attacked);
    CHECK(events[events.size() - 3] ==
          kr::sim::WorldEvent{kr::sim::HouseDamaged{.house = house, .owner = 0, .byHand = 1, .damage = 10}});
    CHECK(events[events.size() - 2] == attacked);
    CHECK(events.back() ==
          kr::sim::WorldEvent{kr::sim::HouseDestroyed{
              .house = house, .type = 0, .owner = 0, .byHand = 1, .tiles = {12, 11, 16, 15}}});
    CHECK(std::holds_alternative<kr::sim::AbandonWalkAction>(world.units().get(soldier)->action));
    for (std::int32_t y = 12; y <= 14; ++y) {
        for (std::int32_t x = 12; x <= 14; ++x) {
            CHECK(world.passability().passable(x, y, kr::sim::Passability::Walk));
        }
    }
    // A destroyed house takes no more damage.
    world.damageHouse(house, 1, 1);
    CHECK(world.houses().get(house)->damage == 10);

    world.tick();
    CHECK(world.houses().get(house) == nullptr);
    CHECK_FALSE(std::holds_alternative<kr::sim::WalkAction>(world.units().get(soldier)->action));
    const auto bytes = kr::sim::saveWorld(world);
    World loaded = makeLimited();
    REQUIRE(kr::sim::loadWorld(bytes, loaded) == ReadError::None);
    CHECK(stateHash(loaded) == stateHash(world));
    CHECK(loaded.houses().size() == 0);
    CHECK(loaded.passability().passable(13, 13, kr::sim::Passability::Walk));
}

TEST_CASE("A house attack order is saved, hashed and ends once its house is destroyed (ADR-0011 pkt 13)",
          "[sim][save][combat]") {
    const auto makeLimited = [] {
        return withMapExplored(
            World(Terrain(16, 16), kSeed, houseTypes(), houseAttackDefinitions(), passabilityRules()));
    };
    // Every member has taken the attack on `house` and waits in phase 0, or has none of it.
    const auto membersAttack = [](const World& world, EntityId<Group> group, EntityId<kr::sim::House> house) {
        for (const EntityId<kr::sim::Unit> member : world.groups().get(group)->members) {
            const auto* order = std::get_if<kr::sim::MemberOrderTask>(&world.units().get(member)->task);
            REQUIRE(order != nullptr);
            if (house.empty()) {
                CHECK(order->current == kr::sim::MemberOrder::Walk);
                CHECK(order->targetHouse.empty());
                CHECK(order->houseAttackPhase == kr::sim::MemberOrderTask::kNoHousePhase);
            } else {
                CHECK(order->pending == kr::sim::PendingOrder::None);
                CHECK(order->current == kr::sim::MemberOrder::AttackHouse);
                CHECK(order->targetHouse == house);
                CHECK(order->houseAttackPhase == 0);
            }
        }
    };
    const std::vector<World::MemberPlacement> members{
        {kSoldier, {7, 12}, 100}, {kSoldier, {8, 12}, 101}, {kSoldier, {9, 12}, 102}};
    const auto attacked = [&](World& world) {
        const EntityId<kr::sim::House> house = world.insertBuiltHouse(0, 1, 14, 14);
        const EntityId<Group> group = world.insertGroup(0, Direction::N, 3, members);
        world.tick();
        world.enqueue(0, kr::sim::OrderGroupAttackHouse{.group = group, .house = house});
        world.tick();
        // Commands come last in a tick, so the members take the order in the next one.
        world.tick();
        return std::pair{group, house};
    };
    World world = makeLimited();
    const auto [group, house] = attacked(world);
    const kr::sim::Group& attacking = *world.groups().get(group);
    CHECK(attacking.order == kr::sim::GroupOrder::AttackHouse);
    CHECK(attacking.targetHouse == house);
    CHECK_FALSE(attacking.orderTileSet);
    membersAttack(world, group, house);
    // The same command gives the same state.
    World same = makeLimited();
    static_cast<void>(attacked(same));
    CHECK(stateHash(same) == stateHash(world));

    const auto bytes = kr::sim::saveWorld(world);
    World loaded = makeLimited();
    REQUIRE(kr::sim::loadWorld(bytes, loaded) == ReadError::None);
    CHECK(stateHash(loaded) == stateHash(world));
    CHECK(kr::sim::saveWorld(loaded) == bytes);
    CHECK(loaded.groups().get(group)->targetHouse == house);
    membersAttack(loaded, group, house);
    // The house is part of the hash.
    World other = makeLimited();
    REQUIRE(kr::sim::loadWorld(bytes, other) == ReadError::None);
    REQUIRE(other.orderGroupHalt(group));
    CHECK(stateHash(other) != stateHash(loaded));

    // A second order on the same house leaves the attack as it is: no new phase 0.
    const auto startTick = [&] {
        const EntityId<kr::sim::Unit> leader = world.groups().get(group)->members.front();
        return std::get<kr::sim::MemberOrderTask>(world.units().get(leader)->task).houseAttackTick;
    };
    const std::uint32_t started = startTick();
    world.enqueue(0, kr::sim::OrderGroupAttackHouse{.group = group, .house = house});
    world.tick();
    world.tick();
    membersAttack(world, group, house);
    CHECK(startTick() == started);

    world.damageHouse(house, 10, 0);
    REQUIRE_FALSE(world.houses().isAlive(house));
    // The members' attacks end with the house.
    membersAttack(world, group, {});
    world.tick();
    // Swept, the house may still be the order's target until the order check; the save loads.
    World swept = makeLimited();
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(world), swept) == ReadError::None);
    for (int tick = 0; tick < 7; ++tick) {
        world.tick();
    }
    CHECK(world.groups().get(group)->order == kr::sim::GroupOrder::None);
    CHECK(world.groups().get(group)->targetHouse.empty());
}

TEST_CASE("A melee group destroys a house phase by phase, the same after a save (ADR-0011 pkt 13)",
          "[sim][save][combat]") {
    const auto makeAttacking = [] {
        kr::sim::UnitDefinitions definitions = houseAttackDefinitions();
        return withMapExplored(
            World(Terrain(16, 16), kSeed, houseTypes(), std::move(definitions), passabilityRules()));
    };
    const std::vector<World::MemberPlacement> members{
        {kSoldier, {7, 12}, 100}, {kSoldier, {8, 12}, 101}, {kSoldier, {9, 12}, 102}};
    const auto attacked = [&](World& world) {
        const EntityId<kr::sim::House> house = world.insertBuiltHouse(0, 1, 14, 14);
        const EntityId<Group> group = world.insertGroup(0, Direction::N, 3, members);
        world.tick();
        world.enqueue(0, kr::sim::OrderGroupAttackHouse{.group = group, .house = house});
        world.tick();
        return std::pair{group, house};
    };
    // Some member stands in a phase past the march.
    const auto striking = [](const World& world, EntityId<Group> group) {
        for (const EntityId<kr::sim::Unit> member : world.groups().get(group)->members) {
            const auto& order = std::get<kr::sim::MemberOrderTask>(world.units().get(member)->task);
            if (order.current == kr::sim::MemberOrder::AttackHouse && order.houseAttackPhase >= 1 &&
                order.houseAttackPhase <= 4) {
                return true;
            }
        }
        return false;
    };

    World world = makeAttacking();
    const auto [group, house] = attacked(world);
    World same = makeAttacking();
    static_cast<void>(attacked(same));
    while (!striking(world, group) && world.tickCount() < 300) {
        world.tick();
        same.tick();
    }
    REQUIRE(striking(world, group));
    CHECK(stateHash(same) == stateHash(world));

    // Saved in a phase, the attack goes on as it would have.
    World loaded = makeAttacking();
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(world), loaded) == ReadError::None);
    CHECK(stateHash(loaded) == stateHash(world));
    for (int tick = 0; tick < 40; ++tick) {
        world.tick();
        loaded.tick();
        same.tick();
    }
    CHECK(stateHash(loaded) == stateHash(world));

    // The house falls in a bounded time, then the group's order ends in its next check.
    while (world.houses().isAlive(house) && world.tickCount() < 1000) {
        world.tick();
        same.tick();
    }
    REQUIRE_FALSE(world.houses().isAlive(house));
    for (int tick = 0; tick < 8; ++tick) {
        world.tick();
        same.tick();
    }
    CHECK(world.groups().get(group)->order == kr::sim::GroupOrder::None);
    CHECK(stateHash(same) == stateHash(world));
}

TEST_CASE("A house type without maxHealth takes damage without limit and stands", "[sim][combat]") {
    World world = makeWorld();
    const EntityId<kr::sim::House> house = world.insertBuiltHouse(0, 0, 14, 14);
    REQUIRE_FALSE(house.empty());
    world.damageHouse(house, 60'000, 1);
    world.damageHouse(house, 60'000, 1);
    CHECK(world.houses().isAlive(house));
    CHECK(world.houses().get(house)->damage == 120'000);
}

namespace {

    // The bytes T::visit writes for `value`: its record inside a world save.
    template <class T> std::vector<std::byte> recordOf(const T& value) {
        kr::core::BinaryWriter writer;
        kr::core::SaveArchive archive(writer);
        T::visit(archive, value);
        return writer.takeBuffer();
    }

    // A save with `from` replaced by `to` (same size), loaded into a fresh world.
    ReadError loadPatched(const std::vector<std::byte>& saved, const std::vector<std::byte>& from,
                          const std::vector<std::byte>& to, World target = makeWorld()) {
        std::vector<std::byte> bytes = saved;
        replaceOnce(bytes, from, to);
        return kr::sim::loadWorld(bytes, target);
    }

    // Type 0 a store, type 1 a barracks; ware 0 timber, ware 1 a sword (arms).
    World barracksWorld() {
        kr::data::HouseTypeTable types = houseTypes();
        types.types[0].accepts = kr::data::HouseAccepts::Any;
        types.types.push_back(types.types[0]);
        types.types[1].id = 1;
        types.types[1].key = "barracks";
        types.types[1].accepts = kr::data::HouseAccepts::Arms;
        kr::data::WareTable wares;
        wares.types = {{.id = 0, .key = "timber"},
                       {.id = 1, .key = "sword", .group = kr::data::WareGroup::Arms}};
        return World(Terrain(16, 16), kSeed, std::move(types), unitDefinitions(), passabilityRules(),
                     treeRules(), std::vector<kr::data::HouseEconomy>(2), {}, wares);
    }

}

TEST_CASE("loadWorld rejects a tick in the future on a dying unit or a group (load validation 1)",
          "[sim][save]") {
    World world = makeWorld();
    const EntityId<kr::sim::Unit> soldier =
        world.insertUnit(kSoldier, 0, {8, 8}, Direction::S, kFedCondition);
    const std::vector<World::MemberPlacement> members{{kSoldier, {3, 3}, 100}};
    REQUIRE_FALSE(soldier.empty());
    const EntityId<Group> group = world.insertGroup(0, Direction::N, 1, members);
    REQUIRE_FALSE(group.empty());
    for (int i = 0; i < 3; ++i) {
        world.tick();
    }
    world.kill(soldier, kr::sim::kNoHand);
    const std::vector<std::byte> saved = kr::sim::saveWorld(world);
    REQUIRE(kr::sim::loadWorld(saved, world) == ReadError::None);

    kr::sim::Unit dying = *world.units().get(soldier);
    auto* die = std::get_if<kr::sim::DieTask>(&dying.task);
    REQUIRE(die != nullptr);
    CHECK(die->startTick <= world.tickCount());
    const kr::sim::Unit original = dying;
    die->startTick = world.tickCount() + 1;
    CHECK(loadPatched(saved, recordOf(original), recordOf(dying)) == ReadError::InvalidValue);
    die->startTick = world.tickCount(); // the same tick is not the future
    CHECK(loadPatched(saved, recordOf(original), recordOf(dying)) == ReadError::None);

    kr::sim::Group born = *world.groups().get(group);
    const kr::sim::Group before = born;
    born.bornTick = world.tickCount() + 1;
    CHECK(loadPatched(saved, recordOf(before), recordOf(born)) == ReadError::InvalidValue);
}

TEST_CASE("loadWorld bounds a house or plan anchor and needs a footprint tile on the map (load validation 2)",
          "[sim][save]") {
    using kr::sim::House;
    using kr::sim::TileLock;
    World world = withMapExplored(makeWorld());
    const EntityId<House> id = world.insertBuiltHouse(0, 0, 14, 14); // plan tiles x 12..14, y 12..14
    const EntityId<kr::sim::HousePlan> planId = world.placeHousePlan(0, 0, 6, 6);
    REQUIRE_FALSE(id.empty());
    REQUIRE_FALSE(planId.empty());
    const std::vector<std::byte> saved = kr::sim::saveWorld(world);
    const House house = *world.houses().get(id);
    const kr::sim::HousePlan plan = *world.housePlans().get(planId);
    std::vector<std::byte> houseLocks;
    for (const std::uint8_t lock : world.terrain().locks()) {
        houseLocks.push_back(std::byte{lock});
    }
    // The save with the house at anchor (x, y) and its House lock on the footprint tiles that are on the map.
    const auto moved = [&](std::int32_t x, std::int32_t y) {
        House at = house;
        at.x = x;
        at.y = y;
        std::vector<std::byte> locks(houseLocks.size(), std::byte{0});
        for (std::int32_t row = y - 2; row <= y; ++row) {
            for (std::int32_t column = x - 2; column <= x; ++column) {
                if (world.terrain().containsTile(column, row)) {
                    locks[world.terrain().tileIndex(column, row)] =
                        std::byte{static_cast<std::uint8_t>(TileLock::House)};
                }
            }
        }
        std::vector<std::byte> bytes = saved;
        replaceOnce(bytes, recordOf(house), recordOf(at));
        replaceOnce(bytes, houseLocks, locks);
        World target = withMapExplored(makeWorld());
        return kr::sim::loadWorld(bytes, target);
    };
    // A house at the edge may stand partly off the map (a mission's SET_STOCK there).
    CHECK(moved(1, 1) == ReadError::None);
    CHECK(moved(16 + 4 + 1, 14) == ReadError::InvalidValue);
    CHECK(moved(14, -4 - 1) == ReadError::InvalidValue);
    CHECK(moved(-3, -3) == ReadError::InvalidValue); // inside the bound, but no tile on the map

    kr::sim::HousePlan far = plan;
    far.x = 16 + 4 + 1;
    CHECK(loadPatched(saved, recordOf(plan), recordOf(far)) == ReadError::InvalidValue);
    far.x = -4 - 1;
    CHECK(loadPatched(saved, recordOf(plan), recordOf(far)) == ReadError::InvalidValue);
}

TEST_CASE("loadWorld lets a barracks hold and be delivered arms only (load validation 4)", "[sim][save]") {
    using kr::sim::Delivery;
    using kr::sim::House;
    World world = barracksWorld();
    const EntityId<House> store = world.insertBuiltHouse(0, 0, 14, 14);
    const EntityId<House> barracks = world.insertBuiltHouse(1, 0, 6, 6);
    REQUIRE_FALSE(store.empty());
    REQUIRE_FALSE(barracks.empty());
    REQUIRE(world.addStoreWares(store, 0, 1));
    REQUIRE(world.addStoreWares(store, 1, 1));
    const EntityId<Delivery> delivery = world.openDelivery(store, 1, barracks); // a sword for the barracks
    REQUIRE_FALSE(delivery.empty());
    const std::vector<std::byte> saved = kr::sim::saveWorld(world);
    World loaded = barracksWorld();
    REQUIRE(kr::sim::loadWorld(saved, loaded) == ReadError::None);

    const auto patched = [&](const std::vector<std::byte>& from, const std::vector<std::byte>& to) {
        return loadPatched(saved, from, to, barracksWorld());
    };
    // Timber in the barracks' stock, and reserved there.
    const House held = *world.houses().get(barracks);
    House stocked = held;
    stocked.stock[0] = 1;
    CHECK(patched(recordOf(held), recordOf(stocked)) == ReadError::InvalidValue);
    House reserved = held;
    reserved.reserved[0] = 1;
    CHECK(patched(recordOf(held), recordOf(reserved)) == ReadError::InvalidValue);

    // The delivery carries timber instead of the sword; the store's reservation follows, so only the target
    // is wrong.
    const House offered = *world.houses().get(store);
    House swapped = offered;
    std::swap(swapped.reserved[0], swapped.reserved[1]);
    Delivery timber = *world.deliveries().get(delivery);
    const Delivery sword = timber;
    timber.ware = 0;
    std::vector<std::byte> bytes = saved;
    replaceOnce(bytes, recordOf(offered), recordOf(swapped));
    replaceOnce(bytes, recordOf(sword), recordOf(timber));
    World target = barracksWorld();
    CHECK(kr::sim::loadWorld(bytes, target) == ReadError::InvalidValue);
}

TEST_CASE("loadWorld keeps a barracks evacuation whose source went back to Delivery (ADR-0023 load check)",
          "[sim][save]") {
    using kr::sim::DeliveryMode;
    using kr::sim::House;
    World world = barracksWorld();
    const EntityId<House> store = world.insertBuiltHouse(0, 0, 14, 14);
    const EntityId<House> barracks = world.insertBuiltHouse(1, 0, 6, 6);
    REQUIRE_FALSE(store.empty());
    REQUIRE_FALSE(barracks.empty());
    REQUIRE(world.addStoreWares(barracks, 1, 1));
    world.enqueue(0, kr::sim::SetDeliveryMode{.house = barracks, .mode = DeliveryMode::TakeOut});
    for (std::uint32_t tick = 0; tick <= kr::sim::kDeliveryModeDelay; ++tick) {
        world.tick();
    }
    REQUIRE(world.houses().get(barracks)->deliveryMode == DeliveryMode::TakeOut);
    REQUIRE_FALSE(world.openDelivery(barracks, 1, store).empty()); // the sword evacuated to the store
    const std::vector<std::byte> saved = kr::sim::saveWorld(world);

    // Saved before its serf saw the barracks leave TakeOut: no mode allows the pair now, the record stays.
    const House evacuating = *world.houses().get(barracks);
    House back = evacuating;
    back.deliveryMode = DeliveryMode::Delivery;
    back.pendingMode = DeliveryMode::Delivery;
    back.modeAt = 0;
    CHECK(loadPatched(saved, recordOf(evacuating), recordOf(back), barracksWorld()) == ReadError::None);
}

TEST_CASE("loadWorld rejects saved hand statistics that disagree with the recount (load validation 5)",
          "[sim][save]") {
    World world = makeWorld();
    REQUIRE_FALSE(world.insertBuiltHouse(0, 0, 14, 14).empty());
    REQUIRE_FALSE(world.insertUnit(kSoldier, 0, {8, 8}, Direction::S, kFedCondition).empty());
    const std::vector<std::byte> saved = kr::sim::saveWorld(world);
    const kr::sim::HandStats stats = world.handStats(0);
    REQUIRE(stats.houses[0].quantity == 1);
    REQUIRE(stats.units[0].quantity == 1);
    // Counters that are one too low would wrap at the next decrement; one too high never reach zero.
    kr::sim::HandStats houses = stats;
    houses.houses[0].quantity = 0;
    CHECK(loadPatched(saved, handStatsRecord(stats), handStatsRecord(houses)) == ReadError::InvalidValue);
    kr::sim::HandStats units = stats;
    units.units[0].quantity = 2;
    CHECK(loadPatched(saved, handStatsRecord(stats), handStatsRecord(units)) == ReadError::InvalidValue);
    kr::sim::HandStats training = stats;
    training.units[0].training = 1;
    CHECK(loadPatched(saved, handStatsRecord(stats), handStatsRecord(training)) == ReadError::InvalidValue);
}

TEST_CASE(
    "loadWorld rejects a steering action of a player's unit or one stuck past its limit (load validation 6)",
    "[sim][save]") {
    World world = makeWorld();
    const EntityId<kr::sim::Unit> wolf =
        world.insertUnit(kWolf, kr::sim::kNatureOwner, {8, 8}, Direction::S, 0);
    REQUIRE_FALSE(wolf.empty());
    for (int i = 0; i < 100 && !std::holds_alternative<kr::sim::SteerAction>(world.units().get(wolf)->action);
         ++i) {
        world.tick();
    }
    REQUIRE(std::holds_alternative<kr::sim::SteerAction>(world.units().get(wolf)->action));
    const std::vector<std::byte> saved = kr::sim::saveWorld(world);
    const kr::sim::Unit steering = *world.units().get(wolf);

    kr::sim::Unit stuck = steering;
    std::get<kr::sim::SteerAction>(stuck.action).stuckFor = unitDefinitions().animal.stuckTicks;
    CHECK(loadPatched(saved, recordOf(steering), recordOf(stuck)) == ReadError::None); // the limit itself
    std::get<kr::sim::SteerAction>(stuck.action).stuckFor = unitDefinitions().animal.stuckTicks + 1;
    CHECK(loadPatched(saved, recordOf(steering), recordOf(stuck)) == ReadError::InvalidValue);

    // The same wolf as player 0's unit: its hand's counters follow, so only the steering is wrong.
    kr::sim::Unit owned = steering;
    owned.owner = 0;
    const kr::sim::HandStats none = world.handStats(0);
    kr::sim::HandStats counted = none;
    counted.units[static_cast<std::size_t>(kWolf)].quantity = 1;
    std::vector<std::byte> bytes = saved;
    replaceOnce(bytes, recordOf(steering), recordOf(owned));
    // Hand 0 is the first of the identical empty records.
    const std::vector<std::byte> noneBytes = handStatsRecord(none);
    const auto first = std::ranges::search(bytes, noneBytes);
    REQUIRE_FALSE(first.empty());
    std::ranges::copy(handStatsRecord(counted), first.begin());
    World target = makeWorld();
    CHECK(kr::sim::loadWorld(bytes, target) == ReadError::InvalidValue);
}

TEST_CASE("Unit and trade locks are saved and part of the state hash", "[sim][save]") {
    World original = makeWorld();
    const auto unlocked = stateHash(original);
    original.setUnitLock(1, 0, true);
    original.setTownHallMilitiaLock(2, true);
    original.setTradeLock(3, 27, true);
    CHECK(stateHash(original) != unlocked);
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(original), loaded) == ReadError::None);
    CHECK(stateHash(loaded) == stateHash(original));
    CHECK(loaded.unitLocked(1, 0));
    CHECK(loaded.townHallMilitiaLocked(2));
    CHECK(loaded.tradeLocked(3, 27));
}