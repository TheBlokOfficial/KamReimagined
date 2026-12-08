#include <kr/data/unit_types.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using kr::data::parseUnitTypes;
using kr::data::UnitAction;
using kr::data::UnitDirection;
using kr::data::UnitGroupType;
using kr::data::UnitKind;
using kr::data::UnitPassability;

namespace {

    constexpr std::string_view kRender =
        R"("render": {"stillFrames": [3, 2, 2, 1, 6, 7, 6, 6], "flagOffsets": {)"
        R"("melee": {"x": [1, 2, 3, 4, 5, 6, 7, 8], "y": [0, 0, 0, 0, 0, 0, 0, -9]},)"
        R"("antiHorse": {"x": [0, 0, 0, 0, 0, 0, 0, 0], "y": [0, 0, 0, 0, 0, 0, 0, 0]},)"
        R"("ranged": {"x": [0, 0, 0, 0, 0, 0, 0, 0], "y": [0, 0, 0, 0, 0, 0, 0, 0]},)"
        R"("mounted": {"x": [0, 0, 0, 0, 0, 0, 0, 0], "y": [0, 0, 0, 0, 0, 0, 0, 0]}},)"
        R"("fishStages": [{"minFishCount": 5, "action": "work1"}, {"minFishCount": 1, "action": "walk"}],)"
        R"("slide": {"straight": [0, 1], "diagonal": [0, 2]},)"
        R"("thoughts": {"frames": 8, "first": {"quest": 6298, "home": 6258, "build": 6266, "stone": 6274,)"
        R"("wood": 6282, "eat": 6250, "death": 6290}}})";

    // The condition rules every rules object needs, to be appended after the fish fields.
#define KR_CONDITION_RULES                                                                                   \
    R"("hungryBelow": 360, "deathThoughtAtMost": 120, "innServesBelow": 2430, "feedBelow": 1485,)"           \
    R"("trainedCondition": 1620, "decayTicks": 10, "startPermille": 600, "startSpreadPermille": 100)"

    constexpr std::string_view kRules =
        R"("rules": {"maxCondition": 2700, "defaultFishCount": 10, )" KR_CONDITION_RULES "}";

    constexpr std::string_view kNonUnitSlots = R"("nonUnitDatRecords": [28, 29, 38, 39, 40])";

    std::string unitsJson(const std::string& entries, std::string_view render = kRender,
                          std::string_view rules = kRules, std::string_view nonUnitSlots = kNonUnitSlots) {
        return R"({"units": [)" + entries + "], " + std::string(nonUnitSlots) + ", " + std::string(render) +
               ", " + std::string(rules) + "}";
    }

    // A valid citizen with `extra` fields appended (or replacing nothing: keys must not repeat).
    std::string citizen(const std::string& extra = "", int id = 0, const std::string& key = "a") {
        return R"({"id": )" + std::to_string(id) + R"(, "key": ")" + key +
               R"(", "kind": "citizen", "datRecord": )" + std::to_string(id) + R"(, "passability": "walk")" +
               extra + "}";
    }

    bool parses(const std::string& json) {
        return parseUnitTypes(json).ok();
    }

}

TEST_CASE("units.json maps both script id tables to unit types (T1)", "[data][units]") {
    const auto read = kr::data::readUnitTypes(KR_UNITS_ASSETS_DIR "/units.json");
    INFO(read.error.toString());
    REQUIRE(read.ok());
    const auto& table = read.table;
    REQUIRE(table.types.size() == 36);
    // KaM Remake UNIT_MAX_CONDITION and UNIT_FISH_COUNT_DEFAULT; utFish has its own class.
    CHECK(table.rules.maxCondition == 2700);
    CHECK(table.rules.defaultFishCount == 10);
    REQUIRE(table.rules.fishType);
    CHECK(table.types[*table.rules.fishType].key == "fish");
    const auto keyOf = [&](std::optional<std::size_t> id) {
        return id ? table.types[*id].key : std::string("-");
    };

    // SET_UNIT and SET_GROUP agree on 0..23 (citizens and TSK warriors).
    for (std::uint8_t id = 0; id < 24; ++id) {
        CHECK(table.typeOfScriptUnitId(id) == std::optional<std::size_t>(id));
        CHECK(table.typeOfScriptGroupId(id) == std::optional<std::size_t>(id));
    }
    constexpr std::array<std::string_view, 8> kAnimals{"wolf", "fish",        "watersnake", "seastar",
                                                       "crab", "waterflower", "waterleaf",  "duck"};
    for (std::uint8_t i = 0; i < 8; ++i) {
        CHECK(keyOf(table.typeOfScriptUnitId(static_cast<std::uint8_t>(24 + i))) == kAnimals[i]);
        CHECK(keyOf(table.typeOfScriptGroupId(static_cast<std::uint8_t>(30 + i))) == kAnimals[i]);
    }
    constexpr std::array<std::string_view, 4> kTpr{"rebel", "rogue", "warrior", "vagabond"};
    for (std::uint8_t i = 0; i < 4; ++i) {
        CHECK(keyOf(table.typeOfScriptGroupId(static_cast<std::uint8_t>(24 + i))) == kTpr[i]);
    }
    CHECK_FALSE(table.typeOfScriptGroupId(28));
    CHECK_FALSE(table.typeOfScriptGroupId(29));
    CHECK_FALSE(table.typeOfScriptGroupId(38));
    CHECK_FALSE(table.typeOfScriptUnitId(32));

    std::size_t warriors = 0;
    for (const auto& type : table.types) {
        INFO(type.key);
        CHECK(type.groupType.has_value() == (type.kind == UnitKind::Warrior));
        warriors += type.kind == UnitKind::Warrior ? 1 : 0;
        if (type.kind != UnitKind::Animal) {
            CHECK(type.passability == UnitPassability::Walk);
        }
    }
    CHECK(warriors == 14);
    const auto typeNamed = [&](std::string_view key) -> const kr::data::UnitTypeDefinition& {
        for (const auto& type : table.types) {
            if (type.key == key) {
                return type;
            }
        }
        FAIL("no type " << key);
        return table.types.front();
    };
    CHECK(typeNamed("duck").passability == UnitPassability::Fish);
    CHECK(typeNamed("crab").passability == UnitPassability::Crab);
    CHECK(typeNamed("wolf").passability == UnitPassability::Wolf);
    CHECK(typeNamed("watersnake").passability == UnitPassability::Fish);
    CHECK(typeNamed("wolf").datRecord == 30);
    CHECK(typeNamed("rogue").groupType == UnitGroupType::Ranged);
    CHECK(typeNamed("rebel").groupType == UnitGroupType::AntiHorse);
    CHECK(typeNamed("vagabond").groupType == UnitGroupType::Mounted);
    CHECK(typeNamed("warrior").groupType == UnitGroupType::Melee);

    const auto& render = table.render;
    CHECK(render.stillFrames == std::array<std::uint8_t, 8>{3, 2, 2, 1, 6, 7, 6, 6});
    CHECK(render.flagOffset(UnitGroupType::Melee, UnitDirection::N).x == 10);
    CHECK(render.flagOffset(UnitGroupType::Mounted, UnitDirection::SW).y == 2);
    CHECK(render.flagOffset(UnitGroupType::AntiHorse, UnitDirection::W).x == 10);
    CHECK(render.fishAction(10) == UnitAction::Work1);
    CHECK(render.fishAction(9) == UnitAction::Work1);
    CHECK(render.fishAction(8) == UnitAction::Die);
    CHECK(render.fishAction(5) == UnitAction::Special);
    CHECK(render.fishAction(4) == UnitAction::Work);
    CHECK(render.fishAction(1) == UnitAction::Walk);

    // SLIDE_LOOKUP (unit-walk.md Q1): peaks of 9 px (straight, indices 19-22) and 7 px (diagonal, 27-30).
    for (std::int32_t i = 19; i <= 22; ++i) {
        CHECK(render.slide.pixels(false, i) == 9);
    }
    for (std::int32_t i = 27; i <= 30; ++i) {
        CHECK(render.slide.pixels(true, i) == 7);
    }
    CHECK(render.slide.pixels(false, 0) == 0);
    CHECK(render.slide.pixels(false, 6) == 1);
    CHECK(render.slide.pixels(false, 36) == 0);
    CHECK(render.slide.pixels(true, 9) == 1);
    CHECK(render.slide.pixels(true, 49) == 0);
    CHECK(render.slide.pixels(true, 57) == 0);
}

TEST_CASE("parseUnitTypes reads a type and the render section", "[data][units]") {
    const auto read = parseUnitTypes(unitsJson(
        R"({"id": 0, "key": "knight", "kind": "warrior", "datRecord": 22, "scriptGroupId": 37, )"
        R"("passability": "walk", "groupType": "mounted", "statPatches": [{"field": "speed", "from": 39, "to": 40}]})"));
    INFO(read.error.toString());
    REQUIRE(read.ok());
    const auto& type = read.table.types.at(0);
    CHECK(type.key == "knight");
    CHECK(type.datRecord == 22);
    CHECK_FALSE(type.scriptUnitId);
    CHECK(type.scriptGroupId == std::uint8_t{37});
    CHECK(type.groupType == UnitGroupType::Mounted);
    REQUIRE(type.statPatches.size() == 1);
    CHECK(type.statPatches[0].field == kr::data::UnitStatField::Speed);
    CHECK(type.statPatches[0].to == 40);
    CHECK(read.table.render.flagOffset(UnitGroupType::Melee, UnitDirection::NW).y == -9);
    CHECK(read.table.render.fishAction(0) == UnitAction::Walk);
}

TEST_CASE("parseUnitTypes rejects bad types", "[data][units]") {
    CHECK(parses(unitsJson(citizen())));
    CHECK(parses(unitsJson(citizen(R"(, "scriptUnitId": 31, "scriptGroupId": 37)"))));
    CHECK_FALSE(parses(unitsJson(citizen(R"(, "scriptUnitId": 32)"))));
    CHECK_FALSE(parses(unitsJson(citizen(R"(, "scriptGroupId": 38)"))));
    CHECK_FALSE(parses(unitsJson(citizen(R"(, "groupType": "melee")")))); // only warriors
    CHECK_FALSE(parses(unitsJson(citizen(R"(, "colour": 1)"))));          // unknown key
    CHECK_FALSE(parses(unitsJson(R"({"id": 0, "key": "a", "kind": "warrior", "datRecord": 14, )"
                                 R"("passability": "walk"})"))); // warrior without groupType
    CHECK_FALSE(
        parses(unitsJson(R"({"id": 0, "key": "a", "kind": "pet", "datRecord": 0, "passability": "walk"})")));
    CHECK_FALSE(parses(
        unitsJson(R"({"id": 0, "key": "a", "kind": "animal", "datRecord": 30, "passability": "air"})")));
    for (const int slot : {28, 29, 38, 40, 41}) {
        CHECK_FALSE(parses(unitsJson(R"({"id": 0, "key": "a", "kind": "animal", "datRecord": )" +
                                     std::to_string(slot) + R"(, "passability": "wolf"})")));
    }
    CHECK_FALSE(parses(unitsJson(citizen(R"(, "statPatches": [{"field": "luck", "from": 1, "to": 2}])"))));
    CHECK_FALSE(parses(unitsJson(citizen(R"(, "statPatches": [{"field": "sight", "from": 1}])"))));
    CHECK_FALSE(parses(unitsJson(citizen(R"(, "statPatches": [{"field": "sight", "from": 1, "to": 2}, )"
                                         R"({"field": "sight", "from": 2, "to": 3}])"))));
}

TEST_CASE("parseUnitTypes rejects an empty list, bad keys and bad non-unit slots", "[data][units]") {
    CHECK_FALSE(parses(unitsJson("")));
    CHECK(parses(unitsJson(citizen("", 0, "a_2"))));
    for (const char* key : {"A", "2a", "_a", "a-b", "a b", "aB"}) {
        INFO(key);
        CHECK_FALSE(parses(unitsJson(citizen("", 0, key))));
    }
    const auto withSlots = [](std::string_view slots) {
        return parses(unitsJson(citizen(), kRender, kRules, slots));
    };
    CHECK(withSlots(R"("nonUnitDatRecords": [])"));
    CHECK_FALSE(withSlots(R"("nonUnitDatRecords": [28, 28])")); // repeated
    CHECK_FALSE(withSlots(R"("nonUnitDatRecords": [41])"));     // outside unit.dat
    CHECK_FALSE(withSlots(R"("nonUnitDatRecords": [0])"));      // used by the citizen
}

TEST_CASE("parseUnitTypes rejects repeated and gapped ids", "[data][units]") {
    CHECK(parses(unitsJson(citizen("", 1, "b") + ", " + citizen("", 0, "a"))));       // file order is free
    CHECK_FALSE(parses(unitsJson(citizen("", 0, "a") + ", " + citizen("", 2, "b")))); // gap
    CHECK_FALSE(parses(unitsJson(citizen("", 0, "a") + ", " + citizen("", 1, "a")))); // key
    CHECK_FALSE(parses(unitsJson(citizen(R"(, "scriptUnitId": 3)", 0, "a") + ", " +
                                 citizen(R"(, "scriptUnitId": 3)", 1, "b"))));
    const auto group = parseUnitTypes(unitsJson(citizen(R"(, "scriptGroupId": 3)", 0, "a") + ", " +
                                                citizen(R"(, "scriptGroupId": 3)", 1, "b")));
    CHECK_FALSE(group.ok());
    CHECK(group.error.message == "'scriptGroupId' of 'b' is already used by 'a'");
    CHECK(parses(unitsJson(citizen(R"(, "scriptUnitId": 3)", 0, "a") + ", " +
                           citizen(R"(, "scriptGroupId": 3)", 1, "b")))); // separate numberings
}

TEST_CASE("parseUnitTypes reads the unit rules and resolves the fish type", "[data][units]") {
    const std::string animal =
        R"({"id": 1, "key": "fish", "kind": "animal", "datRecord": 31, "passability": "fish"})";
    const auto read = parseUnitTypes(unitsJson(
        citizen() + ", " + animal, kRender,
        R"("rules": {"maxCondition": 2700, "defaultFishCount": 10, "fishType": "fish", )" KR_CONDITION_RULES
        "}"));
    INFO(read.error.toString());
    REQUIRE(read.ok());
    CHECK(read.table.rules.maxCondition == 2700);
    CHECK(read.table.rules.defaultFishCount == 10);
    CHECK(read.table.rules.fishType == std::uint8_t{1});

    const auto withoutFish = parseUnitTypes(unitsJson(citizen()));
    REQUIRE(withoutFish.ok());
    CHECK_FALSE(withoutFish.table.rules.fishType);

    const auto withRules = [&](const std::string& rules) {
        return parses(unitsJson(citizen() + ", " + animal, kRender, rules));
    };
    CHECK_FALSE(withRules(R"("other": 1)")); // no rules
    const std::string cond = KR_CONDITION_RULES;
    const auto rulesWith = [&](const std::string& head) {
        return R"("rules": {)" + head + ", " + cond + "}";
    };
    CHECK_FALSE(withRules(R"("other": 1)"));                                           // no rules
    CHECK_FALSE(withRules(rulesWith(R"("defaultFishCount": 10)")));                    // no maxCondition
    CHECK_FALSE(withRules(rulesWith(R"("maxCondition": 2700)")));                      // no defaultFishCount
    CHECK_FALSE(withRules(rulesWith(R"("maxCondition": 0, "defaultFishCount": 10)"))); // below 1
    CHECK_FALSE(withRules(rulesWith(R"("maxCondition": 2700, "defaultFishCount": 0)")));
    CHECK_FALSE(withRules(rulesWith(R"("maxCondition": 2700, "defaultFishCount": 256)")));
    CHECK_FALSE(withRules(rulesWith(R"("maxCondition": 2700, "defaultFishCount": 10, "fishType": "shark")")));
    CHECK_FALSE(
        withRules(rulesWith(R"("maxCondition": 2700, "defaultFishCount": 10, "fishType": "a")"))); // citizen
    CHECK_FALSE(withRules(rulesWith(R"("maxCondition": 2700, "defaultFishCount": 10, "speed": 1)")));
    // The condition rules are required, bounded by maxCondition and the start spread stays within 0..1000.
    CHECK_FALSE(withRules(R"("rules": {"maxCondition": 2700, "defaultFishCount": 10})"));
    CHECK_FALSE(withRules(rulesWith(R"("maxCondition": 360, "defaultFishCount": 10)"))); // 2430 > max
    const auto spread = [&](const std::string& permille) {
        return withRules(R"("rules": {"maxCondition": 2700, "defaultFishCount": 10, "hungryBelow": 360,)"
                         R"("deathThoughtAtMost": 120, "innServesBelow": 2430, "feedBelow": 1485,)"
                         R"("trainedCondition": 1620, "decayTicks": 10, )" +
                         permille + "}");
    };
    CHECK(spread(R"("startPermille": 600, "startSpreadPermille": 100)"));
    CHECK_FALSE(spread(R"("startPermille": 950, "startSpreadPermille": 100)"));
    CHECK_FALSE(spread(R"("startPermille": 50, "startSpreadPermille": 100)"));
}

TEST_CASE("parseUnitTypes reads a warrior's equip list and allows it only for warriors", "[data][units]") {
    const auto warrior = [](const std::string& extra) {
        return R"({"id": 0, "key": "w", "kind": "warrior", "datRecord": 0, "passability": "walk",)"
               R"("groupType": "melee")" +
               extra + "}";
    };
    const auto read = parseUnitTypes(unitsJson(warrior(R"(, "equip": ["axe", "horse"])")));
    REQUIRE(read.ok());
    CHECK(read.table.types[0].equip == std::vector<std::string>{"axe", "horse"});
    CHECK_FALSE(parses(unitsJson(warrior(R"(, "equip": [])"))));
    CHECK_FALSE(parses(unitsJson(warrior(R"(, "equip": ["axe", "axe"])"))));
    CHECK_FALSE(parses(unitsJson(citizen(R"(, "equip": ["axe"])"))));

    kr::data::WareTable wares;
    wares.types.push_back({.id = 0, .key = "axe"});
    CHECK(kr::data::checkUnitReferences(read.table, wares).find("horse") != std::string::npos);
    wares.types.push_back({.id = 1, .key = "horse"});
    CHECK(kr::data::checkUnitReferences(read.table, wares).empty());
}

TEST_CASE("parseUnitTypes reads walkArm, false when absent, and allows it only for citizens",
          "[data][units]") {
    const auto plain = parseUnitTypes(unitsJson(citizen("")));
    REQUIRE(plain.ok());
    CHECK_FALSE(plain.table.types[0].walkArm);
    const auto arm = parseUnitTypes(unitsJson(citizen(R"(, "walkArm": true)")));
    REQUIRE(arm.ok());
    CHECK(arm.table.types[0].walkArm);
    CHECK_FALSE(parses(unitsJson(citizen(R"(, "walkArm": 1)"))));
    CHECK_FALSE(parses(unitsJson(
        R"({"id": 0, "key": "w", "kind": "warrior", "datRecord": 0, "passability": "walk", "groupType": "melee",)"
        R"( "walkArm": true})")));
}

TEST_CASE("parseUnitTypes rejects a bad render section", "[data][units]") {
    const auto withRender = [](const std::string& render) { return parses(unitsJson(citizen(), render)); };
    const std::string flags = R"("flagOffsets": {"melee": {"x": [0,0,0,0,0,0,0,0], "y": [0,0,0,0,0,0,0,0]}, )"
                              R"("antiHorse": {"x": [0,0,0,0,0,0,0,0], "y": [0,0,0,0,0,0,0,0]}, )"
                              R"("ranged": {"x": [0,0,0,0,0,0,0,0], "y": [0,0,0,0,0,0,0,0]}, )"
                              R"("mounted": {"x": [0,0,0,0,0,0,0,0], "y": [0,0,0,0,0,0,0,0]}})";
    const std::string still = R"("stillFrames": [3, 2, 2, 1, 6, 7, 6, 6])";
    const std::string fish = R"("fishStages": [{"minFishCount": 1, "action": "walk"}])";
    const std::string slide = R"("slide": {"straight": [0, 1], "diagonal": [0, 2]}, )"
                              R"("thoughts": {"frames": 2, "first": {"quest": 0, "home": 2, "build": 4, )"
                              R"("stone": 6, "wood": 8, "eat": 10, "death": 12}})";
    CHECK(withRender(R"("render": {)" + still + ", " + flags + ", " + fish + ", " + slide + "}"));
    CHECK_FALSE(withRender(R"("other": 1)"));                                             // no render
    CHECK_FALSE(withRender(R"("render": {)" + flags + ", " + fish + ", " + slide + "}")); // no stillFrames
    CHECK_FALSE(withRender(R"("render": {"stillFrames": [3, 2, 2, 1, 6, 7, 6], )" + flags + ", " + fish +
                           ", " + slide + "}"));
    CHECK_FALSE(withRender(R"("render": {"stillFrames": [3, 2, 2, 1, 6, 7, 6, 30], )" + flags + ", " + fish +
                           ", " + slide + "}"));
    CHECK_FALSE(withRender(R"("render": {)" + still + ", " + fish + ", " + slide + "}")); // no flagOffsets
    CHECK_FALSE(withRender(R"("render": {)" + still +
                           R"(, "flagOffsets": {"melee": {"x": [0,0,0,0,0,0,0,0], )"
                           R"("y": [0,0,0,0,0,0,0,0]}}, )" +
                           fish + ", " + slide + "}")); // missing groups
    CHECK_FALSE(
        withRender(R"("render": {)" + still + ", " + flags + R"(, "fishStages": [], )" + slide + "}"));
    CHECK_FALSE(withRender(R"("render": {)" + still + ", " + flags +
                           R"(, "fishStages": [{"minFishCount": 3, "action": "walk"}], )" + slide +
                           "}")); // does not end at 1
    CHECK_FALSE(withRender(R"("render": {)" + still + ", " + flags +
                           R"(, "fishStages": [{"minFishCount": 1, "action": "walk"}, )"
                           R"({"minFishCount": 2, "action": "die"}], )" +
                           slide + "}")); // not descending
    CHECK_FALSE(withRender(R"("render": {)" + still + ", " + flags +
                           R"(, "fishStages": [{"minFishCount": 1, "action": "swim"}], )" + slide + "}"));
}

TEST_CASE("parseUnitTypes reads the slide table and rejects a bad one", "[data][units]") {
    const auto read = parseUnitTypes(unitsJson(citizen()));
    REQUIRE(read.ok());
    const auto& table = read.table.render.slide;
    CHECK(table.pixels(false, 1) == 1);
    CHECK(table.pixels(true, 1) == 2);
    CHECK(table.pixels(false, 2) == 0); // past the end of the row
    CHECK(table.pixels(true, -1) == 0);

    const std::string still = R"("stillFrames": [3, 2, 2, 1, 6, 7, 6, 6])";
    const std::string zeros = R"([0,0,0,0,0,0,0,0])";
    const std::string flags = R"("flagOffsets": {"melee": {"x": )" + zeros + R"(, "y": )" + zeros +
                              R"(}, "antiHorse": {"x": )" + zeros + R"(, "y": )" + zeros +
                              R"(}, "ranged": {"x": )" + zeros + R"(, "y": )" + zeros +
                              R"(}, "mounted": {"x": )" + zeros + R"(, "y": )" + zeros + "}}";
    const std::string fish = R"("fishStages": [{"minFishCount": 1, "action": "walk"}])";
    const std::string thoughts = R"("thoughts": {"frames": 2, "first": {"quest": 0, "home": 2, "build": 4, )"
                                 R"("stone": 6, "wood": 8, "eat": 10, "death": 12}})";
    const auto withSlide = [&](const std::string& slide) {
        return parses(unitsJson(citizen(), R"("render": {)" + still + ", " + flags + ", " + fish + ", " +
                                               thoughts + (slide.empty() ? "" : ", " + slide) + "}"));
    };
    CHECK(withSlide(R"("slide": {"straight": [0, 40], "diagonal": [3]})"));
    CHECK_FALSE(withSlide(""));                                                       // no slide
    CHECK_FALSE(withSlide(R"("slide": {"straight": [0, 1]})"));                       // no diagonal row
    CHECK_FALSE(withSlide(R"("slide": {"straight": [], "diagonal": [0]})"));          // empty row
    CHECK_FALSE(withSlide(R"("slide": {"straight": [0, 41], "diagonal": [0]})"));     // more than a tile
    CHECK_FALSE(withSlide(R"("slide": {"straight": [0, -1], "diagonal": [0]})"));     // negative
    CHECK_FALSE(withSlide(R"("slide": {"straight": [0], "diagonal": [0], "x": 1})")); // unknown key
}

TEST_CASE("parseUnitTypes reads the thought sprite ranges and rejects bad ones", "[data][units]") {
    // economy-g4-people.md T4: ranges of 8 unit sprites, in sim::UnitThought order from Quest.
    const auto read = parseUnitTypes(unitsJson(citizen()));
    REQUIRE(read.ok());
    const auto& thoughts = read.table.render.thoughts;
    CHECK(thoughts.frames == 8);
    CHECK(thoughts.first == std::array<std::int16_t, 7>{6298, 6258, 6266, 6274, 6282, 6250, 6290});

    std::string render(kRender);
    const auto withThoughts = [&](const std::string& value) {
        std::string changed = render;
        const std::size_t at = changed.find(R"("thoughts")");
        changed.replace(at, changed.size() - 1 - at, value); // keeps the closing brace of render
        return parses(unitsJson(citizen(), changed));
    };
    const std::string names = R"("home": 2, "build": 4, "stone": 6, "wood": 8, "eat": 10, "death": 12)";
    CHECK(withThoughts(R"("thoughts": {"frames": 2, "first": {"quest": 0, )" + names + "}}"));
    CHECK_FALSE(
        withThoughts(R"("thoughts": {"frames": 3, "first": {"quest": 0, )" + names + "}}")); // overlap
    CHECK_FALSE(withThoughts(R"("thoughts": {"frames": 1, "first": {"quest": 0, )" + names + "}}"));
    CHECK_FALSE(withThoughts(R"("thoughts": {"frames": 2, "first": {"quest": -2, )" + names + "}}"));
    CHECK_FALSE(withThoughts(R"("thoughts": {"frames": 2, "first": {)" + names + "}}")); // no quest
    CHECK_FALSE(
        withThoughts(R"("thoughts": {"frames": 2, "first": {"idea": 14, "quest": 0, )" + names + "}}"));
    CHECK_FALSE(withThoughts(R"("thoughts": {"first": {"quest": 0, )" + names + "}}")); // no frames
}

TEST_CASE("applyStatPatches patches only the original value", "[data][units]") {
    const auto read = parseUnitTypes(unitsJson(
        citizen(
            R"(, "statPatches": [{"field": "sight", "from": 9, "to": 13}, {"field": "attack", "from": 40, "to": 35}])",
            0, "a") +
        ", " + citizen(R"(, "statPatches": [{"field": "speed", "from": 39, "to": 40}])", 1, "b")));
    INFO(read.error.toString());
    REQUIRE(read.ok());
    kr::data::UnitDatFile file;
    file.records.resize(2);
    file.records[0].stats.sight = 9;
    file.records[0].stats.attack = 41; // modded: kept
    file.records[1].stats.speed = 39;
    const auto warnings = kr::data::applyStatPatches(read.table, file);
    CHECK(file.records[0].stats.sight == 13);
    CHECK(file.records[0].stats.attack == 41);
    CHECK(file.records[1].stats.speed == 40);
    REQUIRE(warnings.size() == 1);
    CHECK(warnings[0] == "unit 'a': attack is 41 in unit.dat, not 40; kept instead of 35");

    // Second pass: sight is already 13 and attack still 41 (two warnings), and the record of 'b' is missing.
    file.records.resize(1);
    const auto second = kr::data::applyStatPatches(read.table, file);
    REQUIRE(second.size() == 3);
    CHECK(second[2] == "unit 'b': unit.dat has no record 1, stat patches not applied");
    CHECK(file.records[0].stats.sight == 13);
}

TEST_CASE("stillStep picks Step[stillFrame mod Count]", "[data][units]") {
    kr::data::AnimLoop loop;
    CHECK(kr::data::stillStep(loop, 6) == -1); // empty loop draws nothing
    loop.count = 4;
    loop.steps = {10, 11, -1, 13};
    CHECK(kr::data::stillStep(loop, 1) == 11);
    CHECK(kr::data::stillStep(loop, 6) == -1); // 6 mod 4 = 2, a hole: nothing is drawn (O3)
    CHECK(kr::data::stillStep(loop, 7) == 13);
    loop.count = 1;
    loop.steps[0] = -1; // KaM's "no animation" placeholder
    CHECK(kr::data::stillStep(loop, 3) == -1);
}
