#include "json_fields.hpp"

#include <kr/data/map_object_rules.hpp>

#include <optional>
#include <utility>
#include <vector>

namespace kr::data {

    namespace {

        using namespace json_fields;

        bool readKillByRoad(const JsonValue& entry, KillByRoad& out, JsonError& error) {
            const JsonValue value = entry.find("killByRoad");
            if (!value.valid()) {
                return true; // optional, default Never
            }
            std::string_view name;
            if (!readString(value, "'killByRoad'", name, error)) {
                return false;
            }
            if (name == "never") {
                out = KillByRoad::Never;
            } else if (name == "nwCorner") {
                out = KillByRoad::NwCorner;
            } else if (name == "west") {
                out = KillByRoad::West;
            } else {
                error = value.error("'killByRoad' must be \"never\", \"nwCorner\" or \"west\"");
                return false;
            }
            return true;
        }

        MapObjectRulesResult failure(JsonError error) {
            MapObjectRulesResult result;
            result.error = std::move(error);
            return result;
        }

    }

    MapObjectRulesResult parseMapObjectRules(std::string_view json) {
        const JsonParseResult parsed = parseJson(json);
        if (!parsed.ok()) {
            return failure(parsed.error);
        }
        const JsonValue root = parsed.document.root();
        JsonError error;
        JsonValue objectsValue;
        std::vector<JsonValue> entries;
        if (!expectObject(root, "the file", error) || !checkKeys(root, {"objects"}, error) ||
            !requireMember(root, "objects", objectsValue, error) ||
            !readArray(objectsValue, "'objects'", entries, error)) {
            return failure(std::move(error));
        }

        MapObjectRulesResult result;
        std::array<std::optional<std::size_t>, 256> definedOnLine{};
        for (const JsonValue& entry : entries) {
            std::uint8_t id = 0;
            MapObjectRules rules;
            if (!expectObject(entry, "an object", error) || !checkKeys(entry, {"id", "killByRoad"}, error) ||
                !readIntegerMember(entry, "id", id, error) ||
                !readKillByRoad(entry, rules.killByRoad, error)) {
                return failure(std::move(error));
            }
            if (definedOnLine[id]) {
                return failure(entry.error("object " + std::to_string(id) + " is already defined on line " +
                                           std::to_string(*definedOnLine[id])));
            }
            definedOnLine[id] = entry.position().line;
            result.table.objects[id] = rules;
        }
        return result;
    }

    MapObjectRulesResult readMapObjectRules(const std::filesystem::path& path) {
        MapObjectRulesResult result;
        if (const auto text = readTextFile(path)) {
            result = parseMapObjectRules(*text);
        } else {
            result.error.message = "cannot read the file";
        }
        if (!result.ok()) {
            result.error.file = path.string();
        }
        return result;
    }

}
