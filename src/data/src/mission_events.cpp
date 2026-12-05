#include <kr/data/json.hpp>
#include <kr/data/json_fields.hpp>
#include <kr/data/mission_events.hpp>

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace kr::data {

    namespace {

        namespace jf = json_fields;

        constexpr std::array<std::string_view, 3> kOpNames{"==", ">=", "<="};

        bool readCondition(const JsonValue& value, TimeCondition& when, JsonError& error) {
            if (!jf::expectObject(value, "'when'", error) || !jf::checkKeys(value, {"time"}, error)) {
                return false;
            }
            JsonValue time;
            if (!jf::requireMember(value, "time", time, error) || !jf::expectObject(time, "'time'", error) ||
                !jf::checkKeys(time, {"op", "ticks"}, error)) {
                return false;
            }
            return jf::readNameMember(time, "op", kOpNames, when.op, error) &&
                   jf::readIntegerMember(time, "ticks", when.ticks, error);
        }

        // As the scenario orders' facing names.
        constexpr std::array<std::string_view, 8> kFacingNames{"N", "NE", "E", "SE", "S", "SW", "W", "NW"};

        // `[x, y]`.
        bool readTileMember(const JsonValue& object, std::string_view key, EventTile& tile,
                            JsonError& error) {
            JsonValue member;
            std::vector<JsonValue> items;
            const std::string what = jf::inQuotes(key);
            if (!jf::requireMember(object, key, member, error) ||
                !jf::readArray(member, what, items, error)) {
                return false;
            }
            if (items.size() != 2) {
                error = member.error(what + " must be [x, y]");
                return false;
            }
            return jf::readInteger(items[0], what, tile.x, error) &&
                   jf::readInteger(items[1], what, tile.y, error);
        }

        void writeTile(JsonWriter& writer, std::string_view key, EventTile tile) {
            writer.beginArray(key);
            writer.addInt({}, tile.x);
            writer.addInt({}, tile.y);
            writer.endArray();
        }

        bool readWalk(const JsonValue& body, EventAction& action, JsonError& error) {
            WalkAction walk;
            if (!jf::expectObject(body, "'walk'", error) ||
                !jf::checkKeys(body, {"group", "to", "facing"}, error) ||
                !readTileMember(body, "group", walk.group, error) ||
                !readTileMember(body, "to", walk.to, error)) {
                return false;
            }
            if (body.find("facing").valid()) {
                UnitDirection facing = UnitDirection::N;
                if (!jf::readNameMember(body, "facing", kFacingNames, facing, error)) {
                    return false;
                }
                walk.facing = facing;
            }
            action = walk;
            return true;
        }

        bool readAttackHouse(const JsonValue& body, EventAction& action, JsonError& error) {
            AttackHouseAction attack;
            if (!jf::expectObject(body, "'attackHouse'", error) ||
                !jf::checkKeys(body, {"group", "house"}, error) ||
                !readTileMember(body, "group", attack.group, error) ||
                !readTileMember(body, "house", attack.house, error)) {
                return false;
            }
            action = attack;
            return true;
        }

        bool readAction(const JsonValue& value, EventAction& action, JsonError& error) {
            if (!jf::expectObject(value, "an action", error) ||
                !jf::checkKeys(value, {"message", "walk", "attackHouse"}, error)) {
                return false;
            }
            if (value.size() != 1) {
                error = value.error("an action must hold exactly one of 'message', 'walk', 'attackHouse'");
                return false;
            }
            if (const JsonValue walk = value.find("walk"); walk.valid()) {
                return readWalk(walk, action, error);
            }
            if (const JsonValue attack = value.find("attackHouse"); attack.valid()) {
                return readAttackHouse(attack, action, error);
            }
            JsonValue body;
            MessageAction message;
            if (!jf::requireMember(value, "message", body, error) ||
                !jf::expectObject(body, "'message'", error) ||
                !jf::checkKeys(body, {"hand", "text"}, error) ||
                !jf::readIntegerMember(body, "hand", message.hand, error, std::uint8_t{0},
                                       std::uint8_t{15}) ||
                !jf::readIntegerMember(body, "text", message.text, error)) {
                return false;
            }
            action = message;
            return true;
        }

        bool readEvent(const JsonValue& value, MissionEvent& event, JsonError& error) {
            JsonValue when;
            JsonValue actions;
            std::vector<JsonValue> items;
            if (!jf::expectObject(value, "an event", error) || !jf::checkKeys(value, {"when", "do"}, error) ||
                !jf::requireMember(value, "when", when, error) || !readCondition(when, event.when, error) ||
                !jf::requireMember(value, "do", actions, error) ||
                !jf::readArray(actions, "'do'", items, error)) {
                return false;
            }
            if (items.empty() || items.size() > kMaxEventActions) {
                error = actions.error("'do' must hold 1.." + std::to_string(kMaxEventActions) + " actions");
                return false;
            }
            for (const JsonValue& item : items) {
                EventAction action;
                if (!readAction(item, action, error)) {
                    return false;
                }
                event.actions.push_back(action);
            }
            return true;
        }

        bool readEventItems(const JsonValue& list, const std::vector<JsonValue>& items,
                            std::vector<MissionEvent>& out, JsonError& error) {
            if (items.size() > kMaxMissionEvents) {
                error =
                    list.error("'events' holds more than " + std::to_string(kMaxMissionEvents) + " events");
                return false;
            }
            for (const JsonValue& item : items) {
                MissionEvent event;
                if (!readEvent(item, event, error)) {
                    return false;
                }
                out.push_back(std::move(event));
            }
            return true;
        }

        MissionEventsResult build(const JsonParseResult& parsed) {
            if (!parsed.ok()) {
                return {.events = std::nullopt, .error = parsed.error.toString()};
            }
            const JsonValue root = parsed.document.root();
            JsonError error;
            int version = 0;
            JsonValue eventList;
            std::vector<JsonValue> items;
            MissionEvents result;
            if (jf::expectObject(root, "the events file", error) &&
                jf::checkKeys(root, {"version", "events"}, error) &&
                jf::readIntegerMember(root, "version", version, error) &&
                jf::requireMember(root, "events", eventList, error) &&
                jf::readArray(eventList, "'events'", items, error)) {
                if (version != kMissionEventsVersion) {
                    error = root.find("version").error("unsupported events file version " +
                                                       std::to_string(version));
                } else {
                    readEventItems(eventList, items, result.events, error);
                }
            }
            if (!error.empty()) {
                error.file = parsed.error.file;
                return {.events = std::nullopt, .error = error.toString()};
            }
            return {.events = std::move(result), .error = {}};
        }

    }

    bool readMissionEventList(const JsonValue& list, std::vector<MissionEvent>& out, JsonError& error) {
        std::vector<JsonValue> items;
        return jf::readArray(list, "'events'", items, error) && readEventItems(list, items, out, error);
    }

    MissionEventsResult parseMissionEvents(std::string_view text) {
        return build(parseJson(text));
    }

    MissionEventsResult readMissionEvents(const std::filesystem::path& path) {
        return build(readJsonFile(path));
    }

    std::string writeMissionEvents(const MissionEvents& events) {
        JsonWriter writer;
        writer.beginObject();
        writer.addInt("version", kMissionEventsVersion);
        writer.beginArray("events");
        for (const MissionEvent& event : events.events) {
            writer.beginObject();
            writer.beginObject("when");
            writer.beginObject("time");
            writer.addString("op", kOpNames[static_cast<std::size_t>(event.when.op)]);
            writer.addInt("ticks", event.when.ticks);
            writer.endObject();
            writer.endObject();
            writer.beginArray("do");
            for (const EventAction& action : event.actions) {
                writer.beginObject();
                if (const auto* walk = std::get_if<WalkAction>(&action)) {
                    writer.beginObject("walk");
                    writeTile(writer, "group", walk->group);
                    writeTile(writer, "to", walk->to);
                    if (walk->facing) {
                        writer.addString("facing", kFacingNames[static_cast<std::size_t>(*walk->facing)]);
                    }
                } else if (const auto* attack = std::get_if<AttackHouseAction>(&action)) {
                    writer.beginObject("attackHouse");
                    writeTile(writer, "group", attack->group);
                    writeTile(writer, "house", attack->house);
                } else {
                    const MessageAction& message = std::get<MessageAction>(action);
                    writer.beginObject("message");
                    writer.addInt("hand", message.hand);
                    writer.addInt("text", message.text);
                }
                writer.endObject();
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
