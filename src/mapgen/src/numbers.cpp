#include <kr/data/json.hpp>
#include <kr/mapgen/numbers.hpp>
#include <kr/sim/terrain.hpp>

#include <limits>
#include <string_view>
#include <utility>

namespace kr::mapgen {

    NumbersResult loadGeneratorNumbers(const std::filesystem::path& dataDir) {
        NumbersResult result;
        const auto parsed = data::readJsonFile(dataDir / "mapgen" / "generator.json");
        if (!parsed.ok()) {
            result.error = parsed.error.toString();
            return result;
        }
        const auto fail = [&](std::string_view name) {
            if (result.error.empty()) {
                result.error =
                    "mapgen/generator.json: \"" + std::string(name) + "\" is missing or out of range";
            }
        };
        const data::JsonValue edge = parsed.document.root().find("edge");
        const data::JsonValue meadow = parsed.document.root().find("meadow");
        const data::JsonValue start = parsed.document.root().find("startPlace");
        const data::JsonValue grove = parsed.document.root().find("grove");
        const auto member = [&](const data::JsonValue& section, std::string_view key) {
            const auto value = section.find(key).asInt64();
            if (!value || *value < 1 || *value > std::numeric_limits<std::int32_t>::max()) {
                fail(key);
                return 1;
            }
            return static_cast<std::int32_t>(*value);
        };
        GeneratorNumbers& n = result.numbers;
        n = {.recommendedEdgeAt8 = member(edge, "recommendedAt8"),
             .minEdge = member(edge, "min"),
             .maxEdge = member(edge, "max"),
             .tilesPerPlayer = member(edge, "tilesPerPlayer"),
             .meadow = {.calmTiles = member(meadow, "calmTiles"),
                        .growthWidth = member(meadow, "growthWidth"),
                        .swells = member(meadow, "swells"),
                        .folds = member(meadow, "folds"),
                        .roughness = member(meadow, "roughness"),
                        .patchLow = member(meadow, "patchLow"),
                        .patchHigh = member(meadow, "patchHigh")},
             .startPlace = {.roadTiles = member(start, "roadTiles"),
                            .serfs = member(start, "serfs"),
                            .builders = member(start, "builders"),
                            .stone = member(start, "stone"),
                            .timber = member(start, "timber"),
                            .gold = member(start, "gold"),
                            .wine = member(start, "wine"),
                            .bread = member(start, "bread"),
                            .sausage = member(start, "sausage"),
                            .fish = member(start, "fish")},
             .grove = {.startTrees = member(grove, "startTrees"),
                       .clearRadius = member(grove, "clearRadius")}};
        const auto percent = [&](const data::JsonValue& value, std::string_view name) {
            const auto number = value.asInt64();
            if (!number || *number < 0 || *number > 100) {
                fail(name);
                return 0;
            }
            return static_cast<std::int32_t>(*number);
        };
        const auto objects = [&](const data::JsonValue& section, std::string_view key) {
            std::vector<std::uint8_t> ids;
            for (const data::JsonValue& entry : section.find(key).elements()) {
                const auto value = entry.asInt64();
                if (!value || *value < 0 || *value > std::numeric_limits<std::uint8_t>::max()) {
                    fail(key);
                    break;
                }
                ids.push_back(static_cast<std::uint8_t>(*value));
            }
            return ids;
        };
        n.grove.kinds.clear();
        for (const data::JsonValue& entry : grove.find("kinds").elements()) {
            const std::vector<std::uint8_t> density = objects(entry, "density");
            if (density.size() != 2 || density[0] > density[1] || density[1] > 100) {
                fail("density");
                break;
            }
            const auto onEarth = entry.find("othersOnEarth").asBool();
            if (!onEarth) {
                fail("othersOnEarth");
                break;
            }
            n.grove.kinds.push_back({.weight = member(entry, "weight"),
                                     .species = objects(entry, "species"),
                                     .others = objects(entry, "others"),
                                     .otherPercent = percent(entry.find("otherPercent"), "otherPercent"),
                                     .othersOnEarth = *onEarth,
                                     .earthPercent = percent(entry.find("earthPercent"), "earthPercent"),
                                     .densityLow = density[0],
                                     .densityHigh = density[1],
                                     .litterPercent = percent(entry.find("litterPercent"), "litterPercent"),
                                     .litter = objects(entry, "litter")});
            if (n.grove.kinds.back().species.empty()) {
                fail("species");
            }
        }
        if (n.grove.kinds.empty()) {
            fail("kinds");
        }
        const StartPlaceNumbers& s = n.startPlace;
        for (const auto& [name, count] :
             {std::pair{"stone", s.stone}, std::pair{"timber", s.timber}, std::pair{"gold", s.gold},
              std::pair{"wine", s.wine}, std::pair{"bread", s.bread}, std::pair{"sausage", s.sausage},
              std::pair{"fish", s.fish}}) {
            if (count > std::numeric_limits<std::uint16_t>::max()) {
                fail(name);
            }
        }
        if (n.meadow.patchLow > 100) {
            fail("patchLow");
        }
        if (n.meadow.patchHigh < 100) {
            fail("patchHigh");
        }
        // The starts of the most players need some room apart from each other.
        constexpr std::int32_t kLeastEdge = 32;
        if (n.minEdge < kLeastEdge || n.minEdge > n.maxEdge) {
            fail("min");
        }
        if (n.maxEdge > sim::Terrain::kMaxEdge) {
            fail("max");
        }
        // A failed load leaves the defaults, which a caller can still size its controls by.
        if (!result.error.empty()) {
            n = {};
        }
        return result;
    }

}
