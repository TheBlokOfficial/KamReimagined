#include <kr/data/json_fields.hpp>
#include <kr/data/object_groups.hpp>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace kr::data {

    namespace {

        using namespace json_fields;

        constexpr std::array<std::string_view, kObjectGroupCount> kObjectGroupNames{
            "flowers", "mushrooms", "stumps", "deadwood", "stones", "bushes", "cactus", "ruins"};

        bool readList(const JsonValue& entry, std::string_view key, std::uint8_t maximum,
                      std::vector<std::uint8_t>& out, JsonError& error) {
            JsonValue list;
            std::vector<JsonValue> values;
            if (!requireMember(entry, key, list, error) || !readArray(list, inQuotes(key), values, error)) {
                return false;
            }
            for (const JsonValue& value : values) {
                if (!readInteger(value, inQuotes(key), out.emplace_back(), error, std::uint8_t{0}, maximum)) {
                    return false;
                }
            }
            if (out.empty()) {
                error = list.error(inQuotes(key) + " must not be empty");
                return false;
            }
            return true;
        }

        // 255 is "no object".
        bool readObjects(const JsonValue& entry, std::vector<std::uint8_t>& out, JsonError& error) {
            return readList(entry, "objects", 254, out, error);
        }

        std::uint8_t lastKind(std::size_t kindCount) {
            return static_cast<std::uint8_t>(std::clamp<std::size_t>(kindCount, 1, 256) - 1);
        }

        bool readGroup(const JsonValue& entry, std::string_view name, std::size_t kindCount, ObjectGroup& out,
                       JsonError& error) {
            JsonValue value;
            std::string_view text;
            if (!expectObject(entry, "a group", error) ||
                !checkKeys(entry, {"name", "objects", "ground", "kinds"}, error) ||
                !requireMember(entry, "name", value, error) || !readString(value, "'name'", text, error)) {
                return false;
            }
            if (text != name) {
                error = value.error("the group here must be " + inQuotes(name));
                return false;
            }
            if (!readObjects(entry, out.objects, error) || !requireMember(entry, "ground", value, error) ||
                !readString(value, "'ground'", text, error)) {
                return false;
            }
            if (text == "walkable") {
                out.ground = ObjectGround::Walkable;
            } else if (text == "roadable") {
                out.ground = ObjectGround::Roadable;
            } else if (text == "kinds") {
                out.ground = ObjectGround::Kinds;
                return readList(entry, "kinds", lastKind(kindCount), out.kinds, error);
            } else {
                error = value.error("'ground' must be \"kinds\", \"walkable\" or \"roadable\"");
                return false;
            }
            if (entry.find("kinds").valid()) {
                error = entry.error("'kinds' belongs to the ground \"kinds\"");
                return false;
            }
            return true;
        }

        ObjectGroupsResult failure(JsonError error) {
            ObjectGroupsResult result;
            result.error = std::move(error);
            return result;
        }

    }

    ObjectGroupsResult parseObjectGroups(std::string_view json, std::size_t terrainKindCount) {
        const JsonParseResult parsed = parseJson(json);
        if (!parsed.ok()) {
            return failure(parsed.error);
        }
        const JsonValue root = parsed.document.root();
        JsonError error;
        JsonValue groupsValue;
        JsonValue byKindValue;
        std::vector<JsonValue> groups;
        std::vector<JsonValue> rows;
        if (!expectObject(root, "the file", error) ||
            !checkKeys(root, {"markers", "groups", "byKind"}, error) ||
            !requireMember(root, "groups", groupsValue, error) ||
            !readArray(groupsValue, "'groups'", groups, error) ||
            !requireMember(root, "byKind", byKindValue, error) ||
            !readArray(byKindValue, "'byKind'", rows, error)) {
            return failure(std::move(error));
        }
        if (groups.size() != kObjectGroupCount) {
            return failure(
                groupsValue.error("'groups' must list " + std::to_string(kObjectGroupCount) + " groups"));
        }
        ObjectGroupsResult result;
        if (root.find("markers").valid() && !readList(root, "markers", 254, result.groups.markers, error)) {
            return failure(std::move(error));
        }
        for (std::size_t i = 0; i < kObjectGroupCount; ++i) {
            if (!readGroup(groups[i], kObjectGroupNames[i], terrainKindCount, result.groups.groups[i],
                           error)) {
                return failure(std::move(error));
            }
        }
        for (const JsonValue& row : rows) {
            JsonValue value;
            std::uint8_t kind = 0;
            if (!expectObject(row, "a kind's row", error) || !checkKeys(row, {"kind", "objects"}, error) ||
                !requireMember(row, "kind", value, error) ||
                !readInteger(value, "'kind'", kind, error, std::uint8_t{0}, lastKind(terrainKindCount))) {
                return failure(std::move(error));
            }
            if (!result.groups.byKind[kind].empty()) {
                return failure(
                    row.error("terrain kind " + std::to_string(kind) + " is listed twice in 'byKind'"));
            }
            if (!readObjects(row, result.groups.byKind[kind], error)) {
                return failure(std::move(error));
            }
        }
        return result;
    }

    ObjectGroupsResult readObjectGroups(const std::filesystem::path& path, std::size_t terrainKindCount) {
        ObjectGroupsResult result;
        if (const auto text = readTextFile(path)) {
            result = parseObjectGroups(*text, terrainKindCount);
        } else {
            result.error.message = "cannot read the file";
        }
        if (!result.ok()) {
            result.error.file = path.string();
        }
        return result;
    }

    bool isPlaceableObject(const MapElements& elements, std::uint8_t id) noexcept {
        const MapElement& element = elements[id];
        return id != kMapElementBlock && id != kMapElementInvisible && element.frameCount > 0 &&
               element.steps[0] > 0 && element.stump == -1 && !element.wineOrCorn;
    }

}
