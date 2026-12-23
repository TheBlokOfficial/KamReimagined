#include "scenario_support.hpp"

#include <kr/content/kr_map.hpp>
#include <kr/content/map_catalog.hpp>
#include <kr/content/map_files.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/core/binary_stream.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/data/deflate.hpp>
#include <kr/data/json.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>

namespace {

    namespace fs = std::filesystem;
    using kr::content::MapDocument;
    using kr::content::MapError;
    using kr::sim::TerrainKind;

    constexpr std::int32_t kWidth = 12;
    constexpr std::int32_t kHeight = 10;

    const std::vector<kr::data::TileDefinition> kTiles(300);
    template <class Result> Result checked(Result result) {
        INFO(result.error.toString());
        REQUIRE(result.ok());
        return result;
    }

    const kr::content::KrMapRules& rules() {
        static const auto houses = checked(kr::data::readHouseTypes(KR_HOUSES_ASSETS_DIR "/houses.json"));
        static const auto units = checked(kr::data::readUnitTypes(KR_UNITS_ASSETS_DIR "/units.json"));
        static const auto wares = checked(kr::data::readWares(KR_ASSETS_DIR "/wares/wares.json"));
        static const auto objects =
            checked(kr::data::readMapObjectRules(KR_OBJECTS_ASSETS_DIR "/map_objects.json"));
        static const std::vector<kr::data::Rgb8> colors{{200, 0, 0}, {0, 200, 0}, {0, 0, 200}};
        static const kr::content::KrMapRules result{.tiles = kTiles,
                                                    .houses = houses.table,
                                                    .units = units.table,
                                                    .wares = wares.table,
                                                    .fieldStages = objects.table.fields,
                                                    .playerColors = colors};
        return result;
    }

    std::uint8_t houseType(const char* key) {
        const auto& types = rules().houses.types;
        const auto found = std::ranges::find(types, std::string(key), &kr::data::HouseTypeDefinition::key);
        REQUIRE(found != types.end());
        return found->id;
    }

    kr::sim::UnitType unitType(const char* key) {
        const auto id = rules().units.idOfKey(key);
        REQUIRE(id);
        return static_cast<kr::sim::UnitType>(*id);
    }

    fs::path freshDir(const char* name) {
        const fs::path dir = fs::temp_directory_path() / name;
        fs::remove_all(dir);
        fs::create_directories(dir);
        return dir;
    }

    void writeFile(const fs::path& path, std::string_view text) {
        std::ofstream stream(path, std::ios::binary | std::ios::trunc);
        stream.write(text.data(), static_cast<std::streamsize>(text.size()));
    }

    std::string readFile(const fs::path& path) {
        auto text = kr::data::readTextFile(path);
        REQUIRE(text);
        return *text;
    }

    MapDocument documentOf(kr::sim::Terrain terrain) {
        return {.map = {.terrain = std::move(terrain),
                        .look = {},
                        .houses = {},
                        .playerColors = {},
                        .units = {},
                        .groups = {},
                        .groupOrders = {},
                        .alliances = {},
                        .houseLocks = {},
                        .fields = {}}};
    }

    // Every section of the .krmap file, with every optional value set somewhere.
    void addContent(MapDocument& document) {
        using kr::content::MissionGoalKind;
        using kr::sim::Direction;
        document.meta = {.title = "Twin Lakes",
                         .description = "Two players,\none ford \xC5\x82",
                         .author = "us",
                         .playableAsSp = true,
                         .special = true,
                         .coop = true,
                         .blockTeams = true,
                         .blockColors = true,
                         .blockFullMapPreview = true,
                         .locations = {{.human = true, .advancedAi = true}, {.classicAi = true}},
                         .defaultHuman = 1};
        auto& map = document.map;
        for (std::size_t i = 0; i < rules().playerColors.size(); ++i) {
            map.playerColors[i] = rules().playerColors[i];
        }
        map.playerColors[0] = {1, 2, 3};
        map.centerScreens[1] = kr::sim::TilePos{kWidth, kHeight};
        map.fightMode = true;

        kr::content::MissionHouse store{.type = houseType("store"), .owner = 0, .x = 3, .y = 5};
        store.stock[0] = 65535;
        store.stock[27] = 1;
        store.repair = true;
        kr::content::MissionHouse mill{.type = houseType("mill"), .owner = 1, .x = 8, .y = 5};
        mill.input[9] = 4;
        mill.output[11] = 5;
        kr::content::MissionHouse barracks{.type = houseType("barracks"), .owner = 0, .x = 6, .y = 3};
        barracks.recruits = 2;
        map.houses = {store, mill, barracks};

        const std::int32_t full = rules().units.rules.maxCondition;
        map.units = {{.command = 0,
                      .type = unitType("serf"),
                      .owner = 0,
                      .tile = {0, 7},
                      .direction = Direction::NW,
                      .condition = full},
                     {.command = 2,
                      .type = static_cast<kr::sim::UnitType>(*rules().units.rules.fishType),
                      .owner = kr::sim::kNatureOwner,
                      .tile = {11, 9},
                      .condition = 1,
                      .fishCount = 9}};
        const kr::sim::UnitType militia = unitType("militia");
        map.groups = {{.command = 1,
                       .owner = 1,
                       .direction = Direction::E,
                       .unitsPerRow = 2,
                       .members = {{militia, {5, 7}, 50}, {militia, {6, 7}, 50}}},
                      {.command = 3, .owner = 0, .members = {{militia, {1, 8}, 0}}}};
        map.groupOrders = {{.group = 0, .tile = {kWidth, 2}, .direction = Direction::W},
                           {.group = 1, .tile = {2, 2}, .direction = std::nullopt}};
        map.fields = {{.tile = {10, 0}, .kind = kr::sim::FieldKind::Corn, .stage = 1},
                      {.tile = {0, 9}, .kind = kr::sim::FieldKind::Wine, .stage = 0}};
        map.alliances = {{.hand = 0, .other = 1, .alliance = kr::sim::Alliance::Ally},
                         {.hand = 1, .other = 26, .alliance = kr::sim::Alliance::Enemy}};
        map.houseLocks = {{.hand = 0, .type = houseType("mill"), .mode = kr::sim::HouseLock::Blocked},
                          {.hand = 1, .mode = kr::sim::HouseLock::Granted, .all = true}};
        map.unitLocks = {{.hand = 0, .type = 14}, {.hand = 0, .type = 14, .townHall = true}};
        map.tradeLocks = {{.hand = 1, .ware = 7}};
        map.unlockRules = {{.hand = 0,
                            .when = houseType("mill"),
                            .type = houseType("store"),
                            .mode = kr::sim::HouseLock::Default}};
        map.goals = {{.hand = 0, .kind = MissionGoalKind::Victory, .condition = 3, .target = 1},
                     {.hand = 1, .kind = MissionGoalKind::Survive, .condition = 4, .target = 1}};
        map.clearUps = {{.hand = 0, .all = true, .at = {}, .radius = 0},
                        {.hand = 1, .all = false, .at = {2, 3}, .radius = 12}};
        kr::data::AiSetup ai;
        ai.startX = 4;
        ai.startY = 6;
        ai.troops[2] = {.groupSize = 12, .unitsPerRow = 4};
        ai.defence = {{.x = 7,
                       .y = 8,
                       .direction = 6,
                       .groupType = kr::data::UnitGroupType::Ranged,
                       .radius = 20,
                       .backLine = true}};
        ai.attacks = {{.type = kr::data::AiAttackType::Repeating,
                       .counter = 4'000'000'000U,
                       .total = 30,
                       .groupAmounts = {1, 2, 3, 4},
                       .takeAll = true,
                       .target = kr::data::AiAttackTarget::Position,
                       .x = 3,
                       .y = 4}};
        ai.armyType = kr::data::AiArmyType::Iron;
        ai.equipRateIron = 1;
        ai.equipRateLeather = 2;
        ai.maxSoldiers = -1;
        ai.noBuild = true;
        map.aiSetups[1] = ai;
    }

    // Everything of OriginalMap the files hold besides terrain and look, and the meta data. Command numbers
    // only order units and groups, so their order is compared.
    void checkSameContent(const MapDocument& a, const MapDocument& b) {
        const auto& left = a.map;
        const auto& right = b.map;
        CHECK(a.meta == b.meta);
        CHECK(left.houses == right.houses);
        CHECK(left.playerColors == right.playerColors);
        CHECK(left.centerScreens == right.centerScreens);
        CHECK(left.fightMode == right.fightMode);
        CHECK(left.aiSetups == right.aiSetups);
        CHECK(left.fields == right.fields);
        CHECK(left.alliances == right.alliances);
        CHECK(left.houseLocks == right.houseLocks);
        CHECK(left.unlockRules == right.unlockRules);
        CHECK(left.unitLocks == right.unitLocks);
        CHECK(left.tradeLocks == right.tradeLocks);
        CHECK(left.goals == right.goals);
        CHECK(left.clearUps == right.clearUps);
        CHECK(left.groupOrders == right.groupOrders);
        REQUIRE(left.units.size() == right.units.size());
        REQUIRE(left.groups.size() == right.groups.size());
        for (std::size_t i = 0; i < left.units.size(); ++i) {
            INFO("unit " << i);
            kr::content::MissionUnit unit = right.units[i];
            unit.command = left.units[i].command;
            CHECK(left.units[i] == unit);
        }
        for (std::size_t i = 0; i < left.groups.size(); ++i) {
            INFO("group " << i);
            const auto& x = left.groups[i];
            const auto& y = right.groups[i];
            CHECK(x.owner == y.owner);
            CHECK(x.direction == y.direction);
            CHECK(x.unitsPerRow == y.unitsPerRow);
            REQUIRE(x.members.size() == y.members.size());
            for (std::size_t m = 0; m < x.members.size(); ++m) {
                CHECK(x.members[m].type == y.members[m].type);
                CHECK(x.members[m].tile == y.members[m].tile);
                CHECK(x.members[m].condition == y.members[m].condition);
            }
            // The groups stand between the same units.
            const auto before = [](const std::vector<kr::content::MissionUnit>& units,
                                   std::uint32_t command) {
                return std::ranges::count_if(units, [&](const auto& u) { return u.command < command; });
            };
            CHECK(before(left.units, x.command) == before(right.units, y.command));
        }
    }

    // Every layer holds something other than its default, a Custom vertex and a tile without a saved look
    // included.
    MapDocument makeDocument() {
        kr::sim::Terrain terrain(kWidth, kHeight);
        for (std::int32_t y = 0; y <= kHeight; ++y) {
            for (std::int32_t x = 0; x <= kWidth; ++x) {
                terrain.setVertexHeight(x, y, static_cast<std::uint8_t>(x * 40 + y));
                terrain.setVertexKind(x, y, static_cast<TerrainKind>((x + y) % 5));
                // Never Custom, which the variant without a look may not hold.
                terrain.setVertexGround(x, y, static_cast<TerrainKind>((x + y + 1) % 4 + 1));
                terrain.setVertexTarget(x, y, static_cast<std::uint8_t>(x * 3 + y * 7));
            }
        }
        terrain.setTileObject(1, 1, 7);
        terrain.setTileOverlay(2, 1, kr::sim::TileOverlay::Road);
        terrain.setRoadOwner(2, 1, 1);
        terrain.setDeposit(3, 1, kr::sim::encodeDeposit({kr::data::DepositResource::Iron, 3, false}));
        terrain.setTileBase(4, 2, kr::sim::kTileBaseSet | 0x03);
        terrain.setMineSite(0, 2, kr::sim::kMineSiteGold);

        MapDocument document = documentOf(std::move(terrain));
        auto& look = document.map.look;
        look.looks.resize(kWidth * kHeight);
        look.looks[0].baseTile = 0xFFFF;
        look.looks[1] = {.baseTile = 299,
                         .rotation = 3,
                         .blendingLvl = 15,
                         .layers = {{{.kind = 2, .maskImage = 19, .rotation = 3, .corners = 15}}}};
        look.kindSnapshot.assign((kWidth + 1) * (kHeight + 1), 4);
        look.styles.assign(kWidth * kHeight, 0);
        look.styles[1] = kr::data::makeTileStyle(3, false);
        addContent(document);
        return document;
    }

    void checkSame(const MapDocument& a, const MapDocument& b) {
        const auto& left = a.map.terrain;
        const auto& right = b.map.terrain;
        REQUIRE(left.width() == right.width());
        REQUIRE(left.height() == right.height());
        CHECK(std::ranges::equal(left.heights(), right.heights()));
        CHECK(std::ranges::equal(left.kinds(), right.kinds()));
        CHECK(std::ranges::equal(left.ground(), right.ground()));
        CHECK(std::ranges::equal(left.target(), right.target()));
        CHECK(std::ranges::equal(left.objects(), right.objects()));
        CHECK(std::ranges::equal(left.overlays(), right.overlays()));
        CHECK(std::ranges::equal(left.roadOwners(), right.roadOwners()));
        CHECK(std::ranges::equal(left.locks(), right.locks()));
        CHECK(std::ranges::equal(left.tileBases(), right.tileBases()));
        CHECK(std::ranges::equal(left.mineSites(), right.mineSites()));
        CHECK(std::ranges::equal(left.deposits(), right.deposits()));
        CHECK(a.map.look.looks == b.map.look.looks);
        CHECK(a.map.look.kindSnapshot == b.map.look.kindSnapshot);
        CHECK(a.map.look.styles == b.map.look.styles);
        checkSameContent(a, b);
        CHECK(right.tileWrites().empty());
        CHECK(right.vertexWrites().empty());
    }

    struct Layer {
        std::string name;
        std::vector<std::byte> raw;
        std::uint32_t rawSize = 0;
        std::vector<std::byte> stream; // used instead of compressing `raw` when not empty
    };

    // A written pair taken apart, to be broken and put together again.
    struct Parts {
        std::uint32_t magic = 0;
        std::uint32_t version = 0;
        std::uint32_t width = 0;
        std::uint32_t height = 0;
        std::vector<Layer> layers;
        std::string trailing;
        std::string json; // "{hash}" stands for the hash of the layer file
        std::optional<std::uint16_t> layerCount;

        Layer& layer(std::string_view name) {
            const auto it = std::ranges::find(layers, name, &Layer::name);
            REQUIRE(it != layers.end());
            return *it;
        }

        std::string layerFile() const {
            kr::core::BinaryWriter writer;
            writer.writeHeader(magic, version);
            writer.writeU32(width);
            writer.writeU32(height);
            writer.writeU16(layerCount.value_or(static_cast<std::uint16_t>(layers.size())));
            for (const Layer& entry : layers) {
                writer.writeString(entry.name);
                writer.writeU32(entry.rawSize);
                writer.writeBytes(entry.stream.empty() ? kr::data::deflate(entry.raw) : entry.stream);
            }
            const auto& bytes = writer.buffer();
            return std::string(reinterpret_cast<const char*>(bytes.data()), bytes.size()) + trailing;
        }

        // Writes the pair and returns the path of the .krmap.
        fs::path write(const fs::path& dir) const {
            const std::string file = layerFile();
            kr::core::StateHasher hasher;
            hasher.addBytes(std::as_bytes(std::span(file.data(), file.size())));
            char hash[17];
            std::snprintf(hash, sizeof(hash), "%016llx", static_cast<unsigned long long>(hasher.value()));
            std::string text = json;
            if (const auto at = text.find("{hash}"); at != std::string::npos) {
                text.replace(at, 6, hash);
            }
            writeFile(dir / "m.krlayers", file);
            writeFile(dir / "m.krmap", text);
            return dir / "m.krmap";
        }
    };

    Parts takeApart(const fs::path& dir) {
        const std::string file = readFile(dir / "m.krlayers");
        kr::core::BinaryReader reader(std::as_bytes(std::span(file.data(), file.size())));
        Parts parts;
        parts.magic = reader.readU32();
        parts.version = reader.readU32();
        parts.width = reader.readU32();
        parts.height = reader.readU32();
        parts.layers.resize(reader.readU16());
        for (Layer& layer : parts.layers) {
            layer.name = reader.readString();
            layer.rawSize = reader.readU32();
            auto inflated = kr::data::inflate(reader.readBytes(), layer.rawSize);
            REQUIRE(inflated.ok());
            layer.raw = std::move(inflated.bytes);
        }
        REQUIRE(reader.ok());
        parts.json = readFile(dir / "m.krmap");
        const std::size_t hash = parts.json.find("\"layersHash\": \"") + 15;
        parts.json.replace(hash, 16, "{hash}");
        return parts;
    }

    struct Broken {
        const char* rule;
        MapError error;
        std::function<void(Parts&)> apply;
        const char* message = nullptr; // where the error alone does not tell the rule apart
    };

    std::function<void(Parts&)> json(std::string text) {
        return [text = std::move(text)](Parts& parts) { parts.json = text; };
    }

    // Replaces the first `from` of the JSON file; the case is void when there is none.
    std::function<void(Parts&)> edit(std::string from, std::string to) {
        return [from = std::move(from), to = std::move(to)](Parts& parts) {
            const std::size_t at = parts.json.find(from);
            INFO("looking for " << from);
            REQUIRE(at != std::string::npos);
            parts.json.replace(at, from.size(), to);
        };
    }

    std::string repeated(std::string_view text, int times) {
        std::string result;
        for (int i = 0; i < times; ++i) {
            result += text;
        }
        return result;
    }

    std::function<void(Parts&)> byteOf(const char* layer, std::size_t at, int value) {
        return [=](Parts& parts) { parts.layer(layer).raw.at(at) = static_cast<std::byte>(value); };
    }

    std::function<void(Parts&)> without(std::string name) {
        return [name = std::move(name)](Parts& parts) {
            std::erase_if(parts.layers, [&](const Layer& layer) { return layer.name == name; });
        };
    }

}

TEST_CASE("a map reads back as written and writes the same bytes again", "[content][kr_map]") {
    const fs::path dir = freshDir("kr_map_round_trip");
    const bool withLook = GENERATE_COPY(true, false);
    MapDocument document = makeDocument();
    if (!withLook) {
        document.map.look = {};
        // Custom needs a look.
        for (std::int32_t y = 0; y <= kHeight; ++y) {
            for (std::int32_t x = 0; x <= kWidth; ++x) {
                if (document.map.terrain.kindAt(x, y) == TerrainKind::Custom) {
                    document.map.terrain.setVertexKind(x, y, TerrainKind::Grass);
                }
            }
        }
        // The kind writes cleared the base override and mine site of the tiles around them.
        document.map.terrain.setTileBase(4, 2, kr::sim::kTileBaseSet | 0x03);
        document.map.terrain.setMineSite(0, 2, kr::sim::kMineSiteGold);
        document.map.terrain.clearTileWrites();
        document.map.terrain.clearVertexWrites();
    }
    REQUIRE(kr::content::writeKrMap(dir / "first", "m", document, rules()).empty());

    const auto read = kr::content::readKrMap(dir / "first" / "m.krmap", rules());
    REQUIRE(read.ok());
    CHECK(read.issues.empty());
    checkSame(document, *read.document);

    REQUIRE(kr::content::writeKrMap(dir / "second", "m", *read.document, rules()).empty());
    for (const char* file : {"m.krmap", "m.krlayers"}) {
        CHECK(readFile(dir / "first" / file) == readFile(dir / "second" / file));
    }
}

TEST_CASE("the map's fog setting reads back, and a map without one has no keys for it", "[content][kr_map]") {
    const fs::path dir = freshDir("kr_map_fog");
    MapDocument document = makeDocument();
    REQUIRE(kr::content::writeKrMap(dir / "none", "m", document, rules()).empty());
    CHECK(readFile(dir / "none" / "m.krmap").find("Fog\"") == std::string::npos);
    CHECK_FALSE(kr::content::readKrMap(dir / "none" / "m.krmap", rules()).document->meta.fog);

    document.meta.fog = kr::content::MapFog{.dynamic = false, .locked = true};
    REQUIRE(kr::content::writeKrMap(dir / "set", "m", document, rules()).empty());
    const auto read = kr::content::readKrMap(dir / "set" / "m.krmap", rules());
    REQUIRE(read.ok());
    CHECK(read.document->meta.fog == document.meta.fog);
    const auto summary = kr::content::readKrMapSummary(dir / "set" / "m.krmap", {});
    REQUIRE(summary);
    CHECK(summary->meta.fog == document.meta.fog);
}

TEST_CASE("a map without unit and trade lock sections reads as having none", "[content][kr_map]") {
    const fs::path dir = freshDir("kr_map_without_locks");
    MapDocument document = makeDocument();
    document.map.unitLocks = {};
    document.map.tradeLocks = {};
    REQUIRE(kr::content::writeKrMap(dir, "m", document, rules()).empty());
    Parts parts = takeApart(dir);
    // The writer states both sections even when they are empty.
    for (const std::string section : {"unitLocks", "tradeLocks"}) {
        const std::size_t begin = parts.json.find("\"" + section + "\"");
        REQUIRE(begin != std::string::npos);
        parts.json.erase(begin, parts.json.find(',', begin) + 1 - begin);
    }

    const auto read = kr::content::readKrMap(parts.write(dir), rules());
    REQUIRE(read.ok());
    CHECK(read.issues.empty());
    checkSame(document, *read.document);
}

TEST_CASE("a map without the road owner layer reads with neutral roads", "[content][kr_map]") {
    const fs::path dir = freshDir("kr_map_without_road_owners");
    MapDocument document = makeDocument();
    REQUIRE(kr::content::writeKrMap(dir, "m", document, rules()).empty());
    Parts parts = takeApart(dir);
    without("roadOwner")(parts);
    document.map.terrain.setRoadOwner(2, 1, kr::sim::kRoadOwnerNone);

    const auto read = kr::content::readKrMap(parts.write(dir), rules());
    REQUIRE(read.ok());
    checkSame(document, *read.document);
}

TEST_CASE("a map without tile styles has no layer for them and reads as having none", "[content][kr_map]") {
    const fs::path dir = freshDir("kr_map_no_styles");
    MapDocument document = makeDocument();
    document.map.look.styles.assign(kWidth * kHeight, 0);
    REQUIRE(kr::content::writeKrMap(dir, "m", document, rules()).empty());
    Parts parts = takeApart(dir);
    CHECK(std::ranges::none_of(parts.layers, [](const Layer& layer) { return layer.name == "tileStyle"; }));
    const auto read = kr::content::readKrMap(dir / "m.krmap", rules());
    REQUIRE(read.ok());
    CHECK(read.document->map.look.styles.empty());

    document.map.look.styles[0] = 5; // a turn past the last one
    CHECK_FALSE(kr::content::writeKrMap(dir, "m", document, rules()).empty());
}

TEST_CASE("a broken map file is refused with its error", "[content][kr_map]") {
    const fs::path dir = freshDir("kr_map_broken");
    REQUIRE(kr::content::writeKrMap(dir, "m", makeDocument(), rules()).empty());
    const Parts valid = takeApart(dir);
    // The harness itself must give a readable pair, or every case below would pass for nothing.
    REQUIRE(kr::content::readKrMap(valid.write(dir), rules()).ok());

    const std::vector<Broken> cases{
        {"not JSON", MapError::BadJson, json("{")},
        {"root", MapError::BadJson, json("[]")},
        {"duplicate key", MapError::BadJson,
         json(R"({"formatVersion": 1, "size": [12, 10], "size": [12, 10], "layersHash": "{hash}"})")},
        {"unknown key", MapError::UnknownKey, edit("\"size\"", "\"sise\": 1, \"size\"")},
        {"no version", MapError::BadValue, json(R"({"size": [12, 10], "layersHash": "{hash}"})")},
        {"version 0", MapError::UnsupportedVersion, json(R"({"formatVersion": 0})")},
        {"newer version", MapError::UnsupportedVersion, json(R"({"formatVersion": 2, "new": 1})")},
        {"size shape", MapError::BadValue, json(R"({"formatVersion": 1, "size": [12], "layersHash": ""})")},
        {"size type", MapError::BadValue,
         json(R"({"formatVersion": 1, "size": [5.5, 10], "layersHash": ""})")},
        {"size 0", MapError::BadSize, json(R"({"formatVersion": 1, "size": [0, 10], "layersHash": ""})")},
        {"size over the edge", MapError::BadSize,
         json(R"({"formatVersion": 1, "size": [12, 1025], "layersHash": ""})")},
        {"no hash", MapError::BadValue, json(R"({"formatVersion": 1, "size": [12, 10]})")},
        {"wrong hash", MapError::LayerMismatch, edit("{hash}", "0000000000000000")},
        {"another size", MapError::LayerMismatch, [](Parts& p) { p.width = 6; }},
        {"magic", MapError::BadMagic, [](Parts& p) { p.magic ^= 1; }},
        {"layer version", MapError::UnsupportedVersion, [](Parts& p) { p.version = 2; }},
        {"too many layers", MapError::LayerCorrupt,
         [](Parts& p) { p.layerCount = static_cast<std::uint16_t>(65); }},
        {"count over the layers", MapError::LayerCorrupt,
         [](Parts& p) { p.layerCount = static_cast<std::uint16_t>(p.layers.size() + 1); }},
        {"unknown layer", MapError::UnknownLayer, [](Parts& p) { p.layer("object").name = "objects"; }},
        {"repeated layer", MapError::LayerCorrupt, [](Parts& p) { p.layers.push_back(p.layers.front()); }},
        {"trailing bytes", MapError::LayerCorrupt, [](Parts& p) { p.trailing = "x"; }},
        {"declared length", MapError::LayerCorrupt, [](Parts& p) { p.layer("height").rawSize += 1; }},
        {"inflates to more", MapError::LayerCorrupt,
         [](Parts& p) { p.layer("height").raw.resize(1U << 20U); }},
        {"inflates to less", MapError::LayerCorrupt, [](Parts& p) { p.layer("height").raw.pop_back(); }},
        {"not zlib", MapError::LayerCorrupt,
         [](Parts& p) { p.layer("height").stream = {std::byte{1}, std::byte{2}}; }},
        {"missing layer", MapError::MissingLayer, without("mineSite")},
        {"no ground", MapError::MissingLayer, without("ground")},
        {"no target", MapError::MissingLayer, without("target")},
        {"ground", MapError::BadValue, byteOf("ground", 1, 30)},
        {"look without kinds", MapError::MissingLayer, without("lookKinds")},
        {"kinds without look", MapError::MissingLayer, without("look")},
        {"kind", MapError::BadValue, byteOf("kind", 1, 30)},
        {"Custom without a look", MapError::BadValue,
         [](Parts& p) {
             without("look")(p);
             without("lookKinds")(p);
         }},
        {"overlay", MapError::BadValue, byteOf("overlay", 0, 7)},
        {"deposit", MapError::BadValue, byteOf("deposit", 0, 0x40)},
        {"tile base", MapError::BadValue, byteOf("tileBase", 0, 1)},
        {"mine site", MapError::BadValue, byteOf("mineSite", 0, 4)},
        {"look tile", MapError::BadValue, byteOf("look", 16 + 1, 2)}, // 299 -> 555
        {"look rotation", MapError::BadValue, byteOf("look", 2, 4)},
        {"look blending", MapError::BadValue, byteOf("look", 3, 16)},
        {"look layer kind", MapError::BadValue, byteOf("look", 4, 30)},
        {"look mask", MapError::BadValue, byteOf("look", 5, 20)},
        {"look layer rotation", MapError::BadValue, byteOf("look", 6, 4)},
        {"look corners", MapError::BadValue, byteOf("look", 7, 16)},
        {"look kinds", MapError::BadValue, byteOf("lookKinds", 0, 30)},
        {"bytes after a stream", MapError::LayerCorrupt,
         [](Parts& p) {
             Layer& layer = p.layer("height");
             layer.stream = kr::data::deflate(layer.raw);
             layer.stream.push_back(std::byte{0});
         }},
        {"nested duplicate key", MapError::BadJson, edit("\"title\"", "\"title\": \"\", \"title\"")},
        {"nested too deeply", MapError::BadJson,
         edit("\"title\": \"Twin Lakes\"", "\"title\": " + std::string(40, '[') + std::string(40, ']'))},
        {"missing section", MapError::BadValue,
         [](Parts& p) {
             const std::size_t from = p.json.find("\"goals\"");
             const std::size_t to = p.json.find("\"clearUps\"");
             REQUIRE(from < to);
             REQUIRE(to != std::string::npos);
             p.json.erase(from, to - from);
         }},
        {"unknown key of an entry", MapError::UnknownKey, edit("\"repair\"", "\"repairs\"")},
        {"text type", MapError::BadValue, edit("\"us\"", "1")},
        {"title length", MapError::BadValue, edit("Twin Lakes", std::string(201, 'a'))},
        {"description length", MapError::BadValue, edit("Two players", std::string(4001, 'a'))},
        {"control character", MapError::BadValue, edit("Twin Lakes", "a\\tb")},
        {"flag type", MapError::BadValue, edit("\"coop\": true", "\"coop\": 1")},
        {"too many locations", MapError::BadValue,
         edit("\"locations\": [", "\"locations\": [" + repeated("0,", 27))},
        {"colour", MapError::BadValue, edit("#010203", "#01020g")},
        {"camera", MapError::OutOfMap, edit("\"camera\":[12,10]", "\"camera\":[13,10]")},
        {"default human", MapError::BadValue, edit("\"defaultHuman\": 1", "\"defaultHuman\": 2")},
        {"house type", MapError::BadValue, edit("\"store\"", "\"castle\"")},
        {"house owner", MapError::BadValue, edit("\"store\",\"owner\":0", "\"store\",\"owner\":2")},
        {"house off the map", MapError::OutOfMap, edit("\"tile\":[3,5]", "\"tile\":[0,5]")},
        {"house far off the map", MapError::OutOfMap, edit("\"tile\":[3,5]", "\"tile\":[2147483647,5]")},
        {"houses overlap", MapError::Overlap, edit("\"tile\":[8,5]", "\"tile\":[4,5]")},
        {"stock amount", MapError::BadValue, edit("65535", "65536")},
        {"ware", MapError::BadValue, edit("\"stock\":{\"", "\"stock\":{\"x")},
        {"recruits", MapError::BadValue, edit("\"recruits\":2", "\"recruits\":256")},
        {"unit type", MapError::BadValue, edit("\"serf\"", "\"king\"")},
        {"unit owner", MapError::BadValue, edit("\"serf\",\"owner\":0", "\"serf\",\"owner\":\"nature\"")},
        {"animal owner", MapError::BadValue, edit("\"owner\":\"nature\"", "\"owner\":0")},
        {"unit off the map", MapError::OutOfMap, edit("\"tile\":[0,7]", "\"tile\":[12,7]")},
        {"units on one tile", MapError::Overlap, edit("\"tile\":[0,7]", "\"tile\":[5,7]")},
        {"unit direction", MapError::BadValue, edit("\"NW\"", "\"NNW\"")},
        {"condition", MapError::BadValue, edit("\"condition\":1,", "\"condition\":-1,")},
        {"fish count", MapError::BadValue, edit("\"fish\":9", "\"fish\":256")},
        {"group of citizens", MapError::BadValue, edit("\"group\":\"militia\"", "\"group\":\"serf\"")},
        {"per row", MapError::BadValue, edit("\"perRow\":2", "\"perRow\":3")},
        {"no members", MapError::BadValue, edit("\"members\":[[1,8]]", "\"members\":[]")},
        {"member off the map", MapError::OutOfMap, edit("[6,7]", "[6,10]")},
        {"march off the map", MapError::OutOfMap, edit("\"walkTo\":[2,2]", "\"walkTo\":[2,11]")},
        {"facing without march", MapError::BadValue, edit("\"walkTo\":[12,2],", "")},
        {"field off the map", MapError::OutOfMap, edit("\"tile\":[10,0]", "\"tile\":[10,-1]")},
        {"two fields on a tile", MapError::Overlap, edit("\"tile\":[10,0]", "\"tile\":[0,9]")},
        {"field under a house", MapError::Overlap, edit("\"tile\":[10,0]", "\"tile\":[3,5]")},
        {"field stage", MapError::BadValue, edit("\"stage\":1", "\"stage\":200")},
        {"alliance player", MapError::BadValue, edit("\"other\":26", "\"other\":27")},
        {"lock mode", MapError::BadValue, edit("\"blocked\"", "\"closed\"")},
        {"release with a type", MapError::BadValue,
         edit("\"releaseAll\":true", "\"releaseAll\":true,\"type\":\"mill\"")},
        {"goal condition", MapError::BadValue, edit("\"condition\":3", "\"condition\":5")},
        {"clear-up radius", MapError::BadValue, edit("\"radius\":12", "\"radius\":-1")},
        {"computer player", MapError::BadValue, edit("\"player\": 1,", "\"player\": 2,")},
        {"computer start", MapError::OutOfMap, edit("\"start\": [4,6]", "\"start\": [40,6]")},
        {"computer defence", MapError::OutOfMap, edit("\"tile\":[7,8]", "\"tile\":[70,8]")},
        {"troops", MapError::BadValue, edit("[12,4]", "[12]")},
        {"not UTF-8", MapError::BadJson, edit("Twin Lakes", "\xFF")},
        {"too many houses", MapError::BadValue, edit("\"houses\": [", "\"houses\": [" + repeated("0,", 9999)),
         "too many entries"},
        {"too many units", MapError::BadValue, edit("\"units\": [", "\"units\": [" + repeated("0,", 49997)),
         "too many entries"},
        // 50 000 entries, so that only the group members take the list over the limit.
        {"too many units with group members", MapError::BadValue,
         edit("\"units\": [",
              "\"units\": [" +
                  repeated(R"({"type":"serf","owner":0,"tile":[0,7],"dir":"N","condition":1},)", 49996)),
         "too many entries"},
    };
    for (const Broken& broken : cases) {
        INFO(broken.rule);
        Parts parts = valid;
        broken.apply(parts);
        const auto result = kr::content::readKrMap(parts.write(dir), rules());
        CHECK_FALSE(result.document);
        REQUIRE_FALSE(result.issues.empty());
        CHECK(result.issues.front().error == broken.error);
        if (broken.message != nullptr) {
            CHECK(result.issues.front().message == broken.message);
        }
    }
}

TEST_CASE("a cut, missing or oversized map file is refused", "[content][kr_map]") {
    const fs::path dir = freshDir("kr_map_cut");
    REQUIRE(kr::content::writeKrMap(dir, "m", makeDocument(), rules()).empty());
    const fs::path krmap = dir / "m.krmap";
    const std::string jsonText = readFile(krmap);
    const std::string layers = readFile(dir / "m.krlayers");
    const auto error = [&] {
        const auto result = kr::content::readKrMap(krmap, rules());
        REQUIRE_FALSE(result.document);
        REQUIRE_FALSE(result.issues.empty());
        return result.issues.front().error;
    };

    // Every byte would take too long for the file writes it needs.
    constexpr std::size_t kCutStep = 16;
    // Without its final line break the JSON is still whole.
    for (std::size_t length = 0; length + 1 < jsonText.size(); length += kCutStep) {
        INFO("json cut at " << length);
        writeFile(krmap, std::string_view(jsonText).substr(0, length));
        error();
    }
    writeFile(krmap, jsonText);
    for (std::size_t length = 0; length < layers.size(); length += kCutStep) {
        INFO("layers cut at " << length);
        writeFile(dir / "m.krlayers", std::string_view(layers).substr(0, length));
        error();
    }

    fs::resize_file(dir / "m.krlayers", kr::content::kKrMapMaxLayerBytes + 1);
    CHECK(error() == MapError::BadSize);
    fs::remove(dir / "m.krlayers");
    CHECK(error() == MapError::Unreadable);
    fs::resize_file(krmap, kr::content::kKrMapMaxJsonBytes + 1);
    CHECK(error() == MapError::BadSize);
    fs::remove(krmap);
    CHECK(error() == MapError::Unreadable);
}

TEST_CASE("a save in place stopped at any step leaves the old or the new map", "[content][kr_map]") {
    const fs::path dir = freshDir("kr_map_interrupted");
    const fs::path folder = dir / "m";
    const fs::path krmap = folder / "m.krmap";
    const fs::path layers = folder / "m.krlayers";
    const fs::path side = folder / "m.krlayers.new";
    // The two files of a finished save of the map with this corner height.
    struct Pair {
        std::string json;
        std::string layers;
    };
    const auto documentAt = [](std::uint8_t height) {
        MapDocument document = makeDocument();
        document.map.terrain.setVertexHeight(0, 0, height);
        return document;
    };
    const auto pairAt = [&](std::uint8_t height) {
        const fs::path out = dir / ("clean" + std::to_string(height));
        REQUIRE(kr::content::writeKrMap(out, "m", documentAt(height), rules()).empty());
        return Pair{readFile(out / "m.krmap"), readFile(out / "m.krlayers")};
    };
    const Pair before = pairAt(10);
    const Pair after = pairAt(20);
    const auto hashOfMap = [&] {
        const kr::content::MapCatalog catalog = kr::content::MapCatalog::scan(dir, {}, rules().playerColors);
        const auto found = std::ranges::find(catalog.maps(), "m", &kr::content::MapEntry::name);
        REQUIRE(found != catalog.maps().end());
        return kr::content::mapContentHash(*found);
    };
    const auto lay = [&](const Pair& pair) {
        fs::remove_all(folder);
        fs::create_directories(folder);
        writeFile(krmap, pair.json);
        writeFile(layers, pair.layers);
    };
    lay(before);
    const auto beforeHash = hashOfMap();
    lay(after);
    const auto afterHash = hashOfMap();
    REQUIRE(beforeHash != afterHash);
    const auto checkOpensAs = [&](std::uint8_t height) {
        const auto read = kr::content::readKrMap(krmap, rules());
        REQUIRE(read.ok());
        CHECK(read.document->map.terrain.heightAt(0, 0) == height);
        CHECK(hashOfMap() == (height == 10 ? beforeHash : afterHash));
    };
    const auto checkNextSaveCleansUp = [&] {
        REQUIRE(kr::content::writeKrMap(folder, "m", documentAt(30), rules()).empty());
        CHECK(kr::content::readKrMap(krmap, rules()).document->map.terrain.heightAt(0, 0) == 30);
        CHECK(std::distance(fs::directory_iterator(folder), fs::directory_iterator()) == 2);
    };

    SECTION("while the new layers are written") {
        lay(before);
        writeFile(folder / "m.krlayers.new.tmp", "half");
        checkOpensAs(10);
        checkNextSaveCleansUp();
    }
    SECTION("before the .krmap is replaced") {
        lay(before);
        writeFile(side, after.layers);
        writeFile(folder / "m.krmap.tmp", "half");
        checkOpensAs(10);
        checkNextSaveCleansUp();
    }
    SECTION("before the layers take their name") {
        lay(before);
        writeFile(side, after.layers);
        writeFile(krmap, after.json);
        checkOpensAs(20);
        checkNextSaveCleansUp();
    }
    // A folder under a temporary name makes that write fail.
    SECTION("a later save that fails keeps the map it found") {
        lay(before);
        writeFile(side, after.layers);
        writeFile(krmap, after.json);
        const char* blocked = GENERATE("m.krlayers.new.tmp", "m.krmap.tmp");
        fs::create_directory(folder / blocked);
        CHECK_FALSE(kr::content::writeKrMap(folder, "m", documentAt(30), rules()).empty());
        checkOpensAs(20);
        fs::remove(folder / blocked);
        checkNextSaveCleansUp();
    }
    fs::remove_all(dir);
}

TEST_CASE("a document the files cannot hold is not written", "[content][kr_map]") {
    const fs::path dir = freshDir("kr_map_refused");
    const std::vector<std::function<void(MapDocument&)>> breakers{
        [](MapDocument& d) { d.map.defaultGoals = kr::content::DefaultGoals::Build; },
        [](MapDocument& d) { d.map.events.events.emplace_back(); },
        [](MapDocument& d) { d.meta.title = "\xFF"; },
        [](MapDocument& d) { d.map.playerColors[2].g = 1; }, // no location 2
        [](MapDocument& d) { d.map.houses.emplace_back(d.map.houses.front()); },
        [](MapDocument& d) { d.map.groups[0].members[1].condition = 1; },
        [](MapDocument& d) { d.map.groupOrders.push_back(d.map.groupOrders.back()); },
        [](MapDocument& d) { d.map.terrain.setTileLock(0, 0, kr::sim::TileLock::House); },
        [](MapDocument& d) { d.map.look.looks.pop_back(); },
        [](MapDocument& d) { d.map.look.looks[0].rotation = 4; },
        [](MapDocument& d) { d.map.look = {}; }, // leaves a Custom vertex
        // What a match would drop: recruits outside a barracks, wares the house has no place for, and a
        // unit inside a house.
        [](MapDocument& d) { d.map.houses[0].recruits = 1; },
        [](MapDocument& d) { d.map.houses[1].stock[0] = 1; },
        [](MapDocument& d) { d.map.houses[1].input[0] = 1; },
        [](MapDocument& d) { d.map.houses[1].output[0] = 1; },
        [](MapDocument& d) { d.map.units[0].tile = {3, 5}; },
    };
    for (std::size_t i = 0; i < breakers.size(); ++i) {
        INFO("breaker " << i);
        MapDocument document = makeDocument();
        breakers[i](document);
        CHECK_FALSE(kr::content::writeKrMap(dir, "m", document, rules()).empty());
    }
    CHECK_FALSE(kr::content::writeKrMap(dir, "a/b", makeDocument(), rules()).empty());
    CHECK(fs::is_empty(dir));
}

TEST_CASE("a house's start values round trip, and a file without them has none", "[content][kr_map]") {
    const fs::path dir = freshDir("kr_map_house_start");
    MapDocument document = documentOf(kr::sim::Terrain(32, 16));
    const kr::content::MissionHouse plain{.type = houseType("store"), .owner = 0, .x = 3, .y = 5};
    std::ranges::copy(rules().playerColors, document.map.playerColors.begin());
    document.meta.locations = {{.human = true}};
    document.map.houses = {plain};
    for (const auto& issue : kr::content::writeKrMap(dir, "m", document, rules())) {
        FAIL(issue.where << ": " << issue.message);
    }
    const std::string json = readFile(dir / "m.krmap");
    for (const char* key : {"\"damage\"", "\"delivery\"", "\"closed\"", "\"flag\""}) {
        CHECK(json.find(key) == std::string::npos);
    }
    const auto old = kr::content::readKrMap(dir / "m.krmap", rules());
    REQUIRE(old.ok());
    CHECK(old.document->map.houses == std::vector{plain});

    kr::content::MissionHouse barracks{.type = houseType("barracks"), .owner = 0, .x = 10, .y = 5};
    barracks.damage = 40;
    barracks.deliveryMode = kr::sim::DeliveryMode::TakeOut;
    barracks.rallyPoint = kr::sim::TilePos{2, 9};
    kr::content::MissionHouse mill{.type = houseType("mill"), .owner = 0, .x = 18, .y = 5};
    mill.deliveryMode = kr::sim::DeliveryMode::Closed;
    mill.closedForWorker = true;
    document.map.houses = {barracks, mill};
    for (const auto& issue : kr::content::writeKrMap(dir, "m", document, rules())) {
        FAIL_CHECK(issue.where << ": " << issue.message);
    }
    const auto read = kr::content::readKrMap(dir / "m.krmap", rules());
    REQUIRE(read.ok());
    CHECK(read.document->map.houses == document.map.houses);
}

TEST_CASE("a damaged, closed house saves and loads with an equal hash", "[content][kr_map]") {
    const auto* data = kr::content::testing::scenarioData();
    if (data == nullptr) {
        SKIP("game data packs are not built");
    }
    const auto typeOf = [&](const char* key) {
        const auto& types = data->sim.houseTypes.types;
        return std::ranges::find(types, std::string(key), &kr::data::HouseTypeDefinition::key)->id;
    };
    kr::content::MissionHouse barracks{.type = typeOf("barracks"), .owner = 0, .x = 10, .y = 8};
    barracks.rallyPoint = kr::sim::TilePos{2, 12};
    barracks.deliveryMode = kr::sim::DeliveryMode::TakeOut;
    kr::content::MissionHouse mill{.type = typeOf("mill"), .owner = 0, .x = 20, .y = 8};
    mill.damage = 0xFFFF;
    mill.closedForWorker = true;
    MapDocument document = documentOf(kr::sim::Terrain(32, 16));
    document.map.houses = {barracks, mill};

    kr::content::PopulatedIds placed;
    kr::sim::World world =
        kr::content::buildWorld(document.map, data->sim, 1, kr::content::testing::testLogger(), &placed);
    const kr::sim::House* first = world.houses().get(placed.houses.at(0));
    const kr::sim::House* second = world.houses().get(placed.houses.at(1));
    REQUIRE((first != nullptr && second != nullptr));
    CHECK(first->rallyPoint == barracks.rallyPoint);
    CHECK(first->deliveryMode == kr::sim::DeliveryMode::TakeOut);
    CHECK(second->closedForWorker);
    CHECK(world.houseHealth(placed.houses.at(1)) == 1);

    kr::sim::World loaded = kr::content::makeRulesWorld(data->sim, 0);
    REQUIRE(kr::sim::loadWorld(kr::content::testing::saveToMemory(world), loaded) ==
            kr::core::ReadError::None);
    CHECK(kr::content::testing::stateHash(loaded) == kr::content::testing::stateHash(world));
}

// Every mission of the installation, as imported, must come back unchanged. Events and default goals are not
// stored and are dropped first.
// The committed pair was written by version 1 of the format and is never written again: a change of the
// format that stops an existing map from opening, or changes what it says, fails here.
TEST_CASE("a map file of format version 1 still opens with what it holds", "[content][kr_map]") {
    const fs::path dir = fs::path(KR_TEST_SCENARIOS_DIR).parent_path() / "maps";
    const auto read = kr::content::readKrMap(dir / "format1.krmap", rules());
    for (const auto& issue : read.issues) {
        FAIL_CHECK(issue.where << ": " << issue.message);
    }
    REQUIRE(read.ok());
    const auto& meta = read.document->meta;
    const auto& map = read.document->map;

    CHECK(meta.title == "Twin Lakes");
    CHECK(meta.author == "us");
    CHECK(meta.defaultHuman == 1);
    REQUIRE(meta.locations.size() == 2);
    CHECK(meta.locations[0].advancedAi);
    CHECK(map.playerColors[0] == kr::data::Rgb8{1, 2, 3});
    CHECK(map.centerScreens[1] == kr::sim::TilePos{12, 10});
    CHECK(map.fightMode);

    const kr::sim::Terrain& terrain = map.terrain;
    REQUIRE(terrain.width() == 12);
    REQUIRE(terrain.height() == 10);
    CHECK(terrain.heightAt(3, 2) == 122);
    CHECK(terrain.kindAt(2, 1) == static_cast<TerrainKind>(3));
    CHECK(terrain.objectAt(1, 1) == 7);
    CHECK(terrain.overlayAt(2, 1) == kr::sim::TileOverlay::Road);
    CHECK(terrain.roadOwnerAt(2, 1) == 1);
    CHECK(terrain.mineSites()[terrain.tileIndex(0, 2)] == kr::sim::kMineSiteGold);
    CHECK(map.look.looks.at(1).baseTile == 299);
    CHECK(map.look.styles.at(1) == kr::data::makeTileStyle(3, false));

    REQUIRE(map.houses.size() == 3);
    CHECK(map.houses[0].type == houseType("store"));
    CHECK(map.houses[0].stock[0] == 65535);
    CHECK(map.houses[0].repair);
    CHECK(map.houses[1].input[9] == 4);
    CHECK(map.houses[1].output[11] == 5);
    CHECK(map.houses[2].recruits == 2);
    REQUIRE(map.units.size() == 2);
    CHECK(map.units[0].type == unitType("serf"));
    CHECK(map.units[0].tile == kr::sim::TilePos{0, 7});
    CHECK(map.units[1].fishCount == 9);
    REQUIRE(map.groups.size() == 2);
    CHECK(map.groups[0].unitsPerRow == 2);
    CHECK(map.groups[0].members.size() == 2);
    REQUIRE(map.groupOrders.size() == 2);
    CHECK(map.groupOrders[0].tile == kr::sim::TilePos{12, 2});
    REQUIRE(map.fields.size() == 2);
    CHECK(map.fields[0].stage == 1);
    CHECK(map.alliances.size() == 2);
    CHECK(map.houseLocks.size() == 2);
    CHECK(map.unitLocks.size() == 2);
    REQUIRE(map.tradeLocks.size() == 1);
    CHECK(map.tradeLocks[0].ware == 7);
    CHECK(map.unlockRules.size() == 1);
    CHECK(map.goals.size() == 2);
    REQUIRE(map.clearUps.size() == 2);
    CHECK(map.clearUps[1].radius == 12);
    REQUIRE(map.aiSetups[1]);
    CHECK(map.aiSetups[1]->startX == 4);
    CHECK(map.aiSetups[1]->attacks.at(0).counter == 4'000'000'000U);
}

TEST_CASE("installed maps read back as imported", "[content][kr_map][kam][slow]") {
    const auto* data = kr::content::testing::scenarioData();
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (data == nullptr || kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }
    const kr::content::KrMapRules gameRules{.tiles = data->import.tileDefinitions,
                                            .houses = data->sim.houseTypes,
                                            .units = data->sim.unitDefinitions.types,
                                            .wares = data->sim.wares,
                                            .fieldStages = data->sim.fieldStages,
                                            .playerColors = data->import.playerColors};
    const auto missionRules = kr::content::makeMissionRules(data->sim, data->import);
    const fs::path dir = freshDir("kr_map_installed");
    std::size_t maps = 0;
    for (const char* root : {"Campaigns", "Maps", "MapsMP"}) {
        std::error_code error;
        for (const auto& entry : fs::recursive_directory_iterator(fs::path(kamDir) / root, error)) {
            fs::path path = entry.path();
            if (path.extension() != ".map" || !fs::exists(fs::path(path).replace_extension(".dat"))) {
                continue;
            }
            std::string note;
            auto loaded = kr::content::loadMapFile(path, data->import.transitions, &missionRules, note);
            if (!loaded.ok() || !note.empty()) {
                continue;
            }
            ++maps;
            MapDocument document{.map = std::move(*loaded.map)};
            document.map.events = {};
            document.meta.locations.resize(kr::content::kMaxPlayers);
            const auto issues = kr::content::writeKrMap(dir, "m", document, gameRules);
            INFO(path.string());
            if (!issues.empty()) {
                for (const auto& issue : issues) {
                    UNSCOPED_INFO(issue.where << ": " << issue.message);
                }
                CHECK(issues.empty());
                continue;
            }
            const auto read = kr::content::readKrMap(dir / "m.krmap", gameRules);
            REQUIRE(read.ok());
            checkSame(document, *read.document);
        }
    }
    CHECK(maps > 0);
}

namespace {

    kr::content::MapDisk testDisk() {
        return {.isLink = [](const std::filesystem::path&) { return false; },
                .discard = [](const std::filesystem::path& file) { return std::filesystem::remove(file); }};
    }

    // An empty maps folder of the two lists, beside one the maps may not be taken from.
    std::filesystem::path freshMapsRoot(const char* name) {
        const std::filesystem::path root = std::filesystem::temp_directory_path() / name;
        std::filesystem::remove_all(root);
        std::filesystem::create_directories(root / "Maps");
        std::filesystem::create_directories(root / "MapsMP");
        return root;
    }

}

TEST_CASE("renaming a map keeps what it holds, and a refused name changes nothing", "[content][kr_map]") {
    using Status = kr::content::MapFileResult::Status;
    namespace fs = std::filesystem;
    const fs::path root = freshMapsRoot("kr_map_rename_test");
    const std::array dirs{root / "Maps", root / "MapsMP"};
    MapDocument document = makeDocument();
    document.meta.title = "Old";
    REQUIRE(kr::content::writeKrMap(dirs[0] / "Old", "Old", document, rules()).empty());
    fs::create_directories(dirs[1] / "Other");
    std::ofstream(dirs[0] / "Old" / "notes") << "kept";
    const fs::path map = dirs[0] / "Old" / "Old.krmap";

    CHECK(kr::content::renameMap(map, "other", dirs, testDisk()).status == Status::NameTaken);
    CHECK(kr::content::renameMap(map, "con", dirs, testDisk()).status == Status::BadName);
    CHECK(kr::content::renameMap(map, "../New", dirs, testDisk()).status == Status::BadName);
    CHECK(fs::exists(map));
    CHECK_FALSE(fs::exists(dirs[0] / "New"));

    REQUIRE(kr::content::renameMap(map, "New", dirs, testDisk()).status == Status::Done);
    CHECK_FALSE(fs::exists(dirs[0] / "Old"));
    CHECK(fs::exists(dirs[0] / "New" / "notes"));
    const auto read = kr::content::readKrMap(dirs[0] / "New" / "New.krmap", rules());
    REQUIRE(read.document);
    CHECK(read.document->meta.title == "New");
    // Written under the new name, it gives the same bytes as the document with only its title changed.
    document.meta.title = "New";
    REQUIRE(kr::content::writeKrMap(root / "expected", "New", document, rules()).empty());
    for (const char* file : {"New.krmap", "New.krlayers"}) {
        CHECK(kr::data::readTextFile(dirs[0] / "New" / file) ==
              kr::data::readTextFile(root / "expected" / file));
    }
    fs::remove_all(root);
}

TEST_CASE("deleting a map takes only its files, and only inside the maps folders", "[content][kr_map]") {
    using Status = kr::content::MapFileResult::Status;
    namespace fs = std::filesystem;
    const fs::path root = freshMapsRoot("kr_map_delete_test");
    const std::array dirs{root / "Maps", root / "MapsMP"};
    for (const fs::path& folder : {dirs[0] / "Gone", dirs[0] / "Stays", root / "Outside"}) {
        REQUIRE(kr::content::writeKrMap(folder, folder.filename().string(), makeDocument(), rules()).empty());
    }
    std::ofstream(dirs[0] / "Gone" / "notes") << "not the map's";

    for (const fs::path& outside :
         {root / "Outside" / "Outside.krmap", dirs[0] / ".." / "Outside" / "Outside.krmap"}) {
        CHECK(kr::content::deleteMap(outside, dirs, testDisk()).status == Status::NotOwnMap);
    }
    CHECK(fs::exists(root / "Outside" / "Outside.krlayers"));
    kr::content::MapDisk linked = testDisk();
    linked.isLink = [&](const fs::path& path) { return path == dirs[0] / "Stays"; };
    CHECK(kr::content::deleteMap(dirs[0] / "Stays" / "Stays.krmap", dirs, linked).status ==
          Status::NotOwnMap);

    REQUIRE(kr::content::deleteMap(dirs[0] / "Gone" / "Gone.krmap", dirs, testDisk()).status == Status::Done);
    CHECK_FALSE(fs::exists(dirs[0] / "Gone" / "Gone.krmap"));
    CHECK_FALSE(fs::exists(dirs[0] / "Gone" / "Gone.krlayers"));
    CHECK(fs::exists(dirs[0] / "Gone" / "notes"));
    CHECK(fs::exists(dirs[0] / "Stays" / "Stays.krmap"));

    // A folder with an installed map of the name is left alone.
    std::ofstream(dirs[0] / "Stays" / "Stays.map") << "installed";
    CHECK(kr::content::deleteMap(dirs[0] / "Stays" / "Stays.krmap", dirs, testDisk()).status ==
          Status::NotOwnMap);
    fs::remove_all(root);
}
