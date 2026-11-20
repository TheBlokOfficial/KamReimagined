#include <kr/data/json_fields.hpp>
#include <kr/data/scenario_palette.hpp>

#include <utility>

namespace kr::data {

    namespace {

        using namespace json_fields;

        ScenarioPaletteResult failure(JsonError error) {
            ScenarioPaletteResult result;
            result.error = std::move(error);
            return result;
        }

        bool readTiles(const JsonValue& section, ScenarioPalette& palette, JsonError& error) {
            if (!expectObject(section, "'tiles'", error)) {
                return false;
            }
            for (const JsonMember& member : section.members()) {
                ScenarioPaletteTile tile;
                std::string_view kind;
                if (!expectObject(member.value, inQuotes(member.key), error) ||
                    !checkKeys(member.value, {"tile", "kind"}, error) ||
                    !readIntegerMember(member.value, "tile", tile.tile, error, std::uint16_t{0},
                                       std::uint16_t{255}) ||
                    !readStringMember(member.value, "kind", kind, error)) {
                    return false;
                }
                tile.kind = std::string(kind);
                if (!palette.tiles.emplace(std::string(member.key), std::move(tile)).second) {
                    error = member.value.error("duplicate tile name " + inQuotes(member.key));
                    return false;
                }
            }
            return true;
        }

        bool readObjects(const JsonValue& section, ScenarioPalette& palette, JsonError& error) {
            if (!expectObject(section, "'objects'", error)) {
                return false;
            }
            for (const JsonMember& member : section.members()) {
                ScenarioPaletteObject object;
                if (!expectObject(member.value, inQuotes(member.key), error) ||
                    !checkKeys(member.value, {"object"}, error) ||
                    !readIntegerMember(member.value, "object", object.object, error, std::uint16_t{0},
                                       std::uint16_t{255})) {
                    return false;
                }
                if (!palette.objects.emplace(std::string(member.key), object).second) {
                    error = member.value.error("duplicate object name " + inQuotes(member.key));
                    return false;
                }
            }
            return true;
        }

    }

    ScenarioPaletteResult parseScenarioPalette(std::string_view json) {
        const JsonParseResult parsed = parseJson(json);
        if (!parsed.ok()) {
            return failure(parsed.error);
        }
        const JsonValue root = parsed.document.root();
        JsonError error;
        JsonValue tiles;
        JsonValue objects;
        ScenarioPaletteResult result;
        if (!expectObject(root, "the file", error) || !checkKeys(root, {"tiles", "objects"}, error) ||
            !requireMember(root, "tiles", tiles, error) || !requireMember(root, "objects", objects, error) ||
            !readTiles(tiles, result.palette, error) || !readObjects(objects, result.palette, error)) {
            return failure(std::move(error));
        }
        return result;
    }

    ScenarioPaletteResult readScenarioPalette(const std::filesystem::path& path) {
        ScenarioPaletteResult result;
        if (const auto text = readTextFile(path)) {
            result = parseScenarioPalette(*text);
        } else {
            result.error.message = "cannot read the file";
        }
        if (!result.ok()) {
            result.error.file = path.string();
        }
        return result;
    }

}
