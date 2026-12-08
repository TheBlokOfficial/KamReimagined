#include <kr/data/json_fields.hpp>
#include <kr/data/maturity.hpp>

#include <array>
#include <utility>

namespace kr::data {

    namespace {

        using namespace json_fields;

        // Indexed by MaturityLevel.
        constexpr std::array<std::string_view, 2> kLevelNames{"inProgress", "open"};

        MaturityResult failure(JsonError error) {
            MaturityResult result;
            result.error = std::move(error);
            return result;
        }

        // An area may be left out: it stays in progress.
        bool readArea(const JsonValue& areas, std::string_view key, MaturityLevel& level, JsonError& error) {
            const JsonValue value = areas.find(key);
            return !value.valid() || readName(value, inQuotes(key), kLevelNames, level, error);
        }

    }

    AreaAccess areaAccess(const MaturityTable& table, bool playerMode) noexcept {
        const auto open = [playerMode](MaturityLevel level) {
            return !playerMode || level == MaturityLevel::Open;
        };
        return {open(table.singleMissions), open(table.loadGame), open(table.campaigns),
                open(table.multiplayer), open(table.skirmish)};
    }

    MaturityResult parseMaturity(std::string_view json) {
        const JsonParseResult parsed = parseJson(json);
        if (!parsed.ok()) {
            return failure(parsed.error);
        }
        const JsonValue root = parsed.document.root();
        JsonError error;
        MaturityResult result;
        JsonValue areas;
        if (!expectObject(root, "the file", error) || !checkKeys(root, {"areas"}, error) ||
            !requireMember(root, "areas", areas, error) || !expectObject(areas, "'areas'", error) ||
            !checkKeys(areas, {"singleMissions", "loadGame", "campaigns", "multiplayer", "skirmish"},
                       error) ||
            !readArea(areas, "singleMissions", result.table.singleMissions, error) ||
            !readArea(areas, "loadGame", result.table.loadGame, error) ||
            !readArea(areas, "campaigns", result.table.campaigns, error) ||
            !readArea(areas, "multiplayer", result.table.multiplayer, error) ||
            !readArea(areas, "skirmish", result.table.skirmish, error)) {
            return failure(std::move(error));
        }
        return result;
    }

    MaturityResult readMaturity(const std::filesystem::path& path) {
        MaturityResult result;
        if (const auto text = readTextFile(path)) {
            result = parseMaturity(*text);
        } else {
            result.error.message = "cannot read the file";
        }
        if (!result.ok()) {
            result.error.file = path.string();
        }
        return result;
    }

}
