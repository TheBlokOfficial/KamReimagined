#include <kr/data/json.hpp>
#include <kr/mapgen/numbers.hpp>

#include <limits>
#include <string_view>

namespace kr::mapgen {

    namespace {

        // Collects the first member that is missing or no whole number, so the reader lists them flatly.
        struct Reader {
            std::string error;

            std::int32_t number(const data::JsonValue& value, std::string_view name) {
                const auto parsed = value.asInt64();
                if (!parsed || *parsed < 0 || *parsed > std::numeric_limits<std::int32_t>::max()) {
                    fail(name);
                    return 0;
                }
                return static_cast<std::int32_t>(*parsed);
            }
            std::int32_t member(const data::JsonValue& object, std::string_view key) {
                return number(object.find(key), key);
            }
            Range range(const data::JsonValue& object, std::string_view key) {
                const auto elements = object.find(key).elements();
                if (elements.size() != 2) {
                    fail(key);
                    return {};
                }
                const Range result{number(elements[0], key), number(elements[1], key)};
                if (result.low > result.high) {
                    fail(key);
                }
                return result;
            }
            void fail(std::string_view name) {
                if (error.empty()) {
                    error = "\"" + std::string(name) + "\" is missing or out of range";
                }
            }
        };

    }

    NumbersResult loadGeneratorNumbers(const std::filesystem::path& dataDir) {
        NumbersResult result;
        const auto parsed = data::readJsonFile(dataDir / "mapgen" / "generator.json");
        if (!parsed.ok()) {
            result.error = parsed.error.toString();
            return result;
        }
        const data::JsonValue root = parsed.document.root();
        Reader read;
        GeneratorNumbers& n = result.numbers;

        const data::JsonValue edge = root.find("edge");
        n.recommendedEdgeAt8 = read.member(edge, "recommendedAt8");
        n.minEdge = read.member(edge, "min");
        n.maxEdge = read.member(edge, "max");
        n.widthCapPercent = read.member(edge, "widthCapPercent");

        const data::JsonValue character = root.find("character");
        n.openness = read.range(character, "openness");
        n.wetness = read.range(character, "wetness");
        n.ruggedness = read.range(character, "ruggedness");
        n.unevenness = read.range(character, "unevenness");
        n.middle = read.range(character, "middle");

        const data::JsonValue home = root.find("home");
        n.homeRadius = read.member(home, "radius");
        n.coreRadius = read.member(home, "coreRadius");
        n.minHomeSpacing = read.member(home, "minSpacing");
        n.homeBuildable = read.member(home, "buildableTiles");
        n.homeSoil = read.member(home, "soilTiles");

        const data::JsonValue relief = root.find("relief");
        n.relief.broad = read.member(relief, "broad");
        n.relief.hills = read.member(relief, "hills");
        n.relief.bumps = read.member(relief, "bumps");
        n.relief.grain = read.member(relief, "grain");
        n.relief.calm = read.member(relief, "calm");
        n.relief.valleyReach = read.member(relief, "valleyReach");
        n.relief.valleyDepth = read.member(relief, "valleyDepth");
        n.relief.footReach = read.member(relief, "footReach");
        n.relief.footRise = read.member(relief, "footRise");
        n.relief.homeBlend = read.member(relief, "homeBlend");
        n.relief.maxStep = read.member(relief, "maxStep");
        n.relief.foldStretch = read.range(relief, "foldStretch");
        n.relief.foldStrength = read.range(relief, "foldStrength");
        const auto directions = relief.find("foldDirections").elements();
        std::int64_t weights = 0;
        for (std::size_t i = 0; i < n.relief.foldDirections.size() && i < directions.size(); ++i) {
            n.relief.foldDirections[i] = read.number(directions[i], "foldDirections");
            weights += n.relief.foldDirections[i];
        }
        if (directions.size() != n.relief.foldDirections.size() || weights == 0 ||
            weights > std::numeric_limits<std::int32_t>::max() || n.relief.foldStretch.low < 100) {
            read.fail("relief folds");
        }

        const data::JsonValue barrier = root.find("barrier");
        n.riverWidth = read.range(barrier, "riverWidth");
        n.ridgeWidth = read.range(barrier, "ridgeWidth");
        n.bend = read.member(barrier, "bend");

        const data::JsonValue chains = root.find("chains");
        n.mainRiverWidth = read.range(chains, "mainRiverWidth");
        n.mainRidgeWidth = read.range(chains, "mainRidgeWidth");
        n.waterShare = read.range(chains, "waterPerMille");

        const data::JsonValue openings = root.find("openings");
        n.openingWidth = read.range(openings, "width");
        n.openingSpacing = read.member(openings, "minSpacing");

        const data::JsonValue deposits = root.find("deposits");
        constexpr std::array<std::string_view, 4> kResources{"stone", "coal", "iron", "gold"};
        for (std::size_t i = 0; i < kResources.size(); ++i) {
            const data::JsonValue entry = deposits.find(kResources[i]);
            // Coal is placed by the mines, not by a walk from the start.
            n.deposits[i] = {kResources[i] == "coal" ? 0 : read.member(entry, "walk"),
                             read.member(entry, "tiles")};
        }
        n.walkTolerance = read.member(deposits, "walkTolerance");
        n.mineSites = read.member(deposits, "mineSites");
        n.ironFoot = read.member(deposits, "ironFoot");
        n.goldFoot = read.member(deposits, "goldFoot");

        const auto triple = [&](const data::JsonValue& object, std::string_view key) {
            std::array<std::int32_t, 3> values{};
            const auto elements = object.find(key).elements();
            if (elements.size() != values.size()) {
                read.fail(key);
                return values;
            }
            for (std::size_t i = 0; i < values.size(); ++i) {
                values[i] = read.number(elements[i], key);
            }
            return values;
        };
        const data::JsonValue coal = deposits.find("coal");
        n.coal = {.reach = read.member(coal, "reach"),
                  .maxWalk = read.member(coal, "maxWalk"),
                  .nearPercent = read.member(coal, "nearPercent"),
                  .fieldWeights = triple(coal, "fieldWeights"),
                  .minField = read.member(coal, "minField"),
                  .floor = read.member(coal, "floor"),
                  .spread = read.member(coal, "spreadPercent")};
        if (n.coal.maxWalk < 11 || n.coal.fieldWeights == std::array<std::int32_t, 3>{}) {
            read.fail("coal");
        }
        const data::JsonValue stone = deposits.find("stone");
        n.stone.bankGap = read.member(stone, "bankGap");
        const auto shares = stone.find("stageShares").elements();
        std::int64_t whole = 0;
        for (std::size_t i = 0; i < n.stone.stageShares.size() && i < shares.size(); ++i) {
            n.stone.stageShares[i] = read.number(shares[i], "stageShares");
            whole += n.stone.stageShares[i];
        }
        if (shares.size() != n.stone.stageShares.size() || whole != 100) {
            read.fail("stageShares");
        }
        n.relief.stoneLift = triple(relief, "stoneLift");
        n.relief.stoneNoise = read.member(relief, "stoneNoise");
        const data::JsonValue folds = root.find("folds");
        n.folds = {read.member(folds, "noise"), triple(folds, "lift"), read.member(folds, "hollow")};
        const data::JsonValue ore = root.find("ore");
        n.ore = {read.member(ore, "richPercent"), read.member(ore, "poorPercent"), triple(ore, "poorWeights"),
                 read.range(ore, "patch")};
        if (n.ore.patch.low < 1 || n.ore.poorWeights == std::array<std::int32_t, 3>{}) {
            read.fail("ore");
        }

        const data::JsonValue trees = root.find("trees");
        n.woodThreshold = read.member(trees, "woodThreshold");
        n.woodPercent = read.member(trees, "woodPercent");
        n.strayPerMille = read.member(trees, "strayPerMille");
        n.timberTrees = read.member(trees, "timber");

        const data::JsonValue scenery = root.find("scenery");
        const auto objects = [&](const data::JsonValue& object, std::string_view key) {
            std::vector<std::uint8_t> values;
            for (const data::JsonValue& element : object.find(key).elements()) {
                const std::int32_t value = read.number(element, key);
                if (value >= 255) {
                    read.fail(key);
                }
                values.push_back(static_cast<std::uint8_t>(value));
            }
            if (values.empty()) {
                read.fail(key);
            }
            return values;
        };
        const auto place = [&](std::string_view key) {
            const data::JsonValue value = scenery.find(key);
            return SceneryPlace{read.member(value, "perMille"), objects(value, "objects")};
        };
        n.scenery = {.townRadius = read.member(scenery, "townRadius"),
                     .fringeReach = read.member(scenery, "fringeReach"),
                     .fringePercent = read.member(scenery, "fringePercent"),
                     .fresh = objects(scenery, "fresh"),
                     .shore = place("shore"),
                     .bank = place("bank"),
                     .rock = place("rock"),
                     .wood = place("wood"),
                     .woodEdge = place("woodEdge"),
                     .earth = place("earth"),
                     .meadow = place("meadow")};
        if (n.scenery.fringeReach < 1) {
            read.fail("fringeReach");
        }

        const data::JsonValue attempts = root.find("attempts");
        n.candidates = read.member(attempts, "candidates");
        n.maps = read.member(attempts, "maps");
        n.keepCharacter = read.member(attempts, "keepCharacter");

        if (!read.error.empty()) {
            result.error = parsed.error.file.empty() ? "mapgen/generator.json: " + read.error
                                                     : parsed.error.file + ": " + read.error;
        }
        return result;
    }

}
