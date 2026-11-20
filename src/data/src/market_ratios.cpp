#include <kr/data/json_fields.hpp>
#include <kr/data/market_ratios.hpp>

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace kr::data {

    namespace {

        using namespace json_fields;

        bool readKeys(const JsonValue& value, std::vector<std::string>& keys, JsonError& error) {
            std::vector<JsonValue> elements;
            if (!readArray(value, "'wares'", elements, error)) {
                return false;
            }
            if (elements.size() != kMarketWareCount) {
                error = value.error("'wares' must list " + std::to_string(kMarketWareCount) + " ware keys");
                return false;
            }
            for (const JsonValue& element : elements) {
                std::string_view key;
                if (!readString(element, "a ware key", key, error)) {
                    return false;
                }
                if (std::ranges::find(keys, key) != keys.end()) {
                    error = element.error("ware key '" + std::string(key) + "' is repeated");
                    return false;
                }
                keys.emplace_back(key);
            }
            return true;
        }

        bool readRatios(const JsonValue& value, MarketRatios& table, JsonError& error) {
            std::vector<JsonValue> rows;
            if (!readArray(value, "'ratios'", rows, error)) {
                return false;
            }
            if (rows.size() != kMarketWareCount) {
                error = value.error("'ratios' must have " + std::to_string(kMarketWareCount) + " rows");
                return false;
            }
            for (std::size_t from = 0; from < rows.size(); ++from) {
                std::vector<JsonValue> cells;
                if (!readArray(rows[from], "a ratio row", cells, error)) {
                    return false;
                }
                if (cells.size() != kMarketWareCount) {
                    error = rows[from].error("a ratio row must have " + std::to_string(kMarketWareCount) +
                                             " entries");
                    return false;
                }
                for (std::size_t to = 0; to < cells.size(); ++to) {
                    std::vector<JsonValue> pair;
                    if (!readArray(cells[to], "a ratio entry", pair, error)) {
                        return false;
                    }
                    if (pair.size() != 2) {
                        error = cells[to].error("a ratio entry must be [ratioFrom, ratioTo]");
                        return false;
                    }
                    MarketRatio& ratio = table.ratios[from][to];
                    if (!readInteger(pair[0], "'ratioFrom'", ratio.from, error, std::uint8_t{1}) ||
                        !readInteger(pair[1], "'ratioTo'", ratio.to, error, std::uint8_t{1})) {
                        return false;
                    }
                    if (from == to ? (ratio.from != 1 || ratio.to != 1)
                                   : (ratio.from != 1 && ratio.to != 1)) {
                        error = cells[to].error(from == to ? "a diagonal entry must be [1, 1]"
                                                           : "one ratio of a pair must be 1");
                        return false;
                    }
                }
            }
            return true;
        }

        bool readNearTies(const JsonValue& value, MarketRatios& table, JsonError& error) {
            std::vector<JsonValue> pairs;
            if (!readArray(value, "'nearTies'", pairs, error)) {
                return false;
            }
            for (const JsonValue& entry : pairs) {
                std::vector<JsonValue> keys;
                std::array<std::uint8_t, 2> ids{};
                if (!readArray(entry, "a near tie", keys, error)) {
                    return false;
                }
                if (keys.size() != 2) {
                    error = entry.error("a near tie must be [from, to] ware keys");
                    return false;
                }
                for (std::size_t i = 0; i < 2; ++i) {
                    std::string_view key;
                    if (!readString(keys[i], "a ware key", key, error)) {
                        return false;
                    }
                    const auto found = std::ranges::find(table.wareKeys, key);
                    if (found == table.wareKeys.end()) {
                        error = keys[i].error("unknown ware key '" + std::string(key) + "'");
                        return false;
                    }
                    ids[i] = static_cast<std::uint8_t>(found - table.wareKeys.begin());
                }
                table.nearTies.emplace_back(ids[0], ids[1]);
            }
            return true;
        }

        MarketRatiosResult failure(JsonError error) {
            MarketRatiosResult result;
            result.error = std::move(error);
            return result;
        }

    }

    MarketRatiosResult parseMarketRatios(std::string_view json) {
        const JsonParseResult parsed = parseJson(json);
        if (!parsed.ok()) {
            return failure(parsed.error);
        }
        const JsonValue root = parsed.document.root();
        JsonError error;
        JsonValue waresValue;
        JsonValue ratiosValue;
        JsonValue tiesValue;
        MarketRatiosResult result;
        if (!expectObject(root, "the file", error) ||
            !checkKeys(root, {"comment", "wares", "ratios", "nearTies"}, error) ||
            !requireMember(root, "wares", waresValue, error) ||
            !requireMember(root, "ratios", ratiosValue, error) ||
            !requireMember(root, "nearTies", tiesValue, error) ||
            !readKeys(waresValue, result.table.wareKeys, error) ||
            !readRatios(ratiosValue, result.table, error) || !readNearTies(tiesValue, result.table, error)) {
            return failure(std::move(error));
        }
        return result;
    }

    MarketRatiosResult readMarketRatios(const std::filesystem::path& path) {
        MarketRatiosResult result;
        if (const auto text = readTextFile(path)) {
            result = parseMarketRatios(*text);
        } else {
            result.error.message = "cannot read the file";
        }
        if (!result.ok()) {
            result.error.file = path.string();
        }
        return result;
    }

}
