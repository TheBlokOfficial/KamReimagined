#include "scenario_parse_internal.hpp"

#include <algorithm>

namespace kr::content::scenario_parse {

    bool Parser::ref(const JsonValue& value, const std::string& path, ScenarioRef& out) {
        if (value.asString()) {
            std::string_view name;
            out.isNumber = false;
            if (!readString(value, path, name, m_error)) {
                return false;
            }
            out.name = std::string(name);
            return true;
        }
        out.isNumber = true;
        return integer(value, path, out.number, std::uint8_t{0}, std::uint8_t{255});
    }

    bool Parser::point(const JsonValue& value, const std::string& path, ScenarioPoint& out) {
        std::vector<JsonValue> parts;
        if (!readArray(value, path, parts, m_error)) {
            return false;
        }
        if (parts.size() != 2) {
            return fail(value, path, "must be [x, y]");
        }
        // Not checked against the grid: the E2 example places things beyond its three rows, and the
        // importer rejects what does not fit the map.
        return integer(parts[0], indexPath(path, 0), out.x, std::uint16_t{0}, std::uint16_t{65535}) &&
               integer(parts[1], indexPath(path, 1), out.y, std::uint16_t{0}, std::uint16_t{65535});
    }

    bool Parser::claimId(const JsonValue& object, const std::string& path, IdKind kind, std::string& out) {
        const JsonValue value = object.find("id");
        if (!value.valid()) {
            return true;
        }
        std::string_view id;
        if (!readString(value, memberPath(path, "id"), id, m_error)) {
            return false;
        }
        if (!m_ids.emplace(std::string(id), kind).second) {
            return fail(value, memberPath(path, "id"), "duplicate id '" + std::string(id) + "'");
        }
        out = std::string(id);
        return true;
    }

    bool Parser::checkId(const JsonValue& value, const std::string& path, const std::string& id,
                         std::initializer_list<IdKind> allowed) {
        const auto found = m_ids.find(id);
        if (found == m_ids.end()) {
            return fail(value, path, "unknown id '" + id + "'");
        }
        if (std::ranges::find(allowed, found->second) == allowed.end()) {
            return fail(value, path,
                        "id '" + id + "' is a " +
                            (found->second == IdKind::House  ? "house"
                             : found->second == IdKind::Unit ? "unit"
                                                             : "group") +
                            ", which does not fit here");
        }
        return true;
    }

    bool Parser::optionalString(const JsonValue& object, std::string_view key, const std::string& path,
                                std::optional<std::string>& out) {
        const JsonValue value = object.find(key);
        if (!value.valid()) {
            return true;
        }
        std::string_view text;
        if (!readString(value, memberPath(path, key), text, m_error)) {
            return false;
        }
        out = std::string(text);
        return true;
    }

    bool Parser::optionalBool(const JsonValue& object, std::string_view key, const std::string& path,
                              std::optional<bool>& out) {
        const JsonValue value = object.find(key);
        if (!value.valid()) {
            return true;
        }
        bool flag = false;
        if (!readBool(value, memberPath(path, key), flag, m_error)) {
            return false;
        }
        out = flag;
        return true;
    }

    bool Parser::optionalBeastAges(const JsonValue& object, const std::string& path,
                                   std::optional<ScenarioBeastAges>& out) {
        const JsonValue value = object.find("beastAges");
        if (!value.valid()) {
            return true;
        }
        const std::string where = memberPath(path, "beastAges");
        std::vector<JsonValue> parts;
        if (!readArray(value, where, parts, m_error)) {
            return false;
        }
        ScenarioBeastAges ages{};
        if (parts.size() != ages.size()) {
            return fail(value, where, "must have exactly " + std::to_string(ages.size()) + " ages");
        }
        for (std::size_t i = 0; i < ages.size(); ++i) {
            if (!integer(parts[i], indexPath(where, i), ages[i], std::uint8_t{0}, std::uint8_t{3})) {
                return false;
            }
        }
        out = ages;
        return true;
    }

    // An object ware key -> count. The keys are not checked against wares.json here.
    bool Parser::wareCounts(const JsonValue& value, const std::string& path, std::uint16_t lowest,
                            std::vector<ScenarioWareCount>& out) {
        if (!isObject(value, path)) {
            return false;
        }
        for (const JsonMember& member : value.members()) {
            const std::string memberText = memberPath(path, member.key);
            const auto same = [&](const ScenarioWareCount& other) { return other.ware == member.key; };
            if (std::ranges::any_of(out, same)) {
                return fail(member.value, memberText, "duplicate ware");
            }
            ScenarioWareCount entry;
            entry.ware = std::string(member.key);
            if (!integer(member.value, memberText, entry.count, lowest, std::uint16_t{65535})) {
                return false;
            }
            out.push_back(std::move(entry));
        }
        if (out.empty()) {
            return fail(value, path, "must not be empty");
        }
        return true;
    }

    bool Parser::run(const JsonValue& root) {
        JsonValue terrainValue;
        int format = 0;
        if (!isObject(root, "the file") ||
            !keys(root, "",
                  {"format",  "description", "seed",   "localHand", "defaultGoals", "fog",      "explored",
                   "terrain", "roads",       "fields", "players",   "houses",       "units",    "groups",
                   "events",  "orders",      "expect", "checks",    "slow",         "knownBug", "saveAt"}) ||
            !integerMember(root, "format", "", format)) {
            return false;
        }
        if (format != kScenarioFormat) {
            return fail(root.find("format"), "format",
                        "unsupported format " + std::to_string(format) + ", only 1");
        }
        if (const JsonValue description = root.find("description"); description.valid()) {
            const auto text = description.asString();
            if (!text) {
                return fail(description, "description", "must be a string");
            }
            m_file.description = std::string(*text);
        }
        if (!integerMember(root, "seed", "", m_file.seed) ||
            (root.find("localHand").valid() && !integerMember(root, "localHand", "", m_file.localHand)) ||
            !required(root, "terrain", "", terrainValue) || !readTerrain(terrainValue)) {
            return false;
        }
        if (const JsonValue goals = root.find("defaultGoals"); goals.valid()) {
            std::string_view text;
            if (!readString(goals, "defaultGoals", text, m_error)) {
                return false;
            }
            if (text == "build") {
                m_file.defaultGoals = DefaultGoals::Build;
            } else if (text == "fight") {
                m_file.defaultGoals = DefaultGoals::Fight;
            } else if (text != "none") {
                return fail(goals, "defaultGoals", "must be \"none\", \"build\" or \"fight\"");
            }
        }
        if (const JsonValue fog = root.find("fog"); fog.valid()) {
            std::string_view text;
            if (!readString(fog, "fog", text, m_error)) {
                return false;
            }
            if (text == "dynamic") {
                m_file.fog = sim::FogMode::Dynamic;
            } else if (text != "classic") {
                return fail(fog, "fog", "must be \"classic\" or \"dynamic\"");
            }
        }
        if (const JsonValue explored = root.find("explored"); explored.valid()) {
            std::string_view text;
            if (!readString(explored, "explored", text, m_error)) {
                return false;
            }
            if (text != "all") {
                return fail(explored, "explored", "must be \"all\"");
            }
            m_file.exploredAll = true;
        }
        if (const JsonValue slow = root.find("slow");
            slow.valid() && !readBool(slow, "slow", m_file.slow, m_error)) {
            return false;
        }
        if (const JsonValue known = root.find("knownBug"); known.valid()) {
            std::string_view text;
            if (!readString(known, "knownBug", text, m_error)) {
                return false;
            }
            m_file.knownBug = std::string(text);
        }
        if (!each(root, "saveAt", [&](const JsonValue& v, const std::string& p) {
                std::uint32_t tick = 0;
                if (!integer(v, p, tick, std::uint32_t{1}, std::numeric_limits<std::uint32_t>::max())) {
                    return false;
                }
                if (!m_file.saveAt.empty() && tick <= m_file.saveAt.back()) {
                    return fail(v, p, "must be above the tick before it");
                }
                m_file.saveAt.push_back(tick);
                return true;
            })) {
            return false;
        }
        if (const JsonValue checks = root.find("checks"); checks.valid() && !readChecks(checks)) {
            return false;
        }
        // The rules of a mission events file (ADR-0031): the array of its "events" key.
        if (const JsonValue events = root.find("events");
            events.valid() && !data::readMissionEventList(events, m_file.events, m_error)) {
            return false;
        }
        // Houses, units and groups are all read before the orders and expectations that refer to
        // their ids.
        return each(root, "roads",
                    [&](const JsonValue& v, const std::string& p) {
                        ScenarioPoint tile;
                        if (!point(v, p, tile)) {
                            return false;
                        }
                        m_file.roads.push_back(tile);
                        return true;
                    }) &&
               each(root, "fields",
                    [&](const JsonValue& v, const std::string& p) { return readFieldSetup(v, p); }) &&
               each(root, "players",
                    [&](const JsonValue& v, const std::string& p) { return readPlayer(v, p); }) &&
               each(root, "houses",
                    [&](const JsonValue& v, const std::string& p) {
                        return readPlacementEntry(v, p, IdKind::House);
                    }) &&
               each(root, "units",
                    [&](const JsonValue& v, const std::string& p) {
                        return readPlacementEntry(v, p, IdKind::Unit);
                    }) &&
               each(root, "groups",
                    [&](const JsonValue& v, const std::string& p) { return readGroup(v, p); }) &&
               each(root, "orders",
                    [&](const JsonValue& v, const std::string& p) { return readOrder(v, p); }) &&
               each(root, "expect",
                    [&](const JsonValue& v, const std::string& p) { return readExpect(v, p); });
    }

}

namespace kr::content {

    namespace {

        using data::JsonError;
        using data::JsonParseResult;
        using data::parseJson;
        using data::readTextFile;
        using scenario_parse::Parser;

        ScenarioResult failure(JsonError error) {
            ScenarioResult result;
            result.error = std::move(error);
            return result;
        }

    }

    const ScenarioLegendEntry* ScenarioTerrain::find(char symbol) const noexcept {
        for (const ScenarioLegendEntry& entry : legend) {
            if (entry.symbol == symbol) {
                return &entry;
            }
        }
        return nullptr;
    }

    ScenarioResult parseScenario(std::string_view json) {
        const JsonParseResult parsed = parseJson(json);
        if (!parsed.ok()) {
            return failure(parsed.error);
        }
        ScenarioResult result;
        Parser parser(result.scenario);
        if (!parser.run(parsed.document.root())) {
            return failure(parser.takeError());
        }
        return result;
    }

    ScenarioResult readScenario(const std::filesystem::path& path) {
        ScenarioResult result;
        if (const auto text = readTextFile(path)) {
            result = parseScenario(*text);
        } else {
            result.error.message = "cannot read the file";
        }
        if (!result.ok()) {
            result.error.file = path.string();
        }
        return result;
    }

}
