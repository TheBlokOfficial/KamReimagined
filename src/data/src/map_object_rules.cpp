#include <kr/data/json_fields.hpp>
#include <kr/data/map_object_rules.hpp>

#include <algorithm>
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

        bool readStage(const JsonValue& entry, FieldStage& stage, JsonError& error) {
            if (!expectObject(entry, "a field stage", error) ||
                !checkKeys(entry, {"tile", "object", "fromAge", "stubble", "missionDraw"}, error) ||
                !readIntegerMember(entry, "tile", stage.tile, error)) {
                return false;
            }
            if (const JsonValue draw = entry.find("missionDraw");
                draw.valid() && !readInteger(draw, "'missionDraw'", stage.missionDraw, error, std::uint8_t{1},
                                             std::uint8_t{254})) {
                return false;
            }
            if (const JsonValue stubble = entry.find("stubble");
                stubble.valid() && !readBool(stubble, "'stubble'", stage.stubble, error)) {
                return false;
            }
            if (stage.stubble) {
                if (entry.find("fromAge").valid()) {
                    error = entry.error("a stubble stage has no 'fromAge'");
                    return false;
                }
            } else if (!readIntegerMember(entry, "fromAge", stage.fromAge, error)) {
                return false;
            }
            const JsonValue object = entry.find("object");
            if (!object.valid()) {
                return true; // no object
            }
            if (const auto text = object.asString(); text && *text == "keep") {
                stage.keepObject = true;
                return true;
            }
            return readInteger(object, "'object' (an id or \"keep\")", stage.object, error, std::uint8_t{0},
                               std::uint8_t{254});
        }

        bool readStages(const JsonValue& fields, std::string_view key, std::vector<FieldStage>& out,
                        std::uint8_t& ripenAt, JsonError& error) {
            const JsonValue list = fields.find(key);
            std::vector<JsonValue> entries;
            if (!list.valid()) {
                return true;
            }
            if (!readArray(list, inQuotes(key), entries, error)) {
                return false;
            }
            std::size_t stubbles = 0;
            std::optional<std::uint8_t> lastAge;
            for (const JsonValue& entry : entries) {
                FieldStage& stage = out.emplace_back();
                if (!readStage(entry, stage, error)) {
                    return false;
                }
                if (stage.stubble) {
                    ++stubbles;
                } else if (lastAge && stage.fromAge <= *lastAge) {
                    error = entry.error("'fromAge' must be strictly ascending");
                    return false;
                } else {
                    lastAge = stage.fromAge;
                }
            }
            // fieldStageIndex needs a ripe stage to end the ages and one stubble stage for cut corn.
            if (!out.empty() && lastAge != std::uint8_t{255}) {
                error = list.error(inQuotes(key) + " must end with a stage of 'fromAge' 255 (ripe)");
                return false;
            }
            if (!out.empty() && stubbles != (key == "corn" ? 1U : 0U)) {
                error = list.error(inQuotes(key) + (key == "corn" ? " needs exactly one stubble stage"
                                                                  : " has no stubble stage"));
                return false;
            }
            if (out.empty()) {
                return true;
            }
            const JsonValue ripenList = fields.find("ripenAt");
            const JsonValue ripen = ripenList.find(key);
            if (!ripen.valid()) {
                error = fields.error("'ripenAt' needs a value for " + inQuotes(key));
                return false;
            }
            if (!readInteger(ripen, "'ripenAt'", ripenAt, error, std::uint8_t{1}, std::uint8_t{254})) {
                return false;
            }
            // The growing stages must all be reached before the field turns ripe.
            for (const FieldStage& stage : out) {
                if (!stage.stubble && stage.fromAge != 255 && stage.fromAge >= ripenAt) {
                    error = ripen.error("'ripenAt' must exceed every growing stage's 'fromAge'");
                    return false;
                }
            }
            // A mission field's drawn age must stay inside its stage and below the jump to ripe, or it would
            // show another stage than the mission placed.
            for (std::size_t i = 0; i < out.size(); ++i) {
                const FieldStage& stage = out[i];
                if (stage.missionDraw == 0) {
                    continue;
                }
                unsigned limit = stage.stubble || stage.fromAge == 255 ? stage.fromAge + 1U : ripenAt;
                for (std::size_t j = i + 1; j < out.size(); ++j) {
                    if (!out[j].stubble) {
                        limit = std::min(limit, static_cast<unsigned>(out[j].fromAge));
                        break;
                    }
                }
                if (stage.fromAge + stage.missionDraw > limit) {
                    error = list.error(inQuotes(key) + " has a 'missionDraw' reaching past its stage");
                    return false;
                }
            }
            return true;
        }

        bool readFields(const JsonValue& root, FieldStages& out, JsonError& error) {
            const JsonValue fields = root.find("fields");
            if (!fields.valid()) {
                return true;
            }
            if (!expectObject(fields, "'fields'", error) ||
                !checkKeys(fields, {"corn", "wine", "ripenAt"}, error)) {
                return false;
            }
            if (const JsonValue ripen = fields.find("ripenAt");
                ripen.valid() &&
                (!expectObject(ripen, "'ripenAt'", error) || !checkKeys(ripen, {"corn", "wine"}, error))) {
                return false;
            }
            return readStages(fields, "corn", out.corn, out.cornRipenAt, error) &&
                   readStages(fields, "wine", out.wine, out.wineRipenAt, error);
        }

        bool readTreeObject(const JsonValue& entry, std::string_view key, std::uint8_t& out,
                            JsonError& error) {
            JsonValue value;
            return requireMember(entry, key, value, error) &&
                   readInteger(value, inQuotes(key), out, error, std::uint8_t{0}, std::uint8_t{254});
        }

        bool readTrees(const JsonValue& root, std::vector<TreeSpecies>& out, JsonError& error) {
            const JsonValue list = root.find("trees");
            std::vector<JsonValue> entries;
            if (!list.valid()) {
                return true;
            }
            if (!readArray(list, "'trees'", entries, error)) {
                return false;
            }
            for (const JsonValue& entry : entries) {
                TreeSpecies& species = out.emplace_back();
                if (!expectObject(entry, "a tree species", error) ||
                    !checkKeys(entry, {"age1", "age2", "age3", "full", "fall", "stump"}, error) ||
                    !readTreeObject(entry, "age1", species.age1, error) ||
                    !readTreeObject(entry, "age2", species.age2, error) ||
                    !readTreeObject(entry, "age3", species.age3, error) ||
                    !readTreeObject(entry, "full", species.full, error) ||
                    !readTreeObject(entry, "fall", species.fall, error) ||
                    !readTreeObject(entry, "stump", species.stump, error)) {
                    return false;
                }
            }
            return true;
        }

        bool readTreeAges(const JsonValue& root, bool required, TreeAges& out, JsonError& error) {
            const JsonValue ages = root.find("treeAges");
            if (!ages.valid()) {
                if (required) {
                    error = root.error("'treeAges' is required when 'trees' lists a species");
                }
                return !required;
            }
            if (!expectObject(ages, "'treeAges'", error) ||
                !checkKeys(ages, {"age1", "age2", "age3", "full"}, error) ||
                !readIntegerMember(ages, "age1", out.age1, error) ||
                !readIntegerMember(ages, "age2", out.age2, error) ||
                !readIntegerMember(ages, "age3", out.age3, error) ||
                !readIntegerMember(ages, "full", out.full, error)) {
                return false;
            }
            if (out.age1 < 1 || out.age1 >= out.age2 || out.age2 >= out.age3 || out.age3 >= out.full) {
                error = ages.error("'treeAges' must be strictly ascending from age1 >= 1");
                return false;
            }
            return true;
        }

        bool readByteList(const JsonValue& entry, std::string_view key, std::uint8_t maximum,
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
            return true;
        }

        bool readSaplings(const JsonValue& root, std::size_t speciesCount, std::size_t kindCount,
                          std::vector<SaplingSet>& out, JsonError& error) {
            const JsonValue list = root.find("saplings");
            std::vector<JsonValue> entries;
            if (!list.valid()) {
                return true;
            }
            if (!readArray(list, "'saplings'", entries, error)) {
                return false;
            }
            std::array<bool, 256> seen{};
            for (const JsonValue& entry : entries) {
                SaplingSet& set = out.emplace_back();
                if (!expectObject(entry, "a sapling set", error) ||
                    !checkKeys(entry, {"kinds", "species"}, error)) {
                    return false;
                }
                if (kindCount == 0) {
                    error = entry.error("'saplings' needs terrain kinds to list");
                    return false;
                }
                if (!readByteList(entry, "kinds",
                                  static_cast<std::uint8_t>(std::min<std::size_t>(kindCount - 1, 255)),
                                  set.kinds, error)) {
                    return false;
                }
                if (speciesCount == 0) {
                    error = entry.error("'saplings' needs 'trees' to list a species");
                    return false;
                }
                if (!readByteList(entry, "species",
                                  static_cast<std::uint8_t>(std::min<std::size_t>(speciesCount - 1, 255)),
                                  set.species, error)) {
                    return false;
                }
                if (set.species.empty()) {
                    error = entry.error("a sapling set needs at least one species");
                    return false;
                }
                for (const std::uint8_t kind : set.kinds) {
                    if (std::exchange(seen[kind], true)) {
                        error = entry.error("terrain kind " + std::to_string(kind) +
                                            " is listed twice in 'saplings'");
                        return false;
                    }
                }
            }
            return true;
        }

        MapObjectRulesResult failure(JsonError error) {
            MapObjectRulesResult result;
            result.error = std::move(error);
            return result;
        }

    }

    std::optional<std::size_t> fieldStageIndex(std::span<const FieldStage> stages, std::uint8_t age,
                                               bool stubble) noexcept {
        std::optional<std::size_t> found;
        for (std::size_t i = 0; i < stages.size(); ++i) {
            if (stubble) {
                if (stages[i].stubble && age == 0) {
                    return i;
                }
            } else if (!stages[i].stubble && stages[i].fromAge <= age) {
                found = i; // stages ascend by fromAge, so the last fitting one is the age's
            }
        }
        return found;
    }

    MapObjectRulesResult parseMapObjectRules(std::string_view json, std::size_t terrainKindCount) {
        const JsonParseResult parsed = parseJson(json);
        if (!parsed.ok()) {
            return failure(parsed.error);
        }
        const JsonValue root = parsed.document.root();
        JsonError error;
        JsonValue objectsValue;
        std::vector<JsonValue> entries;
        MapObjectRulesResult result;
        if (!expectObject(root, "the file", error) ||
            !checkKeys(root, {"objects", "fields", "trees", "treeAges", "saplings"}, error) ||
            !requireMember(root, "objects", objectsValue, error) ||
            !readArray(objectsValue, "'objects'", entries, error) ||
            !readFields(root, result.table.fields, error) || !readTrees(root, result.table.trees, error) ||
            !readTreeAges(root, !result.table.trees.empty(), result.table.treeAges, error) ||
            !readSaplings(root, result.table.trees.size(), terrainKindCount, result.table.saplings, error)) {
            return failure(std::move(error));
        }

        std::array<std::optional<std::size_t>, 256> definedOnLine{};
        for (const JsonValue& entry : entries) {
            std::uint8_t id = 0;
            MapObjectRules rules;
            if (!expectObject(entry, "an object", error) ||
                !checkKeys(entry, {"id", "killByRoad", "tree"}, error) ||
                !readIntegerMember(entry, "id", id, error) ||
                !readKillByRoad(entry, rules.killByRoad, error)) {
                return failure(std::move(error));
            }
            if (const JsonValue tree = entry.find("tree");
                tree.valid() && !readBool(tree, "'tree'", rules.tree, error)) {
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

    MapObjectRulesResult readMapObjectRules(const std::filesystem::path& path, std::size_t terrainKindCount) {
        MapObjectRulesResult result;
        if (const auto text = readTextFile(path)) {
            result = parseMapObjectRules(*text, terrainKindCount);
        } else {
            result.error.message = "cannot read the file";
        }
        if (!result.ok()) {
            result.error.file = path.string();
        }
        return result;
    }

}
