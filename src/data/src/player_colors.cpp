#include <kr/data/json_fields.hpp>
#include <kr/data/player_colors.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

namespace kr::data {

    namespace {

        using namespace json_fields;

        std::optional<std::uint8_t> hexDigit(char c) noexcept {
            if (c >= '0' && c <= '9') {
                return static_cast<std::uint8_t>(c - '0');
            }
            if (c >= 'A' && c <= 'F') {
                return static_cast<std::uint8_t>(c - 'A' + 10);
            }
            if (c >= 'a' && c <= 'f') {
                return static_cast<std::uint8_t>(c - 'a' + 10);
            }
            return std::nullopt;
        }

        // "#RRGGBB"; nullopt for anything else.
        std::optional<Rgb8> parseHexColor(std::string_view text) noexcept {
            if (text.size() != 7 || text[0] != '#') {
                return std::nullopt;
            }
            std::array<std::uint8_t, 3> channels{};
            for (std::size_t i = 0; i < channels.size(); ++i) {
                const auto high = hexDigit(text[1 + i * 2]);
                const auto low = hexDigit(text[2 + i * 2]);
                if (!high || !low) {
                    return std::nullopt;
                }
                channels[i] = static_cast<std::uint8_t>(*high * 16 + *low);
            }
            return Rgb8{channels[0], channels[1], channels[2]};
        }

        PlayerColorsResult failure(JsonError error) {
            PlayerColorsResult result;
            result.error = std::move(error);
            return result;
        }

    }

    PlayerColorsResult parsePlayerColors(std::string_view json) {
        const JsonParseResult parsed = parseJson(json);
        if (!parsed.ok()) {
            return failure(parsed.error);
        }
        const JsonValue root = parsed.document.root();
        JsonError error;
        JsonValue colorsValue;
        std::vector<JsonValue> entries;
        if (!expectObject(root, "the file", error) || !checkKeys(root, {"colors"}, error) ||
            !requireMember(root, "colors", colorsValue, error) ||
            !readArray(colorsValue, "'colors'", entries, error)) {
            return failure(std::move(error));
        }
        if (entries.empty()) {
            return failure(colorsValue.error("'colors' must not be empty"));
        }

        PlayerColorsResult result;
        for (const JsonValue& entry : entries) {
            const auto text = entry.asString();
            const auto color = text ? parseHexColor(*text) : std::nullopt;
            if (!color) {
                return failure(entry.error("a player colour must be a string \"#RRGGBB\""));
            }
            result.colors.push_back(*color);
        }
        return result;
    }

    PlayerColorsResult readPlayerColors(const std::filesystem::path& path) {
        PlayerColorsResult result;
        if (const auto text = readTextFile(path)) {
            result = parsePlayerColors(*text);
        } else {
            result.error.message = "cannot read the file";
        }
        if (!result.ok()) {
            result.error.file = path.string();
        }
        return result;
    }

}
