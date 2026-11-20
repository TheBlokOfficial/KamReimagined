#include <kr/data/json_fields.hpp>
#include <kr/data/terrain_kinds.hpp>

#include <cstddef>
#include <utility>

namespace kr::data {

    namespace {

        using namespace json_fields;

        // Kind numbers are stored in a byte on every vertex.
        constexpr std::uint8_t kMaxKind = 255;

        struct Slot {
            std::optional<TerrainKindInfo> info;
            JsonValue definedAt;
        };

        bool readKind(const JsonValue& entry, std::uint8_t& number, TerrainKindInfo& info, JsonError& error) {
            std::string_view name;
            if (!expectObject(entry, "a kind", error) ||
                !checkKeys(entry,
                           {"number", "name", "baseTile", "order", "factorable", "walkable", "water", "sand",
                            "soil", "impassableCorner", "roadable", "noRoadCorner"},
                           error) ||
                !readIntegerMember(entry, "number", number, error, std::uint8_t{0}, kMaxKind) ||
                !readStringMember(entry, "name", name, error) ||
                !readIntegerMember(entry, "baseTile", info.base.tileId, error) ||
                !readIntegerMember(entry, "order", info.base.order, error)) {
                return false;
            }
            const std::pair<std::string_view, bool*> optionalFlags[] = {
                {"factorable", &info.factorable},
                {"walkable", &info.walkable},
                {"water", &info.water},
                {"sand", &info.sand},
                {"soil", &info.soil},
                {"impassableCorner", &info.impassableCorner},
                {"roadable", &info.roadable},
                {"noRoadCorner", &info.noRoadCorner},
            };
            for (const auto& [key, out] : optionalFlags) {
                if (const JsonValue value = entry.find(key);
                    value.valid() && !readBool(value, inQuotes(key), *out, error)) {
                    return false;
                }
            }
            info.name = std::string(name);
            return true;
        }

        TerrainKindsResult failure(JsonError error) {
            TerrainKindsResult result;
            result.error = std::move(error);
            return result;
        }

    }

    std::optional<std::uint8_t> TerrainKindTable::findByName(std::string_view name) const noexcept {
        for (std::size_t kind = 0; kind < kinds.size(); ++kind) {
            if (kinds[kind].name == name) {
                return static_cast<std::uint8_t>(kind);
            }
        }
        return std::nullopt;
    }

    std::vector<TerrainBaseTile> TerrainKindTable::baseTiles() const {
        std::vector<TerrainBaseTile> result;
        result.reserve(kinds.size());
        for (const TerrainKindInfo& kind : kinds) {
            result.push_back(kind.base);
        }
        return result;
    }

    TerrainKindsResult parseTerrainKinds(std::string_view json) {
        const JsonParseResult parsed = parseJson(json);
        if (!parsed.ok()) {
            return failure(parsed.error);
        }
        const JsonValue root = parsed.document.root();
        JsonError error;
        JsonValue kindsValue;
        std::vector<JsonValue> entries;
        if (!expectObject(root, "the file", error) || !checkKeys(root, {"kinds"}, error) ||
            !requireMember(root, "kinds", kindsValue, error) ||
            !readArray(kindsValue, "'kinds'", entries, error)) {
            return failure(std::move(error));
        }
        if (entries.empty()) {
            return failure(kindsValue.error("no terrain kinds defined"));
        }

        std::vector<Slot> slots;
        for (const JsonValue& entry : entries) {
            std::uint8_t number = 0;
            TerrainKindInfo info;
            if (!readKind(entry, number, info, error)) {
                return failure(std::move(error));
            }
            if (number >= slots.size()) {
                slots.resize(std::size_t{number} + 1);
            }
            if (slots[number].info) {
                const JsonPosition first = slots[number].definedAt.position();
                return failure(entry.error("kind " + std::to_string(number) + " is already defined on line " +
                                           std::to_string(first.line)));
            }
            for (const Slot& slot : slots) {
                if (slot.info && slot.info->name == info.name) {
                    return failure(entry.error("kind name " + inQuotes(info.name) +
                                               " is already used on line " +
                                               std::to_string(slot.definedAt.position().line)));
                }
            }
            slots[number] = Slot{std::move(info), entry};
        }

        TerrainKindsResult result;
        result.table.kinds.reserve(slots.size());
        for (std::size_t kind = 0; kind < slots.size(); ++kind) {
            if (!slots[kind].info) {
                return failure(kindsValue.error("kind " + std::to_string(kind) +
                                                " is missing (kinds must cover 0.." +
                                                std::to_string(slots.size() - 1) + " without gaps)"));
            }
            result.table.kinds.push_back(std::move(*slots[kind].info));
        }
        return result;
    }

    TerrainKindsResult readTerrainKinds(const std::filesystem::path& path) {
        TerrainKindsResult result;
        if (const auto text = readTextFile(path)) {
            result = parseTerrainKinds(*text);
        } else {
            result.error.message = "cannot read the file";
        }
        if (!result.ok()) {
            result.error.file = path.string();
        }
        return result;
    }

}
