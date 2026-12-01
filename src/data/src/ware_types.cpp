#include <kr/data/json_fields.hpp>
#include <kr/data/ware_types.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace kr::data {

    namespace {

        using namespace json_fields;

        bool readGroup(const JsonValue& entry, WareGroup& group, JsonError& error) {
            const JsonValue value = entry.find("group");
            if (!value.valid()) {
                return true; // optional, default None
            }
            std::string_view name;
            if (!readString(value, "'group'", name, error)) {
                return false;
            }
            if (name == "food") {
                group = WareGroup::Food;
            } else if (name == "arms") {
                group = WareGroup::Arms;
            } else {
                error = value.error("'group' must be \"food\" or \"arms\"");
                return false;
            }
            return true;
        }

        bool readColor(const JsonValue& entry, Rgb8& color, JsonError& error) {
            const JsonValue value = entry.find("color");
            if (!value.valid()) {
                return true; // optional
            }
            std::string_view text;
            if (!readString(value, "'color'", text, error)) {
                return false;
            }
            bool valid = text.size() == 7 && text.front() == '#';
            std::uint32_t rgb = 0;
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
                error = value.error("'color' must be \"#RRGGBB\"");
                return false;
            }
            color = {static_cast<std::uint8_t>(rgb >> 16), static_cast<std::uint8_t>(rgb >> 8),
                     static_cast<std::uint8_t>(rgb)};
            return true;
        }

        bool readWare(const JsonValue& entry, WareDefinition& ware, JsonError& error) {
            std::string_view key;
            if (!expectObject(entry, "a ware", error) ||
                !checkKeys(entry, {"id", "key", "nameText", "icon", "group", "foodRestore", "color"},
                           error) ||
                !readColor(entry, ware.color, error) || !readIntegerMember(entry, "id", ware.id, error) ||
                !readKeyMember(entry, "key", key, error) ||
                !readIntegerMember(entry, "nameText", ware.nameText, error) ||
                !readIntegerMember(entry, "icon", ware.icon, error) || !readGroup(entry, ware.group, error)) {
                return false;
            }
            const JsonValue restore = entry.find("foodRestore");
            if (restore.valid() != (ware.group == WareGroup::Food)) {
                error = entry.error("'foodRestore' is required for food wares and allowed only for them");
                return false;
            }
            if (restore.valid() &&
                !readInteger(restore, "'foodRestore'", ware.foodRestore, error, std::uint16_t{1})) {
                return false;
            }
            ware.key = key;
            return true;
        }

        // Ids are saved in game state, so they are explicit and must cover 0..N-1 exactly once; the file
        // order does not matter. Also rejects a repeated key. Orders `wares` by id.
        bool orderById(const std::vector<JsonValue>& entries, std::vector<WareDefinition>& wares,
                       JsonError& error) {
            // Ware ids are stored as bytes (distribution rows, stock tables).
            if (wares.size() > 256) {
                error = entries[256].error("at most 256 wares are supported");
                return false;
            }
            for (std::size_t i = 0; i < wares.size(); ++i) {
                for (std::size_t j = 0; j < i; ++j) {
                    if (wares[j].key == wares[i].key) {
                        error = entries[i].error("ware key '" + wares[i].key + "' is already used");
                        return false;
                    }
                }
            }
            std::vector<std::optional<WareDefinition>> slots(wares.size());
            for (std::size_t i = 0; i < wares.size(); ++i) {
                const std::size_t id = wares[i].id;
                if (id >= slots.size()) {
                    error = entries[i].error("ware id " + std::to_string(id) + " outside 0.." +
                                             std::to_string(slots.size() - 1) + " (ids must be dense)");
                    return false;
                }
                if (slots[id]) {
                    error = entries[i].error("ware id " + std::to_string(id) + " is already used by '" +
                                             slots[id]->key + "'");
                    return false;
                }
                slots[id] = std::move(wares[i]);
            }
            for (std::size_t id = 0; id < slots.size(); ++id) {
                wares[id] = std::move(*slots[id]);
            }
            return true;
        }

        WaresResult failure(JsonError error) {
            WaresResult result;
            result.error = std::move(error);
            return result;
        }

    }

    std::optional<std::size_t> WareTable::idOfKey(std::string_view key) const noexcept {
        for (std::size_t i = 0; i < types.size(); ++i) {
            if (types[i].key == key) {
                return i;
            }
        }
        return std::nullopt;
    }

    WaresResult parseWares(std::string_view json) {
        const JsonParseResult parsed = parseJson(json);
        if (!parsed.ok()) {
            return failure(parsed.error);
        }
        const JsonValue root = parsed.document.root();
        JsonError error;
        JsonValue waresValue;
        std::vector<JsonValue> entries;
        if (!expectObject(root, "the file", error) || !checkKeys(root, {"wares"}, error) ||
            !requireMember(root, "wares", waresValue, error) ||
            !readArray(waresValue, "'wares'", entries, error)) {
            return failure(std::move(error));
        }

        WaresResult result;
        for (const JsonValue& entry : entries) {
            if (!readWare(entry, result.table.types.emplace_back(), error)) {
                return failure(std::move(error));
            }
        }
        if (!orderById(entries, result.table.types, error)) {
            return failure(std::move(error));
        }
        return result;
    }

    WaresResult readWares(const std::filesystem::path& path) {
        WaresResult result;
        if (const auto text = readTextFile(path)) {
            result = parseWares(*text);
        } else {
            result.error.message = "cannot read the file";
        }
        if (!result.ok()) {
            result.error.file = path.string();
        }
        return result;
    }

}
