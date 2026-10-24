#include <kr/data/combat_rules.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/unit_types.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

using kr::data::parseCombatRules;
using kr::data::ProjectileKind;
using kr::data::UnitGroupType;

namespace {

    kr::data::UnitTypeTable shippedUnits() {
        auto read = kr::data::readUnitTypes(KR_UNITS_ASSETS_DIR "/units.json");
        INFO(read.error.toString());
        REQUIRE(read.ok());
        return std::move(read.table);
    }

    std::uint8_t unitId(const kr::data::UnitTypeTable& units, std::string_view key) {
        for (const auto& type : units.types) {
            if (type.key == key) {
                return type.id;
            }
        }
        FAIL("no unit type " << key);
        return 0;
    }

    // combat.json with the text `from` replaced by `to` (which must occur exactly once).
    std::string edited(std::string_view from, std::string_view to) {
        auto text = kr::data::readTextFile(KR_UNITS_ASSETS_DIR "/combat.json");
        REQUIRE(text);
        const std::size_t at = text->find(from);
        REQUIRE(at != std::string::npos);
        REQUIRE(text->find(from, at + 1) == std::string::npos);
        return text->replace(at, from.size(), to);
    }

    std::string errorOf(std::string_view from, std::string_view to) {
        const auto result = parseCombatRules(edited(from, to), shippedUnits());
        REQUIRE_FALSE(result.ok());
        return result.error.message;
    }

}

// Values: combat.md §5 and ADR-0011 pkt 17.
TEST_CASE("combat.json holds the r16397 fight constants with the ADR-0011 changes", "[data][combat]") {
    const auto units = shippedUnits();
    const auto read = kr::data::readCombatRules(KR_UNITS_ASSETS_DIR "/combat.json", units);
    INFO(read.error.toString());
    REQUIRE(read.ok());
    const kr::data::CombatRules& rules = read.rules;

    CHECK(rules.detect.enemyCheckEvery == 6);
    CHECK(rules.melee.hitRoll == 101);
    CHECK(rules.melee.pauseSteps == std::vector<std::uint8_t>{0, 3, 6});
    CHECK(rules.melee.directionMultipliers == std::array<std::uint8_t, 5>{1, 2, 3, 4, 5});
    CHECK(rules.melee.minRange100 == 50);
    CHECK(rules.ranged.minRange100 == 400);
    CHECK(rules.ranged.maxRange100 == 1099);

    REQUIRE(rules.ranged.types.size() == 3);
    const auto& rogue = rules.ranged.types[2];
    CHECK(rogue.unitType == unitId(units, "rogue"));
    CHECK(rogue.aimMin == 0);
    CHECK(rogue.aimRandom == 4);
    CHECK(rogue.firingStep == 15);
    CHECK(rogue.aimSoundStep == 2);
    CHECK(rogue.projectile == ProjectileKind::SlingRock);
    CHECK(rules.ranged.types[1].projectile == ProjectileKind::Bolt);

    const auto& projectiles = rules.projectiles;
    CHECK(projectiles.friendlyFire);
    CHECK(projectiles.predictDiagonal100 == 100); // ADR-0011 #21, r16397 has 70
    CHECK(projectiles.heightScale1e4 == 300);
    const auto& arrow = projectiles.types[static_cast<std::size_t>(ProjectileKind::Arrow)];
    CHECK(arrow.speed1e4 == 7500);
    CHECK(arrow.arcBase1e4 == 16000);
    CHECK(arrow.startOffset[2].x1e4 == 10000); // a shooter facing NE: combat-projectiles.md §5
    CHECK(arrow.startOffset[2].y1e4 == 0);
    const auto& sling = projectiles.types[static_cast<std::size_t>(ProjectileKind::SlingRock)];
    CHECK(sling.speed1e4 == 6000);
    CHECK(sling.startOffset[8].x1e4 == 5000);
    CHECK(projectiles.shield.unitTypes ==
          std::vector<std::uint8_t>{unitId(units, "axe_fighter"), unitId(units, "sword_fighter"),
                                    unitId(units, "scout"), unitId(units, "knight")});
    CHECK(projectiles.shield.factor1e4 == std::array<std::uint16_t, 3>{10000, 5000, 10000});

    CHECK(rules.fight.afterFightStay == 50);
    CHECK(rules.houseAttack.healthPerResource == 50);
    CHECK(rules.storm.staminaMin == 12);
    CHECK(rules.storm.allows(UnitGroupType::Melee));
    CHECK_FALSE(rules.storm.allows(UnitGroupType::Ranged));
    CHECK_FALSE(rules.storm.allows(UnitGroupType::Mounted));
}

// ADR-0011 pkt 17 and the combat-state review §5 (b), (c).
TEST_CASE("parseCombatRules rejects data that breaks the validation", "[data][combat]") {
    CHECK(errorOf(R"("aimMin": 8, "aimRandom": 8)", R"("aimMin": 8, "aimRandom": 9)") ==
          "'aimMin' + 'aimRandom' - 1 must not exceed 15");
    CHECK(errorOf(R"("speed1e4": 6000, "speedJitter1e4": 500)",
                  R"("speed1e4": 6000, "speedJitter1e4": 6000)") ==
          "'speedJitter1e4' must be below 'speed1e4'");
    CHECK(errorOf(R"("hitRoll": 101)", R"("hitRoll": 0)") == "'hitRoll' must be an integer in 1..1000");
    CHECK(errorOf(R"("enemyCheckEvery": 6)", R"("enemyCheckEvery": 61)") ==
          "'enemyCheckEvery' must be an integer in 1..60");
    CHECK(errorOf(R"("strikeStep": 5)", R"("strikeStep": 32)") == "'strikeStep' must be an integer in 0..31");
    CHECK(errorOf("[0, 3, 6]", "[0, 6, 3]") == "'pauseSteps' must be strictly ascending");
    CHECK(errorOf(R"("minRange100": 50,)", R"("minRange100": 150,)") ==
          "'minRange100' must not exceed the other ranges");
    CHECK(errorOf(R"("minRange100": 400)", R"("minRange100": 1200)") ==
          "'minRange100' must not exceed 'maxRange100'");
    CHECK(errorOf(R"("slingRock1e4": 10000)", R"("slingRock1e4": 50001)") ==
          "'slingRock1e4' must be an integer in 0..50000");
}

TEST_CASE("parseCombatRules checks keys, unit types and names", "[data][combat]") {
    CHECK(errorOf(R"("restorePace": 100)", R"("restorePace": 100, "extra": 1)") == "unknown key 'extra'");
    CHECK(errorOf(R"("restorePace": 100)", "") == "missing key 'restorePace'");
    CHECK(errorOf(R"("bowman": {)", R"("peasant": {)") == "no warrior unit type 'peasant'");
    CHECK(errorOf(R"("bowman": {)", R"("serf": {)") == "no warrior unit type 'serf'");
    CHECK(errorOf(R"("projectile": "arrow")", R"("projectile": "rock")") == "unknown projectile 'rock'");
    CHECK(errorOf(R"("groupTypes": ["melee"])", R"("groupTypes": ["horde"])") ==
          "unknown group type 'horde'");
    CHECK(errorOf(R"("groupTypes": ["melee"])", R"("groupTypes": ["melee", "melee"])") ==
          "group type 'melee' is listed twice");
    CHECK(errorOf(R"("scout", "knight")", R"("scout", "scout")") == "unit type 'scout' is listed twice");
    CHECK(errorOf(R"("x1e4": [5000, 5000, 10000, 7000, 7000, 4000, 4000, 4000, 3000])",
                  R"("x1e4": [5000, 5000, 10000, 7000, 7000, 4000, 4000, 4000])") ==
          "'x1e4' must have 9..9 entries");
    CHECK(errorOf(R"("friendlyFire": true)", R"("friendlyFire": 1)") ==
          "'friendlyFire' must be true or false");

    const auto missing = kr::data::readCombatRules("no/such/combat.json", shippedUnits());
    CHECK(missing.error.toString() == "no/such/combat.json: cannot read the file");
}

TEST_CASE("Unit combat traits combine the group type with the unit.dat animation counts", "[data][combat]") {
    kr::data::UnitTypeTable table;
    table.types.resize(2);
    table.types[0].groupType = UnitGroupType::Ranged;
    table.types[0].datRecord = 1;
    table.types[1].groupType = UnitGroupType::Mounted;
    table.types[1].datRecord = 9; // not in the file
    kr::data::UnitDatFile file;
    file.records.resize(2);
    file.records[1].anims[static_cast<std::size_t>(kr::data::UnitAction::Work)][3].count = 12;
    file.records[1].anims[static_cast<std::size_t>(kr::data::UnitAction::Die)][7].count = 9;

    const auto traits = kr::data::unitCombatTraitsTable(table, file);
    REQUIRE(traits.size() == 2);
    CHECK(traits[0].ranged);
    CHECK_FALSE(traits[0].mounted);
    CHECK(traits[0].workCount[3] == 12);
    CHECK(traits[0].workCount[2] == 0);
    CHECK(traits[0].dieCount[7] == 9);
    CHECK(traits[1].mounted);
    CHECK(traits[1].workCount == std::array<std::uint8_t, 8>{});
}

// ADR-0011 pkt 13: maxHealth = (woodCost + stoneCost) * healthPerResource, the market's cost from
// houses.json.
TEST_CASE("House max health comes from the build cost", "[data][combat][houses]") {
    const auto types = kr::data::readHouseTypes(KR_HOUSES_ASSETS_DIR "/houses.json");
    INFO(types.error.toString());
    REQUIRE(types.ok());
    const auto& market = types.table.types.back();
    REQUIRE(market.key == "marketplace");
    REQUIRE(market.cost);
    CHECK(market.cost->wood == 5);
    CHECK(market.cost->stone == 6);

    kr::data::HouseDatFile file;
    for (std::size_t id = 0; id < file.records.size(); ++id) {
        if (id != kr::data::kHouseDatUnusedRecord) {
            file.records[id].emplace().woodCost = 3;
            file.records[id]->stoneCost = 2;
        }
    }
    const auto health = kr::data::houseMaxHealthTable(types.table, file, 50);
    INFO(health.error);
    REQUIRE(health.ok());
    REQUIRE(health.maxHealth.size() == types.table.types.size());
    CHECK(health.maxHealth.front() == 250); // from the houses.dat record
    CHECK(health.maxHealth.back() == 550);  // (5 + 6) * 50

    file.records[0]->woodCost = 0;
    file.records[0]->stoneCost = 0;
    CHECK(kr::data::houseMaxHealthTable(types.table, file, 50).error ==
          "house 'sawmill' would have a maxHealth of 0");
    file.records[0].reset();
    CHECK(kr::data::houseMaxHealthTable(types.table, file, 50).error ==
          "house 'sawmill' has no build cost in houses.json or houses.dat");
}

TEST_CASE("houses.json takes the build cost as a pair", "[data][combat][houses]") {
    const auto house = [](std::string_view cost) {
        return kr::data::parseHouseTypes(
            R"({"houses": [{"id": 0, "key": "a", "scriptId": 29, "plan": ["0000", "0000", "0000", "0002"])" +
            std::string(cost) + "}]}");
    };
    CHECK(house(R"(, "woodCost": 5, "stoneCost": 6)").ok());
    CHECK(house("").ok());
    CHECK(house(R"(, "woodCost": 5)").error.message == "'woodCost' and 'stoneCost' must be given together");
    CHECK(house(R"(, "woodCost": 256, "stoneCost": 6)").error.message ==
          "'woodCost' must be an integer in 0..255");
}
