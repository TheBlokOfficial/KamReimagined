#include <kr/data/build_menu.hpp>
#include <kr/data/json_fields.hpp>

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>

namespace kr::data {

    namespace {

        using namespace json_fields;

        BuildMenuResult failure(JsonError error) {
            BuildMenuResult result;
            result.error = std::move(error);
            return result;
        }

    }

    BuildMenuResult parseBuildMenu(std::string_view json, const HouseTypeTable& types) {
        const JsonParseResult parsed = parseJson(json);
        if (!parsed.ok()) {
            return failure(parsed.error);
        }
        const JsonValue root = parsed.document.root();
        JsonError error;
        JsonValue housesValue;
        std::vector<JsonValue> entries;
        if (!expectObject(root, "the file", error) || !checkKeys(root, {"houses"}, error) ||
            !requireMember(root, "houses", housesValue, error) ||
            !readArray(housesValue, "'houses'", entries, error)) {
            return failure(std::move(error));
        }

        BuildMenuResult result;
        for (const JsonValue& entry : entries) {
            std::string_view key;
            if (!readString(entry, "a house key", key, error)) {
                return failure(std::move(error));
            }
            const auto found = std::ranges::find(types.types, key, &HouseTypeDefinition::key);
            if (found == types.types.end()) {
                return failure(entry.error("unknown house '" + std::string(key) + "'"));
            }
            if (std::ranges::find(result.menu.houses, found->id) != result.menu.houses.end()) {
                return failure(entry.error("house '" + std::string(key) + "' is listed twice"));
            }
            result.menu.houses.push_back(found->id);
        }
        return result;
    }

    BuildMenuResult readBuildMenu(const std::filesystem::path& path, const HouseTypeTable& types) {
        BuildMenuResult result;
        if (const auto text = readTextFile(path)) {
            result = parseBuildMenu(*text, types);
        } else {
            result.error.message = "cannot read the file";
        }
        if (!result.ok()) {
            result.error.file = path.string();
        }
        return result;
    }

}
