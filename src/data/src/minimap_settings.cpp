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

        // "#RRGGBB".
        bool readColor(const JsonValue& value, Rgb8& color, JsonError& error) {
            std::string_view text;
            if (!readString(value, "a colour", text, error)) {
                return false;
            }
            std::uint32_t rgb = 0;
            bool valid = text.size() == 7 && text.front() == '#';
            for (std::size_t i = 1; valid && i < text.size(); ++i) {
                const char c = text[i];
                const bool digit = c >= '0' && c <= '9';
                const bool lower = c >= 'a' && c <= 'f';
                const bool upper = c >= 'A' && c <= 'F';
                valid = digit || lower || upper;
                rgb =
                    rgb * 16 + static_cast<std::uint32_t>(digit ? c - '0' : (lower ? c - 'a' : c - 'A') + 10);
            }
            if (!valid) {
                error = value.error("a colour must be \"#RRGGBB\"");
                return false;
            }
            color = {static_cast<std::uint8_t>(rgb >> 16), static_cast<std::uint8_t>(rgb >> 8),
                     static_cast<std::uint8_t>(rgb)};
            return true;
        }

        bool readAnimalColors(const JsonValue& root, std::vector<MinimapAnimalColor>& out, JsonError& error) {
            JsonValue object;
            if (!requireMember(root, "animalColors", object, error) ||
                !expectObject(object, "'animalColors'", error)) {
                return false;
            }
            for (const JsonMember& member : object.members()) {
                MinimapAnimalColor animal{std::string(member.key), {}};
                if (!readColor(member.value, animal.color, error)) {
                    return false;
                }
                out.push_back(std::move(animal));
            }
            return true;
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
        JsonValue road;
        if (!expectObject(root, "the file", error) ||
            !checkKeys(root, {"margin", "minimumSize", "roadColor", "animalColors"}, error) ||
            !readIntegerMember(root, "margin", result.settings.margin, error, 0, 64) ||
            !readIntegerMember(root, "minimumSize", result.settings.minimumSize, error, 1, 1024) ||
            !requireMember(root, "roadColor", road, error) ||
            !readColor(road, result.settings.roadColor, error) ||
            !readAnimalColors(root, result.settings.animalColors, error)) {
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
