#include <kr/data/json_fields.hpp>
#include <kr/data/minimap_settings.hpp>

#include <utility>

namespace kr::data {

    namespace {

        using namespace json_fields;

        MinimapSettingsResult failure(JsonError error) {
            MinimapSettingsResult result;
            result.error = std::move(error);
            return result;
        }

    }

    MinimapSettingsResult parseMinimapSettings(std::string_view json) {
        const JsonParseResult parsed = parseJson(json);
        if (!parsed.ok()) {
            return failure(parsed.error);
        }
        const JsonValue root = parsed.document.root();
        JsonError error;
        MinimapSettingsResult result;
        if (!expectObject(root, "the file", error) || !checkKeys(root, {"margin", "minimumSize"}, error) ||
            !readIntegerMember(root, "margin", result.settings.margin, error, 0, 64) ||
            !readIntegerMember(root, "minimumSize", result.settings.minimumSize, error, 1, 1024)) {
            return failure(std::move(error));
        }
        return result;
    }

    MinimapSettingsResult readMinimapSettings(const std::filesystem::path& path) {
        MinimapSettingsResult result;
        if (const auto text = readTextFile(path)) {
            result = parseMinimapSettings(*text);
        } else {
            result.error.message = "cannot read the file";
        }
        if (!result.ok()) {
            result.error.file = path.string();
        }
        return result;
    }

}
