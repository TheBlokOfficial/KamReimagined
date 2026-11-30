#include <kr/data/json.hpp>
#include <kr/data/json_fields.hpp>
#include <kr/data/mission_unlocks.hpp>

#include <string>
#include <utility>

namespace kr::data {

    namespace {

        namespace jf = json_fields;

        constexpr std::string_view kModeNames[] = {"default", "blocked", "granted"};

        bool validId(std::int64_t id) noexcept {
            return id >= 0 && id < kHouseScriptIdCount && id != kHouseScriptIdUnused;
        }

        // The ids of one start list go to `start`; a second mention of an id is an error.
        bool readStartList(const JsonValue& object, std::string_view key, UnlockMode mode,
                           std::array<bool, kHouseScriptIdCount>& seen, HandUnlocks& hand, JsonError& error) {
            JsonValue list;
            std::vector<JsonValue> items;
            if (!jf::requireMember(object, key, list, error) ||
                !jf::readArray(list, jf::inQuotes(key), items, error)) {
                return false;
            }
            for (const JsonValue& item : items) {
                std::int64_t id = -1;
                if (const auto number = item.asInt64()) {
                    id = *number;
                }
                if (!validId(id)) {
                    error =
                        item.error("house id must be a script id in 0.." +
                                   std::to_string(kHouseScriptIdCount - 1) + " other than the unused one");
                    return false;
                }
                if (seen[static_cast<std::size_t>(id)]) {
                    error = item.error("house id " + std::to_string(id) + " is listed twice");
                    return false;
                }
                seen[static_cast<std::size_t>(id)] = true;
                hand.start[static_cast<std::size_t>(id)] = mode;
            }
            return true;
        }

        bool readRule(const JsonValue& value, UnlockRule& rule, JsonError& error) {
            if (!jf::expectObject(value, "a rule", error) ||
                !jf::checkKeys(value, {"when", "type", "mode"}, error)) {
                return false;
            }
            std::uint8_t last = kHouseScriptIdCount - 1;
            if (!jf::readIntegerMember(value, "when", rule.when, error, std::uint8_t{0}, last) ||
                !jf::readIntegerMember(value, "type", rule.type, error, std::uint8_t{0}, last)) {
                return false;
            }
            if (!validId(rule.when) || !validId(rule.type)) {
                error = value.error("a rule names the unused house id");
                return false;
            }
            std::string_view mode;
            if (!jf::readStringMember(value, "mode", mode, error)) {
                return false;
            }
            if (mode == "granted") {
                rule.mode = UnlockMode::Granted;
            } else if (mode == "default") {
                rule.mode = UnlockMode::Default;
            } else {
                error = value.find("mode").error("rule mode must be \"granted\" or \"default\"");
                return false;
            }
            return true;
        }

        bool readHand(const JsonValue& value, HandUnlocks& hand, JsonError& error) {
            if (!jf::expectObject(value, "a hand", error) ||
                !jf::checkKeys(value, {"hand", "blocked", "default", "granted", "rules"}, error) ||
                !jf::readIntegerMember(value, "hand", hand.hand, error, std::uint8_t{0}, std::uint8_t{15})) {
                return false;
            }
            std::array<bool, kHouseScriptIdCount> seen{};
            seen[kHouseScriptIdUnused] = true;
            if (!readStartList(value, "blocked", UnlockMode::Blocked, seen, hand, error) ||
                !readStartList(value, "default", UnlockMode::Default, seen, hand, error) ||
                !readStartList(value, "granted", UnlockMode::Granted, seen, hand, error)) {
                return false;
            }
            for (std::size_t id = 0; id < seen.size(); ++id) {
                if (!seen[id]) {
                    error = value.error("house id " + std::to_string(id) + " is in no start list");
                    return false;
                }
            }
            JsonValue rules;
            std::vector<JsonValue> items;
            if (!jf::requireMember(value, "rules", rules, error) ||
                !jf::readArray(rules, "'rules'", items, error)) {
                return false;
            }
            for (const JsonValue& item : items) {
                UnlockRule rule;
                if (!readRule(item, rule, error)) {
                    return false;
                }
                hand.rules.push_back(rule);
            }
            return true;
        }

        MissionUnlocksResult build(const JsonParseResult& parsed) {
            if (!parsed.ok()) {
                return {.unlocks = std::nullopt, .error = parsed.error.toString()};
            }
            const JsonValue root = parsed.document.root();
            JsonError error;
            int version = 0;
            JsonValue handList;
            std::vector<JsonValue> items;
            MissionUnlocks result;
            if (jf::expectObject(root, "the unlock file", error) &&
                jf::checkKeys(root, {"version", "hands"}, error) &&
                jf::readIntegerMember(root, "version", version, error) &&
                jf::requireMember(root, "hands", handList, error) &&
                jf::readArray(handList, "'hands'", items, error)) {
                if (version != kMissionUnlocksVersion) {
                    error = root.find("version").error("unsupported unlock file version " +
                                                       std::to_string(version));
                } else {
                    for (const JsonValue& item : items) {
                        HandUnlocks hand;
                        if (!readHand(item, hand, error)) {
                            break;
                        }
                        if (!result.hands.empty() && result.hands.back().hand >= hand.hand) {
                            error = item.error("hands must be in ascending order, each once");
                            break;
                        }
                        result.hands.push_back(std::move(hand));
                    }
                }
            }
            if (!error.empty()) {
                error.file = parsed.error.file;
                return {.unlocks = std::nullopt, .error = error.toString()};
            }
            return {.unlocks = std::move(result), .error = {}};
        }

    }

    MissionUnlocksResult parseMissionUnlocks(std::string_view text) {
        return build(parseJson(text));
    }

    MissionUnlocksResult readMissionUnlocks(const std::filesystem::path& path) {
        MissionUnlocksResult result = build(readJsonFile(path));
        return result;
    }

    std::string writeMissionUnlocks(const MissionUnlocks& unlocks) {
        JsonWriter writer;
        writer.beginObject();
        writer.addInt("version", kMissionUnlocksVersion);
        writer.beginArray("hands");
        for (const HandUnlocks& hand : unlocks.hands) {
            writer.beginObject();
            writer.addInt("hand", hand.hand);
            for (const UnlockMode mode : {UnlockMode::Blocked, UnlockMode::Default, UnlockMode::Granted}) {
                writer.beginArray(kModeNames[static_cast<std::size_t>(mode)]);
                for (std::size_t id = 0; id < hand.start.size(); ++id) {
                    if (id != kHouseScriptIdUnused && hand.start[id] == mode) {
                        writer.addInt({}, static_cast<std::int64_t>(id));
                    }
                }
                writer.endArray();
            }
            writer.beginArray("rules");
            for (const UnlockRule& rule : hand.rules) {
                writer.beginObject();
                writer.addInt("when", rule.when);
                writer.addInt("type", rule.type);
                writer.addString("mode", kModeNames[static_cast<std::size_t>(rule.mode)]);
                writer.endObject();
            }
            writer.endArray();
            writer.endObject();
        }
        writer.endArray();
        writer.endObject();
        return writer.finish();
    }

}
