#include <kr/data/json.hpp>
#include <kr/data/json_fields.hpp>
#include <kr/data/mission_events.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace kr::data {

    namespace {

        namespace jf = json_fields;

        constexpr std::array<std::string_view, 3> kOpNames{"==", ">=", "<="};
        // Indexed by `won`.
        constexpr std::array<std::string_view, 2> kOutcomeNames{"lost", "won"};
        // The member names of EventConditionKind, in its order.
        constexpr std::array<std::string_view, 5> kConditionNames{"count", "outcome", "time", "all", "any"};

        bool readHand(const JsonValue& body, std::uint8_t& hand, JsonError& error) {
            return jf::readIntegerMember(body, "hand", hand, error, std::uint8_t{0}, std::uint8_t{15});
        }

        bool readLeaf(const JsonValue& body, EventCondition& node, JsonError& error) {
            using Kind = EventConditionKind;
            const std::string what =
                "'" + std::string(kConditionNames[static_cast<std::size_t>(node.kind)]) + "'";
            if (!jf::expectObject(body, what, error)) {
                return false;
            }
            switch (node.kind) {
            case Kind::Time:
                return jf::checkKeys(body, {"op", "ticks"}, error) &&
                       jf::readNameMember(body, "op", kOpNames, node.op, error) &&
                       jf::readIntegerMember(body, "ticks", node.value, error);
            case Kind::Outcome:
                return jf::checkKeys(body, {"hand", "is"}, error) && readHand(body, node.hand, error) &&
                       jf::readNameMember(body, "is", kOutcomeNames, node.won, error);
            default:
                break;
            }
            if (!jf::checkKeys(body, {"hand", "houses", "units", "op", "n"}, error) ||
                !readHand(body, node.hand, error) || !jf::readKeyList(body, "houses", node.houses, error) ||
                !jf::readKeyList(body, "units", node.units, error) ||
                !jf::readNameMember(body, "op", kOpNames, node.op, error) ||
                !jf::readIntegerMember(body, "n", node.value, error)) {
                return false;
            }
            if (node.houses.empty() && node.units.empty()) {
                error = body.error("'count' names no house and no unit");
                return false;
            }
            return true;
        }

        // One node and its subtree appended to `nodes` in pre-order. The node cap also bounds the recursion.
        bool readNode(const JsonValue& value, std::vector<EventCondition>& nodes, JsonError& error) {
            if (!jf::expectObject(value, "a condition", error) ||
                !jf::checkKeys(value, {"time", "count", "outcome", "all", "any"}, error)) {
                return false;
            }
            if (value.size() != 1) {
                error = value.error(
                    "a condition must hold exactly one of 'time', 'count', 'outcome', 'all', 'any'");
                return false;
            }
            if (nodes.size() >= kMaxEventConditionNodes) {
                error = value.error("a 'when' holds more than " + std::to_string(kMaxEventConditionNodes) +
                                    " conditions");
                return false;
            }
            const std::size_t index = nodes.size();
            nodes.emplace_back();
            for (std::size_t kind = 0; kind < kConditionNames.size(); ++kind) {
                const JsonValue body = value.find(kConditionNames[kind]);
                if (!body.valid()) {
                    continue;
                }
                nodes[index].kind = static_cast<EventConditionKind>(kind);
                if (nodes[index].kind != EventConditionKind::All &&
                    nodes[index].kind != EventConditionKind::Any) {
                    return readLeaf(body, nodes[index], error);
                }
                std::vector<JsonValue> children;
                if (!jf::readArray(body, jf::inQuotes(kConditionNames[kind]), children, error)) {
                    return false;
                }
                if (children.empty()) {
                    error = body.error(jf::inQuotes(kConditionNames[kind]) + " must not be empty");
                    return false;
                }
                for (const JsonValue& child : children) {
                    if (!readNode(child, nodes, error)) {
                        return false;
                    }
                }
                nodes[index].size = static_cast<std::uint16_t>(nodes.size() - index);
            }
            return true;
        }

        void writeKeys(JsonWriter& writer, std::string_view member, const std::vector<std::string>& keys) {
            if (keys.empty()) {
                return;
            }
            writer.beginArray(member);
            for (const std::string& key : keys) {
                writer.addString({}, key);
            }
            writer.endArray();
        }

        // The node at `index` and its subtree as one object under `key` (none inside an array).
        void writeNode(JsonWriter& writer, const std::vector<EventCondition>& nodes, std::size_t& index,
                       std::string_view key = {}) {
            using Kind = EventConditionKind;
            const EventCondition& node = nodes[index++];
            writer.beginObject(key);
            switch (node.kind) {
            case Kind::Time:
                writer.beginObject("time");
                writer.addString("op", kOpNames[static_cast<std::size_t>(node.op)]);
                writer.addInt("ticks", node.value);
                break;
            case Kind::Outcome:
                writer.beginObject("outcome");
                writer.addInt("hand", node.hand);
                writer.addString("is", kOutcomeNames[node.won ? 1 : 0]);
                break;
            case Kind::Count:
                writer.beginObject("count");
                writer.addInt("hand", node.hand);
                writeKeys(writer, "houses", node.houses);
                writeKeys(writer, "units", node.units);
                writer.addString("op", kOpNames[static_cast<std::size_t>(node.op)]);
                writer.addInt("n", node.value);
                break;
            default: {
                writer.beginArray(kConditionNames[static_cast<std::size_t>(node.kind)]);
                const std::size_t end = index - 1 + node.size;
                while (index < end) {
                    writeNode(writer, nodes, index);
                }
                writer.endArray();
                writer.endObject();
                return;
            }
            }
            writer.endObject();
            writer.endObject();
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

        // The only "target" an attackUnit takes.
        constexpr std::array<std::string_view, 1> kTargetNames{"attacker"};

        bool readHalt(const JsonValue& body, EventAction& action, JsonError& error) {
            HaltAction halt;
            if (!jf::expectObject(body, "'halt'", error) || !jf::checkKeys(body, {"group"}, error) ||
                !readTileMember(body, "group", halt.group, error)) {
                return false;
            }
            action = halt;
            return true;
        }

        bool readAttackUnit(const JsonValue& body, EventAction& action, JsonError& error) {
            AttackUnitAction attack;
            std::uint8_t target = 0;
            if (!jf::expectObject(body, "'attackUnit'", error) ||
                !jf::checkKeys(body, {"group", "target"}, error) ||
                !readTileMember(body, "group", attack.group, error) ||
                !jf::readNameMember(body, "target", kTargetNames, target, error)) {
                return false;
            }
            action = attack;
            return true;
        }

        bool readAction(const JsonValue& value, EventAction& action, JsonError& error) {
            if (!jf::expectObject(value, "an action", error) ||
                !jf::checkKeys(value, {"message", "walk", "attackHouse", "halt", "attackUnit"}, error)) {
                return false;
            }
            if (value.size() != 1) {
                error = value.error("an action must hold exactly one of 'message', 'walk', 'attackHouse', "
                                    "'halt', 'attackUnit'");
                return false;
            }
            if (const JsonValue walk = value.find("walk"); walk.valid()) {
                return readWalk(walk, action, error);
            }
            if (const JsonValue attack = value.find("attackHouse"); attack.valid()) {
                return readAttackHouse(attack, action, error);
            }
            if (const JsonValue halt = value.find("halt"); halt.valid()) {
                return readHalt(halt, action, error);
            }
            if (const JsonValue attack = value.find("attackUnit"); attack.valid()) {
                return readAttackUnit(attack, action, error);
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

        bool readOn(const JsonValue& on, std::optional<EventAttacked>& out, JsonError& error) {
            JsonValue body;
            EventAttacked attacked;
            if (!jf::expectObject(on, "'on'", error) || !jf::checkKeys(on, {"attacked"}, error) ||
                !jf::requireMember(on, "attacked", body, error) ||
                !jf::expectObject(body, "'attacked'", error) || !jf::checkKeys(body, {"hand", "by"}, error) ||
                !readHand(body, attacked.hand, error) ||
                !jf::readIntegerMember(body, "by", attacked.by, error, std::uint8_t{0}, std::uint8_t{15})) {
                return false;
            }
            if (attacked.hand == attacked.by) {
                error = body.error("'attacked' needs two different hands");
                return false;
            }
            out = attacked;
            return true;
        }

        bool readEvent(const JsonValue& value, MissionEvent& event, JsonError& error) {
            JsonValue actions;
            std::vector<JsonValue> items;
            if (!jf::expectObject(value, "an event", error) ||
                !jf::checkKeys(value, {"when", "on", "do"}, error)) {
                return false;
            }
            if (const JsonValue when = value.find("when");
                when.valid() && !readNode(when, event.when, error)) {
                return false;
            }
            if (const JsonValue on = value.find("on"); on.valid() && !readOn(on, event.on, error)) {
                return false;
            }
            if (!jf::requireMember(value, "do", actions, error) ||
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
                if (std::holds_alternative<AttackUnitAction>(action) && !event.on) {
                    error = item.error("'attackUnit' needs an 'on' that binds the attacker");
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

        bool readRandomCondition(const JsonValue& body, StartAction& action, JsonError& error) {
            RandomConditionAction random;
            JsonValue handList;
            std::vector<JsonValue> items;
            if (!jf::expectObject(body, "'randomCondition'", error) ||
                !jf::checkKeys(body, {"hands", "minPercent", "maxPercent"}, error) ||
                !jf::requireMember(body, "hands", handList, error) ||
                !jf::readArray(handList, "'hands'", items, error) ||
                !jf::readIntegerMember(body, "minPercent", random.minPercent, error, std::uint8_t{0},
                                       std::uint8_t{100}) ||
                !jf::readIntegerMember(body, "maxPercent", random.maxPercent, error, std::uint8_t{0},
                                       std::uint8_t{100})) {
                return false;
            }
            if (items.empty()) {
                error = handList.error("'hands' must not be empty");
                return false;
            }
            for (const JsonValue& item : items) {
                std::uint8_t hand = 0;
                if (!jf::readInteger(item, "'hands'", hand, error, std::uint8_t{0}, std::uint8_t{15})) {
                    return false;
                }
                if (std::ranges::find(random.hands, hand) != random.hands.end()) {
                    error = item.error("'hands' names hand " + std::to_string(hand) + " twice");
                    return false;
                }
                random.hands.push_back(hand);
            }
            if (random.minPercent > random.maxPercent) {
                error = body.error("'minPercent' is above 'maxPercent'");
                return false;
            }
            action = std::move(random);
            return true;
        }

        bool readStartAction(const JsonValue& value, StartAction& action, JsonError& error) {
            JsonValue body;
            return jf::expectObject(value, "a start action", error) &&
                   jf::checkKeys(value, {"randomCondition"}, error) &&
                   jf::requireMember(value, "randomCondition", body, error) &&
                   readRandomCondition(body, action, error);
        }

        bool readStartItems(const JsonValue& list, const std::vector<JsonValue>& items,
                            std::vector<StartAction>& out, JsonError& error) {
            if (items.size() > kMaxStartActions) {
                error = list.error("'start' holds more than " + std::to_string(kMaxStartActions) + " actions");
                return false;
            }
            for (const JsonValue& item : items) {
                StartAction action;
                if (!readStartAction(item, action, error)) {
                    return false;
                }
                out.push_back(std::move(action));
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
                jf::checkKeys(root, {"version", "start", "events"}, error) &&
                jf::readIntegerMember(root, "version", version, error) &&
                jf::requireMember(root, "events", eventList, error) &&
                jf::readArray(eventList, "'events'", items, error)) {
                if (version != kMissionEventsVersion) {
                    error = root.find("version").error("unsupported events file version " +
                                                       std::to_string(version));
                } else if (readEventItems(eventList, items, result.events, error)) {
                    if (const JsonValue start = root.find("start"); start.valid()) {
                        readMissionStartList(start, result.start, error);
                    }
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

    bool readMissionStartList(const JsonValue& list, std::vector<StartAction>& out, JsonError& error) {
        std::vector<JsonValue> items;
        return jf::readArray(list, "'start'", items, error) && readStartItems(list, items, out, error);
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
        if (!events.start.empty()) {
            writer.beginArray("start");
            for (const StartAction& start : events.start) {
                const RandomConditionAction& random = std::get<RandomConditionAction>(start);
                writer.beginObject();
                writer.beginObject("randomCondition");
                writer.beginArray("hands");
                for (const std::uint8_t hand : random.hands) {
                    writer.addInt({}, hand);
                }
                writer.endArray();
                writer.addInt("minPercent", random.minPercent);
                writer.addInt("maxPercent", random.maxPercent);
                writer.endObject();
                writer.endObject();
            }
            writer.endArray();
        }
        writer.beginArray("events");
        for (const MissionEvent& event : events.events) {
            writer.beginObject();
            if (!event.when.empty()) {
                std::size_t next = 0;
                writeNode(writer, event.when, next, "when");
            }
            if (event.on) {
                writer.beginObject("on");
                writer.beginObject("attacked");
                writer.addInt("hand", event.on->hand);
                writer.addInt("by", event.on->by);
                writer.endObject();
                writer.endObject();
            }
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
                } else if (const auto* halt = std::get_if<HaltAction>(&action)) {
                    writer.beginObject("halt");
                    writeTile(writer, "group", halt->group);
                } else if (const auto* attackUnit = std::get_if<AttackUnitAction>(&action)) {
                    writer.beginObject("attackUnit");
                    writeTile(writer, "group", attackUnit->group);
                    writer.addString("target", kTargetNames[0]);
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
