#include <kr/data/json_fields.hpp>
#include <kr/data/tile_overlays.hpp>

#include <string>
#include <utility>
#include <vector>

namespace kr::data {

    namespace {

        using namespace json_fields;

        bool readOverlayTile(const JsonValue& entry, OverlayTile& out, JsonError& error) {
            return readIntegerMember(entry, "tile", out.tile, error) &&
                   readIntegerMember(entry, "rotation", out.rotation, error, std::uint8_t{0},
                                     std::uint8_t{3});
        }

        // An array of exactly `count` entries, so a missing or extra stage or mask is an error, not a hole.
        bool readEntries(const JsonValue& root, std::string_view key, std::size_t count,
                         std::vector<JsonValue>& out, JsonError& error) {
            JsonValue list;
            if (!requireMember(root, key, list, error) || !readArray(list, inQuotes(key), out, error)) {
                return false;
            }
            if (out.size() != count) {
                error = list.error(inQuotes(key) + " must have " + std::to_string(count) + " entries, has " +
                                   std::to_string(out.size()));
                return false;
            }
            return true;
        }

        bool readDigStages(const JsonValue& root, TileOverlayRules& rules, JsonError& error) {
            std::vector<JsonValue> entries;
            if (!readEntries(root, "digStages", kDigStageCount, entries, error)) {
                return false;
            }
            for (std::size_t i = 0; i < entries.size(); ++i) {
                if (!expectObject(entries[i], "a dig stage", error) ||
                    !checkKeys(entries[i], {"tile", "rotation"}, error) ||
                    !readOverlayTile(entries[i], rules.digStages[i], error)) {
                    return false;
                }
            }
            return true;
        }

        bool readRoads(const JsonValue& root, TileOverlayRules& rules, JsonError& error) {
            std::vector<JsonValue> entries;
            if (!readEntries(root, "roads", kRoadMaskCount, entries, error)) {
                return false;
            }
            for (std::size_t i = 0; i < entries.size(); ++i) {
                std::uint8_t mask = 0;
                if (!expectObject(entries[i], "a road", error) ||
                    !checkKeys(entries[i], {"mask", "tile", "rotation"}, error) ||
                    !readIntegerMember(entries[i], "mask", mask, error) ||
                    !readOverlayTile(entries[i], rules.roads[i], error)) {
                    return false;
                }
                if (mask != i) {
                    error = entries[i].error("road entry " + std::to_string(i) + " must have 'mask' " +
                                             std::to_string(i) + ", has " + std::to_string(mask));
                    return false;
                }
            }
            return true;
        }

    }

    TileOverlayRulesResult parseTileOverlayRules(std::string_view json) {
        TileOverlayRulesResult result;
        const JsonParseResult parsed = parseJson(json);
        if (!parsed.ok()) {
            result.error = parsed.error;
            return result;
        }
        const JsonValue root = parsed.document.root();
        JsonError error;
        if (!expectObject(root, "the file", error) || !checkKeys(root, {"digStages", "roads"}, error) ||
            !readDigStages(root, result.rules, error) || !readRoads(root, result.rules, error)) {
            result.rules = {};
            result.error = std::move(error);
        }
        return result;
    }

    TileOverlayRulesResult readTileOverlayRules(const std::filesystem::path& path) {
        TileOverlayRulesResult result;
        if (const auto text = readTextFile(path)) {
            result = parseTileOverlayRules(*text);
        } else {
            result.error.message = "cannot read the file";
        }
        if (!result.ok()) {
            result.error.file = path.string();
        }
        return result;
    }

}
