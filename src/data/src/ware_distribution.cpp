#include <kr/data/json_fields.hpp>
#include <kr/data/ware_distribution.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace kr::data {

    namespace {

        using namespace json_fields;

        bool readSlot(const JsonValue& value, DistributionRow& row, JsonError& error) {
            JsonValue houseValue;
            std::string_view house;
            DistributionSlot slot;
            if (!expectObject(value, "a distribution slot", error) ||
                !checkKeys(value, {"house", "default"}, error) ||
                !requireMember(value, "house", houseValue, error) ||
                !readString(houseValue, "'house'", house, error) ||
                !readIntegerMember(value, "default", slot.initial, error, std::uint8_t{0},
                                   kMaxDistribution)) {
                return false;
            }
            if (std::ranges::find(row.slots, house, &DistributionSlot::house) != row.slots.end()) {
                error = houseValue.error("house type '" + std::string(house) + "' is repeated in its row");
                return false;
            }
            slot.house = house;
            row.slots.push_back(std::move(slot));
            return true;
        }

        bool readRow(const JsonValue& value, WareDistribution& table, JsonError& error) {
            JsonValue wareValue;
            JsonValue slotsValue;
            std::string_view ware;
            std::vector<JsonValue> slots;
            if (!expectObject(value, "a distribution row", error) ||
                !checkKeys(value, {"ware", "slots"}, error) ||
                !requireMember(value, "ware", wareValue, error) ||
                !readString(wareValue, "'ware'", ware, error) ||
                !requireMember(value, "slots", slotsValue, error) ||
                !readArray(slotsValue, "'slots'", slots, error)) {
                return false;
            }
            if (std::ranges::find(table.rows, ware, &DistributionRow::ware) != table.rows.end()) {
                error = wareValue.error("ware '" + std::string(ware) + "' is repeated");
                return false;
            }
            if (slots.empty() || slots.size() > kDistributionSlots) {
                error =
                    slotsValue.error("'slots' must hold 1.." + std::to_string(kDistributionSlots) + " slots");
                return false;
            }
            DistributionRow& row = table.rows.emplace_back();
            row.ware = ware;
            return std::ranges::all_of(slots,
                                       [&](const JsonValue& slot) { return readSlot(slot, row, error); });
        }

        WareDistributionResult failure(JsonError error) {
            WareDistributionResult result;
            result.error = std::move(error);
            return result;
        }

    }

    WareDistributionResult parseWareDistribution(std::string_view json) {
        const JsonParseResult parsed = parseJson(json);
        if (!parsed.ok()) {
            return failure(parsed.error);
        }
        const JsonValue root = parsed.document.root();
        JsonError error;
        JsonValue rowsValue;
        std::vector<JsonValue> rows;
        WareDistributionResult result;
        if (!expectObject(root, "the file", error) || !checkKeys(root, {"comment", "rows"}, error) ||
            !requireMember(root, "rows", rowsValue, error) || !readArray(rowsValue, "'rows'", rows, error)) {
            return failure(std::move(error));
        }
        if (rows.size() > kDistributionRows) {
            return failure(
                rowsValue.error("'rows' must hold at most " + std::to_string(kDistributionRows) + " rows"));
        }
        for (const JsonValue& row : rows) {
            if (!readRow(row, result.table, error)) {
                return failure(std::move(error));
            }
        }
        return result;
    }

    WareDistributionResult readWareDistribution(const std::filesystem::path& path) {
        WareDistributionResult result;
        if (const auto text = readTextFile(path)) {
            result = parseWareDistribution(*text);
        } else {
            result.error.message = "cannot read the file";
        }
        if (!result.ok()) {
            result.error.file = path.string();
        }
        return result;
    }

    std::string resolveWareDistribution(WareDistribution& table, const WareTable& wares,
                                        const HouseTypeTable& houses) {
        for (DistributionRow& row : table.rows) {
            const std::optional<std::size_t> ware = wares.idOfKey(row.ware);
            if (!ware) {
                return "unknown ware '" + row.ware + "'";
            }
            row.id = static_cast<std::uint8_t>(*ware);
            for (DistributionSlot& slot : row.slots) {
                const auto type = std::ranges::find(houses.types, slot.house, &HouseTypeDefinition::key);
                if (type == houses.types.end()) {
                    return "unknown house type '" + slot.house + "'";
                }
                if (std::ranges::find(type->inputs, row.ware) == type->inputs.end()) {
                    return "house type '" + slot.house + "' does not take '" + row.ware + "'";
                }
                slot.houseType = static_cast<std::uint8_t>(type - houses.types.begin());
            }
        }
        return {};
    }

}
