#include <kr/data/map_object_rules.hpp>
#include <kr/data/mission_script.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace fs = std::filesystem;

using kr::data::KillByRoad;
using kr::data::MissionCommand;

namespace {

    std::vector<std::byte> bytesOf(std::string_view text, bool xorEncode = false) {
        std::vector<std::byte> bytes;
        for (const char c : text) {
            const auto byte = static_cast<unsigned char>(c);
            bytes.push_back(static_cast<std::byte>(xorEncode ? byte ^ 0xEF : byte));
        }
        return bytes;
    }

}

TEST_CASE("decodeMissionText XOR-decodes files with few digits and whitespace", "[data][mission]") {
    const std::string plain = "!SET_STREET 12 34\r\n!SET_STREET 56 78\r\n";
    bool encoded = true;
    CHECK(kr::data::decodeMissionText(bytesOf(plain), encoded) == "!SET_STREET 12 34 !SET_STREET 56 78 ");
    CHECK_FALSE(encoded);
    CHECK(kr::data::decodeMissionText(bytesOf(plain, true), encoded) ==
          "!SET_STREET 12 34 !SET_STREET 56 78 ");
    CHECK(encoded);
    // Below 20% of such bytes the file counts as encoded, even when it was plain text.
    CHECK(kr::data::decodeMissionText(bytesOf("!SET_MAP data\\mission\\mission1.map"), encoded) !=
          "!SET_MAP data\\mission\\mission1.map");
    CHECK(encoded);
}

TEST_CASE("decodeMissionText turns tabs and line ends into spaces and collapses runs of spaces and '!'",
          "[data][mission]") {
    bool encoded = false;
    CHECK(kr::data::decodeMissionText(bytesOf("!!A\t\t1  \r\n\n2 !!!B 3"), encoded) == "!A 1 2 !B 3");
}

TEST_CASE("tokenizeMission splits commands with up to 6 parameters, text only as the first",
          "[data][mission]") {
    const std::vector<MissionCommand> commands =
        kr::data::tokenizeMission("junk 7 !SET_MAP a.map !SET_STREET 12 -3 !SET_FIELD_STAGED 1 x 4 "
                                  "!BIG 1 2 3 4 5 6 7 8 !LAST 9");
    REQUIRE(commands.size() == 5);
    CHECK(commands[0].name == "SET_MAP");
    CHECK(commands[0].text == "a.map");
    CHECK(commands[0].params.size() == 1);
    CHECK_FALSE(commands[0].param(0));
    CHECK(commands[1].name == "SET_STREET");
    CHECK(commands[1].param(0) == 12);
    CHECK(commands[1].param(1) == -3);
    CHECK_FALSE(commands[1].param(2));
    CHECK(commands[2].param(0) == 1);
    CHECK_FALSE(commands[2].param(1)); // text after the first parameter is no value
    CHECK(commands[2].text.empty());
    CHECK(commands[2].param(2) == 4);
    CHECK(commands[3].params.size() == 6);
    CHECK(commands[3].param(5) == 6);
    CHECK(commands[4].name == "LAST");
    CHECK(commands[4].param(0) == 9); // the last token of the file is read
}

TEST_CASE("parseMission rejects an empty file; readMission a missing one", "[data][mission]") {
    CHECK(kr::data::parseMission({}).error == kr::data::MissionError::EmptyFile);
    CHECK(kr::data::readMission("no/such/mission.dat").error == kr::data::MissionError::CannotReadFile);
}

TEST_CASE("map_objects.json holds the KaM Remake KillByRoad table", "[data][objects]") {
    const auto read = kr::data::readMapObjectRules(KR_OBJECTS_ASSETS_DIR "/map_objects.json");
    INFO(read.error.toString());
    REQUIRE(read.ok());
    const auto& table = read.table;
    CHECK(table.at(0).killByRoad == KillByRoad::NwCorner);
    CHECK(table.at(1).killByRoad == KillByRoad::West);
    CHECK(table.at(8).killByRoad == KillByRoad::Never);
    CHECK(table.at(45).killByRoad == KillByRoad::NwCorner);
    CHECK(table.at(46).killByRoad == KillByRoad::Never);
    CHECK(table.at(54).killByRoad == KillByRoad::West);
    CHECK(table.at(58).killByRoad == KillByRoad::NwCorner);
    CHECK(table.at(59).killByRoad == KillByRoad::Never);
    CHECK(table.at(143).killByRoad == KillByRoad::West);
    CHECK(table.at(255).killByRoad == KillByRoad::Never);
    std::size_t corner = 0;
    std::size_t west = 0;
    for (const auto& rules : table.objects) {
        corner += rules.killByRoad == KillByRoad::NwCorner ? 1 : 0;
        west += rules.killByRoad == KillByRoad::West ? 1 : 0;
    }
    CHECK(corner == 39);
    CHECK(west == 21);
}

TEST_CASE("parseMapObjectRules rejects unknown values, keys and repeated ids", "[data][objects]") {
    CHECK(kr::data::parseMapObjectRules(R"({"objects": [{"id": 3}]})").ok());
    CHECK_FALSE(kr::data::parseMapObjectRules(R"({"objects": [{"id": 3, "killByRoad": "east"}]})").ok());
    CHECK_FALSE(kr::data::parseMapObjectRules(R"({"objects": [{"id": 3, "kill": "west"}]})").ok());
    CHECK_FALSE(kr::data::parseMapObjectRules(R"({"objects": [{"id": 256}]})").ok());
    CHECK_FALSE(kr::data::parseMapObjectRules(R"({"objects": [{"id": 3}, {"id": 3}]})").ok());
    CHECK_FALSE(kr::data::parseMapObjectRules(R"({"objects": [{"id": 3, "tree": "yes"}]})").ok());
}

TEST_CASE("parseMapObjectRules reads the optional tree flag, false by default", "[data][objects]") {
    const auto parsed = kr::data::parseMapObjectRules(
        R"({"objects": [{"id": 3, "tree": true}, {"id": 4, "killByRoad": "west", "tree": false}, {"id": 5}]})");
    INFO(parsed.error.toString());
    REQUIRE(parsed.ok());
    CHECK(parsed.table.at(3).tree);
    CHECK_FALSE(parsed.table.at(4).tree);
    CHECK(parsed.table.at(4).killByRoad == KillByRoad::West);
    CHECK_FALSE(parsed.table.at(5).tree);
    CHECK_FALSE(parsed.table.at(6).tree);
}

TEST_CASE("every KaM Remake campaign mission parses", "[data][mission][kam]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    std::size_t missions = 0;
    std::size_t encoded = 0;
    for (const auto& entry : fs::recursive_directory_iterator(fs::path(kamDir) / "Campaigns")) {
        if (!entry.is_regular_file() || entry.path().extension() != ".dat") {
            continue;
        }
        INFO(entry.path().string());
        const auto read = kr::data::readMission(entry.path());
        REQUIRE(read.ok());
        CHECK_FALSE(read.script.commands.empty());
        ++missions;
        encoded += read.script.encoded ? 1 : 0;
    }
    CHECK(missions > 0);
    WARN(std::to_string(missions) + " campaign missions, " + std::to_string(encoded) + " XOR-encoded");
}

TEST_CASE("map_objects.json holds the KaM Remake field stages", "[data][objects]") {
    const auto read = kr::data::readMapObjectRules(KR_OBJECTS_ASSETS_DIR "/map_objects.json");
    REQUIRE(read.ok());
    using kr::data::FieldStage;
    const auto& fields = read.table.fields;
    CHECK(fields.corn == std::vector<FieldStage>{{62, true, 255, 0, false},
                                                 {61, true, 255, 1, false, 3},
                                                 {59, false, 255, 7, false, 2},
                                                 {60, false, 255, 11, false, 5},
                                                 {60, false, 58, 22, false, 5},
                                                 {60, false, 59, 255, false},
                                                 {63, false, 255, 0, true}});
    CHECK(fields.wine == std::vector<FieldStage>{{55, false, 54, 1, false, 3},
                                                 {55, false, 55, 8, false},
                                                 {55, false, 56, 17, false, 4},
                                                 {55, false, 57, 255, false}});
    CHECK(fields.cornRipenAt == 32);
    CHECK(fields.wineRipenAt == 25);
}

TEST_CASE("map_objects.json maps field ages to the visual stages (economy-g3-production.md F1)",
          "[data][objects]") {
    const auto read = kr::data::readMapObjectRules(KR_OBJECTS_ASSETS_DIR "/map_objects.json");
    REQUIRE(read.ok());
    const auto& fields = read.table.fields;
    using kr::data::fieldStageIndex;
    using Stage = std::optional<std::size_t>;
    const auto corn = [&](std::uint8_t age, bool stubble = false) {
        return fieldStageIndex(fields.corn, age, stubble);
    };
    const auto wine = [&](std::uint8_t age) { return fieldStageIndex(fields.wine, age, false); };
    CHECK(corn(0) == Stage{0});
    CHECK(corn(0, true) == Stage{6});
    CHECK(corn(1) == Stage{1});
    CHECK(corn(6) == Stage{1});
    CHECK(corn(7) == Stage{2});
    CHECK(corn(10) == Stage{2});
    CHECK(corn(11) == Stage{3});
    CHECK(corn(21) == Stage{3});
    CHECK(corn(22) == Stage{4});
    CHECK(corn(254) == Stage{4});
    CHECK(corn(255) == Stage{5});
    CHECK(corn(5, true) == std::nullopt); // stubble lies at age 0 only
    CHECK(wine(0) == std::nullopt);
    CHECK(wine(1) == Stage{0});
    CHECK(wine(7) == Stage{0});
    CHECK(wine(8) == Stage{1});
    CHECK(wine(24) == Stage{2});
    CHECK(wine(255) == Stage{3});
    CHECK(fieldStageIndex(fields.wine, 0, true) == std::nullopt);
}

TEST_CASE("parseMapObjectRules reads field stages and rejects bad ones", "[data][objects]") {
    constexpr std::string_view kCorn = R"({"objects": [], "fields": {"corn": [{"tile": 7, "object": "keep", )"
                                       R"("fromAge": 0}, {"tile": 8, "fromAge": 255}, )";
    const auto read = kr::data::parseMapObjectRules(
        std::string(kCorn) + R"({"tile": 9, "stubble": true}], "ripenAt": {"corn": 32}}})");
    REQUIRE(read.ok());
    CHECK(read.table.fields.cornRipenAt == 32);
    REQUIRE(read.table.fields.corn.size() == 3);
    CHECK(read.table.fields.corn[0].keepObject);
    CHECK(read.table.fields.corn[2].stubble);
    CHECK(read.table.fields.wine.empty());
    const auto parse = [](std::string_view json) { return kr::data::parseMapObjectRules(json).ok(); };
    const auto withRipen = [&](std::string_view ripen) {
        return std::string(kCorn) + R"({"tile": 9, "stubble": true}], "ripenAt": )" + std::string(ripen) +
               "}}";
    };
    CHECK_FALSE(parse(std::string(kCorn) + R"({"tile": 9, "stubble": true}]}})")); // no ripenAt
    CHECK_FALSE(parse(withRipen(R"({"wine": 25})")));                              // none for corn
    CHECK_FALSE(parse(withRipen(R"({"corn": 255})")));
    CHECK_FALSE(parse(withRipen(R"({"corn": 0})"))); // not above the stage at age 0
    CHECK(parse(withRipen(R"({"corn": 1})")));
    const auto drawn = kr::data::parseMapObjectRules(
        R"({"objects": [], "fields": {"wine": [{"tile": 7, "fromAge": 1, "missionDraw": 3}, )"
        R"({"tile": 8, "fromAge": 255}], "ripenAt": {"wine": 25}}})");
    REQUIRE(drawn.ok());
    CHECK(drawn.table.fields.wine[0].missionDraw == 3);
    CHECK(drawn.table.fields.wine[1].missionDraw == 0);
    const auto wineDraw = [&](std::string_view draw) {
        return parse(R"({"objects": [], "fields": {"wine": [{"tile": 7, "fromAge": 1, "missionDraw": )" +
                     std::string(draw) + R"(}, {"tile": 8, "fromAge": 255}], "ripenAt": {"wine": 25}}})");
    };
    CHECK(wineDraw("24"));                                        // ages 1..24, all below the jump to ripe
    CHECK_FALSE(wineDraw("25"));                                  // age 25 would already be ripe
    CHECK_FALSE(parse(std::string(kCorn) + R"({"tile": 9}]}})")); // no stubble
    CHECK_FALSE(
        parse(std::string(kCorn) + R"({"tile": 9, "stubble": true, "fromAge": 0}]}})")); // aged stubble
    CHECK_FALSE(parse(
        R"({"objects": [], "fields": {"corn": [{"tile": 7, "fromAge": 0}, {"tile": 9, "stubble": true}]}})")); // no ripe
    CHECK_FALSE(
        parse(R"({"objects": [], "fields": {"wine": [{"tile": 7, "fromAge": 8}, {"tile": 8, "fromAge": 8}, )"
              R"({"tile": 9, "fromAge": 255}]}})")); // not ascending
    CHECK_FALSE(parse(
        R"({"objects": [], "fields": {"wine": [{"tile": 7, "fromAge": 255}, {"tile": 9, "stubble": true}]}})"));
    CHECK_FALSE(parse(R"({"objects": [], "fields": {"corn": [{"tile": 7, "object": "x"}]}})"));
    CHECK_FALSE(parse(R"({"objects": [], "fields": {"rye": []}})"));
    CHECK_FALSE(parse(R"({"objects": [], "fields": {"wine": [{"object": 54, "fromAge": 255}]}})"));
}

TEST_CASE("parseMapObjectRules requires ascending treeAges when trees are listed", "[data][objects]") {
    constexpr std::string_view kTrees =
        R"({"objects": [], "trees": [{"age1": 88, "age2": 89, "age3": 90, "full": 90, "fall": 91, "stump": 37}])";
    const auto read = kr::data::parseMapObjectRules(
        std::string(kTrees) + R"(, "treeAges": {"age1": 1, "age2": 12, "age3": 25, "full": 40}})");
    REQUIRE(read.ok());
    CHECK(read.table.treeAges == kr::data::TreeAges{.age1 = 1, .age2 = 12, .age3 = 25, .full = 40});
    CHECK_FALSE(kr::data::parseMapObjectRules(std::string(kTrees) + "}").ok());
    CHECK_FALSE(kr::data::parseMapObjectRules(
                    std::string(kTrees) + R"(, "treeAges": {"age1": 1, "age2": 25, "age3": 12, "full": 40}})")
                    .ok());
    CHECK_FALSE(kr::data::parseMapObjectRules(
                    std::string(kTrees) + R"(, "treeAges": {"age1": 0, "age2": 12, "age3": 25, "full": 40}})")
                    .ok());
}

TEST_CASE("parseMapObjectRules reads sapling sets and rejects bad ones", "[data][objects]") {
    const std::string trees =
        R"({"objects": [], "trees": [{"age1": 88, "age2": 89, "age3": 90, "full": 90, "fall": 91, "stump": 37},)"
        R"( {"age1": 97, "age2": 98, "age3": 99, "full": 100, "fall": 101, "stump": 41}],)"
        R"( "treeAges": {"age1": 1, "age2": 12, "age3": 25, "full": 40}, "saplings": )";
    const auto read = kr::data::parseMapObjectRules(trees + R"([{"kinds": [1, 2], "species": [0, 1]}]})");
    REQUIRE(read.ok());
    CHECK(read.table.saplings == std::vector<kr::data::SaplingSet>{{.kinds = {1, 2}, .species = {0, 1}}});
    CHECK_FALSE(kr::data::parseMapObjectRules(
                    trees + R"([{"kinds": [1, 2], "species": [0]}, {"kinds": [2], "species": [1]}]})")
                    .ok());
    CHECK_FALSE(kr::data::parseMapObjectRules(trees + R"([{"kinds": [1], "species": [2]}]})").ok());
    CHECK_FALSE(kr::data::parseMapObjectRules(trees + R"([{"kinds": [1], "species": []}]})").ok());

    // Kind numbers must exist in the terrain kind table (audit: parsers, finding 2).
    const std::string set = R"([{"kinds": [1, 2], "species": [0]}]})";
    CHECK(kr::data::parseMapObjectRules(trees + set, 3).ok());
    CHECK_FALSE(kr::data::parseMapObjectRules(trees + set, 2).ok());
    CHECK_FALSE(kr::data::parseMapObjectRules(trees + set, 0).ok());
}
