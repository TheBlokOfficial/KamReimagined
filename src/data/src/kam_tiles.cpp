#include <kr/data/json_fields.hpp>
#include <kr/data/kam_tiles.hpp>

#include <cstddef>
#include <optional>
#include <utility>

namespace kr::data {

    namespace {

        using namespace json_fields;

        TileDefinitionsResult failure(JsonError error) {
            TileDefinitionsResult result;
            result.error = std::move(error);
            return result;
        }

        // A missing optional field keeps the default (false / 0); a present one must have the right type.
        bool readOptionalBool(const JsonValue& tile, std::string_view key, bool& out, JsonError& error) {
            const JsonValue value = tile.find(key);
            return !value.valid() || readBool(value, inQuotes(key), out, error);
        }

        bool readOptionalAmount(const JsonValue& tile, std::string_view key, std::uint8_t& out,
                                JsonError& error) {
            const JsonValue value = tile.find(key);
            return !value.valid() || readInteger(value, inQuotes(key), out, error);
        }

        bool readKindName(const JsonValue& value, const TerrainKindTable& kinds, std::uint8_t& out,
                          JsonError& error) {
            std::string_view name;
            if (!readString(value, "a corner kind", name, error)) {
                return false;
            }
            if (const auto kind = kinds.findByName(name)) {
                out = *kind;
                return true;
            }
            error = value.error("unknown terrain kind " + inQuotes(name));
            return false;
        }

        bool readCorners(const JsonValue& tile, const TerrainKindTable& kinds, TileDefinition& definition,
                         JsonError& error) {
            JsonValue value;
            std::vector<JsonValue> corners;
            if (!requireMember(tile, "CornersTerKinds", value, error) ||
                !readArray(value, "'CornersTerKinds'", corners, error)) {
                return false;
            }
            if (corners.size() != definition.cornerKinds.size()) {
                error = value.error("'CornersTerKinds' must list 4 kinds");
                return false;
            }
            for (std::size_t corner = 0; corner < corners.size(); ++corner) {
                if (!readKindName(corners[corner], kinds, definition.cornerKinds[corner], error)) {
                    return false;
                }
            }
            return true;
        }

        bool readAnimLayer(const JsonValue& value, TileAnimLayer& layer, JsonError& error) {
            JsonValue anims;
            std::vector<JsonValue> frames;
            if (!expectObject(value, "an animation layer", error) ||
                !readIntegerMember(value, "Frames", layer.frames, error) ||
                !requireMember(value, "Anims", anims, error) || !readArray(anims, "'Anims'", frames, error)) {
                return false;
            }
            layer.anims.resize(frames.size());
            for (std::size_t i = 0; i < frames.size(); ++i) {
                if (!readInteger(frames[i], "an animation sprite id", layer.anims[i], error)) {
                    return false;
                }
            }
            return true;
        }

        bool readAnimLayers(const JsonValue& tile, TileDefinition& definition, JsonError& error) {
            const JsonValue value = tile.find("AnimLayers");
            std::vector<JsonValue> layers;
            if (!value.valid()) {
                return true;
            }
            if (!readArray(value, "'AnimLayers'", layers, error)) {
                return false;
            }
            definition.animLayers.resize(layers.size());
            for (std::size_t i = 0; i < layers.size(); ++i) {
                if (!readAnimLayer(layers[i], definition.animLayers[i], error)) {
                    return false;
                }
            }
            return true;
        }

        bool readTile(const JsonValue& tile, const TerrainKindTable& kinds, TileDefinition& definition,
                      JsonError& error) {
            struct Flag {
                std::string_view key;
                bool TileDefinition::* field;
            };
            static constexpr Flag kFlags[] = {
                {"Walkable", &TileDefinition::walkable},
                {"Roadable", &TileDefinition::roadable},
                {"IronMinable", &TileDefinition::ironMinable},
                {"GoldMinable", &TileDefinition::goldMinable},
                {"Water", &TileDefinition::water},
                {"HasWater", &TileDefinition::hasWater},
                {"Ice", &TileDefinition::ice},
                {"Snow", &TileDefinition::snow},
                {"Sand", &TileDefinition::sand},
                {"Soil", &TileDefinition::soil},
                {"Corn", &TileDefinition::corn},
                {"Wine", &TileDefinition::wine},
            };
            struct Amount {
                std::string_view key;
                std::uint8_t TileDefinition::* field;
            };
            static constexpr Amount kAmounts[] = {
                {"Stone", &TileDefinition::stone},
                {"Coal", &TileDefinition::coal},
                {"Iron", &TileDefinition::iron},
                {"Gold", &TileDefinition::gold},
            };

            if (!expectObject(tile, "a tile", error) ||
                !readIntegerMember(tile, "ID", definition.id, error)) {
                return false;
            }
            for (const Flag& flag : kFlags) {
                if (!readOptionalBool(tile, flag.key, definition.*flag.field, error)) {
                    return false;
                }
            }
            for (const Amount& amount : kAmounts) {
                if (!readOptionalAmount(tile, amount.key, definition.*amount.field, error)) {
                    return false;
                }
            }
            return readCorners(tile, kinds, definition, error) && readAnimLayers(tile, definition, error);
        }

    }

    TileDefinitionsResult parseKamTiles(std::string_view json, const TerrainKindTable& kinds) {
        const JsonParseResult parsed = parseJson(json);
        if (!parsed.ok()) {
            return failure(parsed.error);
        }
        const JsonValue root = parsed.document.root();
        JsonError error;
        JsonValue tilesValue;
        std::vector<JsonValue> entries;
        if (!expectObject(root, "the file", error) || !requireMember(root, "Tiles", tilesValue, error) ||
            !readArray(tilesValue, "'Tiles'", entries, error)) {
            return failure(std::move(error));
        }

        // Placed by id, so the order in the file does not matter but every id must appear once.
        std::vector<std::optional<TileDefinition>> byId(entries.size());
        for (const JsonValue& entry : entries) {
            TileDefinition definition;
            if (!readTile(entry, kinds, definition, error)) {
                return failure(std::move(error));
            }
            if (definition.id >= byId.size()) {
                return failure(entry.find("ID").error("tile id " + std::to_string(definition.id) +
                                                      " is outside 0.." + std::to_string(entries.size() - 1) +
                                                      " (ids must cover 0..N-1 without gaps)"));
            }
            if (byId[definition.id]) {
                return failure(
                    entry.find("ID").error("tile id " + std::to_string(definition.id) + " is defined twice"));
            }
            byId[definition.id] = std::move(definition);
        }

        TileDefinitionsResult result;
        result.tiles.reserve(byId.size());
        for (std::optional<TileDefinition>& definition : byId) {
            result.tiles.push_back(std::move(*definition)); // every slot is filled: N entries, N distinct ids
        }
        return result;
    }

    TileDefinitionsResult readKamTiles(const std::filesystem::path& path, const TerrainKindTable& kinds) {
        TileDefinitionsResult result;
        if (const auto text = readTextFile(path)) {
            result = parseKamTiles(*text, kinds);
        } else {
            result.error.message = "cannot read the file";
        }
        if (!result.ok()) {
            result.error.file = path.string();
        }
        return result;
    }

}
