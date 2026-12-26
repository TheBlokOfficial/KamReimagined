#include <kr/data/json.hpp>
#include <kr/mapgen/numbers.hpp>
#include <kr/sim/terrain.hpp>

#include <limits>
#include <string_view>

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
                        .patchHigh = member(meadow, "patchHigh")}};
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
