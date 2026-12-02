#include <kr/data/json_fields.hpp>
#include <kr/data/market_look.hpp>

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace kr::data {

    namespace {

        using namespace json_fields;

        constexpr std::int32_t kSpriteSlotLimit = 100000;

        bool readSupply(const JsonValue& object, std::string_view key,
                        std::array<HouseBuildSupplyOffset, kHouseBuildSupplyLevels>& out, JsonError& error) {
            JsonValue value;
            std::vector<JsonValue> levels;
            if (!requireMember(object, key, value, error) ||
                !readArray(value, inQuotes(key), levels, error)) {
                return false;
            }
            if (levels.size() != kHouseBuildSupplyLevels) {
                error = value.error(inQuotes(key) + " must have " + std::to_string(kHouseBuildSupplyLevels) +
                                    " offsets");
                return false;
            }
            for (std::size_t level = 0; level < levels.size(); ++level) {
                std::vector<JsonValue> pair;
                if (!readArray(levels[level], "an offset", pair, error)) {
                    return false;
                }
                if (pair.size() != 2) {
                    error = levels[level].error("an offset must be [x, y]");
                    return false;
                }
                if (!readInteger(pair[0], "an offset x", out[level].moveX, error, std::int32_t{-1000},
                                 std::int32_t{1000}) ||
                    !readInteger(pair[1], "an offset y", out[level].moveY, error, std::int32_t{-1000},
                                 std::int32_t{1000})) {
                    return false;
                }
            }
            return true;
        }

        bool readWares(const JsonValue& value, MarketLook& look, JsonError& error) {
            std::vector<JsonValue> entries;
            if (!readArray(value, "'wares'", entries, error)) {
                return false;
            }
            if (entries.size() != kMarketWareCount) {
                error = value.error("'wares' must list " + std::to_string(kMarketWareCount) + " wares");
                return false;
            }
            for (std::size_t id = 0; id < entries.size(); ++id) {
                std::string_view key;
                MarketWareLook& ware = look.wares[id];
                if (!expectObject(entries[id], "a ware entry", error) ||
                    !checkKeys(entries[id], {"ware", "off", "count"}, error) ||
                    !readStringMember(entries[id], "ware", key, error) ||
                    !readIntegerMember(entries[id], "off", ware.off, error, std::int32_t{0},
                                       kSpriteSlotLimit) ||
                    !readIntegerMember(entries[id], "count", ware.count, error)) {
                    return false;
                }
                if (std::ranges::any_of(look.wares,
                                        [&](const MarketWareLook& other) { return other.key == key; })) {
                    error = entries[id].error("ware key '" + std::string(key) + "' is repeated");
                    return false;
                }
                ware.key = std::string(key);
            }
            return true;
        }

        MarketLookResult failure(JsonError error) {
            MarketLookResult result;
            result.error = std::move(error);
            return result;
        }

    }

    MarketLookResult parseMarketLook(std::string_view json) {
        const JsonParseResult parsed = parseJson(json);
        if (!parsed.ok()) {
            return failure(parsed.error);
        }
        const JsonValue root = parsed.document.root();
        JsonError error;
        JsonValue supply;
        JsonValue wares;
        MarketLookResult result;
        MarketLook& look = result.look;
        if (!expectObject(root, "the file", error) ||
            !checkKeys(root,
                       {"comment", "stonePic", "woodPic", "sight", "buildSupply", "wareBase", "wareOffsetX",
                        "wareOffsetY", "wares"},
                       error) ||
            !readIntegerMember(root, "stonePic", look.stonePic, error, std::int16_t{0}) ||
            !readIntegerMember(root, "woodPic", look.woodPic, error, std::int16_t{0}) ||
            !readIntegerMember(root, "sight", look.sight, error, std::int16_t{0}, std::int16_t{100}) ||
            !requireMember(root, "buildSupply", supply, error) ||
            !expectObject(supply, "'buildSupply'", error) || !checkKeys(supply, {"timber", "stone"}, error) ||
            !readSupply(supply, "timber", look.buildSupply[0], error) ||
            !readSupply(supply, "stone", look.buildSupply[1], error) ||
            !readIntegerMember(root, "wareBase", look.wareBase, error, std::int32_t{0}, kSpriteSlotLimit) ||
            !readIntegerMember(root, "wareOffsetX", look.wareOffsetX, error, std::int32_t{-1000},
                               std::int32_t{1000}) ||
            !readIntegerMember(root, "wareOffsetY", look.wareOffsetY, error, std::int32_t{-1000},
                               std::int32_t{1000}) ||
            !requireMember(root, "wares", wares, error) || !readWares(wares, look, error)) {
            return failure(std::move(error));
        }
        return result;
    }

    MarketLookResult readMarketLook(const std::filesystem::path& path) {
        MarketLookResult result;
        if (const auto text = readTextFile(path)) {
            result = parseMarketLook(*text);
        } else {
            result.error.message = "cannot read the file";
        }
        if (!result.ok()) {
            result.error.file = path.string();
        }
        return result;
    }

}
