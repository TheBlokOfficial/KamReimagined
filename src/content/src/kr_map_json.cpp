#include "kr_map_json.hpp"

#include <kr/data/goal_sets.hpp>
#include <kr/data/house_dat.hpp>
#include <kr/data/house_footprint.hpp>
#include <kr/sim/direction.hpp>
#include <kr/sim/group.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <tuple>
#include <utility>

namespace kr::content::detail {

    namespace {

        using data::JsonLayout;
        using data::JsonValue;
        using data::JsonWriter;

        // Limits of the lists a file may hold.
        constexpr std::size_t kMaxHouses = 10'000;
        constexpr std::size_t kMaxUnits = 50'000; // group members included
        constexpr std::size_t kMaxRules = 10'000; // alliances, locks, unlock rules, goals, clear-ups
        constexpr std::size_t kMaxAiEntries = 1'000;
        constexpr std::int32_t kMaxUnitsPerRow = 255;
        // Twice the largest map edge: a larger disc explores nothing more.
        constexpr std::int32_t kMaxClearUpRadius = 2 * sim::Terrain::kMaxEdge;
        constexpr std::int64_t kMaxU16 = std::numeric_limits<std::uint16_t>::max();
        constexpr std::int64_t kMinI32 = std::numeric_limits<std::int32_t>::min();
        constexpr std::int64_t kMaxI32 = std::numeric_limits<std::int32_t>::max();

        constexpr std::string_view kNature = "nature";

        // Names in the order of the enums they stand for.
        constexpr std::array<std::string_view, 8> kDirections{"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
        constexpr std::array<std::string_view, 2> kFieldKinds{"corn", "wine"};
        constexpr std::array<std::string_view, 3> kDeliveryModes{"delivery", "closed", "takeOut"};
        constexpr std::array<std::string_view, 2> kAlliances{"ally", "enemy"};
        constexpr std::array<std::string_view, 3> kLockModes{"default", "blocked", "granted"};
        constexpr std::array<std::string_view, 2> kGoalKinds{"victory", "survive"};
        constexpr std::array<std::string_view, data::kUnitGroupTypeCount> kGroupTypes{"melee", "antiHorse",
                                                                                      "ranged", "mounted"};
        constexpr std::array<std::string_view, data::kAiAttackTypeCount> kAttackTypes{"once", "repeating"};
        constexpr std::array<std::string_view, data::kAiAttackTargetCount> kAttackTargets{
            "closestUnit", "closestHouseFromGroup", "closestHouseFromStart", "position"};
        constexpr std::array<std::string_view, data::kAiArmyTypeCount> kArmyTypes{
            "ironThenLeather", "leather", "iron", "ironAndLeather"};

        constexpr std::array<std::string_view, 15> kSections{
            "texts",      "flags",       "locations", "defaultHuman", "alliances",
            "houses",     "units",       "fields",    "houseLocks",   "unitLocks",
            "tradeLocks", "unlockRules", "goals",     "clearUps",     "ai"};

        std::string at(std::string_view list, std::size_t index) {
            return std::string(list) + "/" + std::to_string(index);
        }

        std::string member(const std::string& where, std::string_view key) {
            return where.empty() ? std::string(key) : where + "/" + std::string(key);
        }

        // ------------------------------------------------------------------------------------ writing

        template <std::size_t N, class Enum>
        void addName(JsonWriter& writer, std::string_view key, const std::array<std::string_view, N>& names,
                     Enum value) {
            writer.addString(key, names[static_cast<std::size_t>(value)]);
        }

        void addInts(JsonWriter& writer, std::string_view key, std::initializer_list<std::int64_t> values) {
            writer.beginArray(key, JsonLayout::Compact);
            for (const std::int64_t value : values) {
                writer.addInt({}, value);
            }
            writer.endArray();
        }

        void addTile(JsonWriter& writer, std::string_view key, sim::TilePos tile) {
            addInts(writer, key, {tile.x, tile.y});
        }

        std::string colorText(data::Rgb8 color) {
            std::array<char, 8> text{};
            std::snprintf(text.data(), text.size(), "#%02x%02x%02x", unsigned{color.r}, unsigned{color.g},
                          unsigned{color.b});
            return std::string(text.data());
        }

        data::Rgb8 defaultColor(std::span<const data::Rgb8> colors, std::size_t player) {
            return player < colors.size() ? colors[player] : data::Rgb8{};
        }

        void addWares(JsonWriter& writer, std::string_view key,
                      const std::array<std::uint16_t, sim::kWareCount>& wares, const KrMapRules& rules) {
            if (std::ranges::all_of(wares, [](std::uint16_t count) { return count == 0; })) {
                return;
            }
            writer.beginObject(key);
            for (std::size_t ware = 0; ware < wares.size(); ++ware) {
                if (wares[ware] != 0) {
                    writer.addInt(rules.wares.types[ware].key, wares[ware]);
                }
            }
            writer.endObject();
        }

        void writeTexts(JsonWriter& writer, const MapDocument& document) {
            const MapMeta& meta = document.meta;
            writer.beginObject("texts");
            writer.addString("title", meta.title);
            writer.addString("description", meta.description);
            writer.addString("author", meta.author);
            writer.endObject();
            writer.beginObject("flags");
            writer.addBool("playableAsSp", meta.playableAsSp);
            writer.addBool("special", meta.special);
            writer.addBool("coop", meta.coop);
            writer.addBool("blockTeams", meta.blockTeams);
            writer.addBool("blockColors", meta.blockColors);
            writer.addBool("blockFullMapPreview", meta.blockFullMapPreview);
            writer.addBool("fight", document.map.fightMode);
            if (meta.fog) {
                writer.addBool("dynamicFog", meta.fog->dynamic);
                writer.addBool("lockFog", meta.fog->locked);
            }
            writer.endObject();
        }

        void writeLocations(JsonWriter& writer, const MapDocument& document) {
            writer.beginArray("locations");
            for (std::size_t i = 0; i < document.meta.locations.size(); ++i) {
                const MapLocationSetup& location = document.meta.locations[i];
                writer.beginObject({}, JsonLayout::Compact);
                writer.addBool("human", location.human);
                writer.addBool("classicAi", location.classicAi);
                writer.addBool("advancedAi", location.advancedAi);
                writer.addString("color", colorText(document.map.playerColors[i]));
                if (document.map.centerScreens[i]) {
                    addTile(writer, "camera", *document.map.centerScreens[i]);
                }
                writer.endObject();
            }
            writer.endArray();
            writer.addInt("defaultHuman", document.meta.defaultHuman);
        }

        void writeHouses(JsonWriter& writer, const OriginalMap& map, const KrMapRules& rules) {
            writer.beginArray("houses");
            for (const MissionHouse& house : map.houses) {
                writer.beginObject({}, JsonLayout::Compact);
                writer.addString("type", rules.houses.types[house.type].key);
                writer.addInt("owner", house.owner);
                addInts(writer, "tile", {house.x, house.y});
                addWares(writer, "stock", house.stock, rules);
                addWares(writer, "input", house.input, rules);
                addWares(writer, "output", house.output, rules);
                if (house.recruits != 0) {
                    writer.addInt("recruits", house.recruits);
                }
                if (house.repair) {
                    writer.addBool("repair", true);
                }
                if (house.damage != 0) {
                    writer.addInt("damage", house.damage);
                }
                if (house.deliveryMode != sim::DeliveryMode::Delivery) {
                    addName(writer, "delivery", kDeliveryModes, house.deliveryMode);
                }
                if (house.closedForWorker) {
                    writer.addBool("closed", true);
                }
                if (house.rallyPoint) {
                    addTile(writer, "flag", *house.rallyPoint);
                }
                writer.endObject();
            }
            writer.endArray();
        }

        void writeUnit(JsonWriter& writer, const MissionUnit& unit, const KrMapRules& rules) {
            writer.beginObject({}, JsonLayout::Compact);
            writer.addString("type", rules.units.types[static_cast<std::size_t>(unit.type)].key);
            if (unit.owner == sim::kNatureOwner) {
                writer.addString("owner", kNature);
            } else {
                writer.addInt("owner", unit.owner);
            }
            addTile(writer, "tile", unit.tile);
            addName(writer, "dir", kDirections, unit.direction);
            writer.addInt("condition", unit.condition);
            if (unit.fishCount != 0) {
                writer.addInt("fish", unit.fishCount);
            }
            writer.endObject();
        }

        void writeGroup(JsonWriter& writer, const MissionGroup& group, const MissionGroupOrder* order,
                        const KrMapRules& rules) {
            const sim::World::MemberPlacement& first = group.members.front();
            writer.beginObject({}, JsonLayout::Compact);
            writer.addString("group", rules.units.types[static_cast<std::size_t>(first.type)].key);
            writer.addInt("owner", group.owner);
            addName(writer, "dir", kDirections, group.direction);
            writer.addInt("perRow", group.unitsPerRow);
            writer.addInt("condition", first.condition);
            writer.beginArray("members");
            for (const sim::World::MemberPlacement& placement : group.members) {
                addTile(writer, {}, placement.tile);
            }
            writer.endArray();
            if (order != nullptr) {
                addTile(writer, "walkTo", order->tile);
                if (order->direction) {
                    addName(writer, "walkDir", kDirections, *order->direction);
                }
            }
            writer.endObject();
        }

        // Units and groups as one list, in the order populateWorld() creates them.
        void writeUnits(JsonWriter& writer, const OriginalMap& map, const KrMapRules& rules) {
            writer.beginArray("units");
            std::size_t unit = 0;
            std::size_t group = 0;
            std::size_t order = 0; // the orders are sorted by group
            while (unit < map.units.size() || group < map.groups.size()) {
                if (group == map.groups.size() ||
                    (unit < map.units.size() && map.units[unit].command < map.groups[group].command)) {
                    writeUnit(writer, map.units[unit++], rules);
                    continue;
                }
                const bool ordered = order < map.groupOrders.size() && map.groupOrders[order].group == group;
                writeGroup(writer, map.groups[group], ordered ? &map.groupOrders[order++] : nullptr, rules);
                ++group;
            }
            writer.endArray();
        }

        void writeFields(JsonWriter& writer, const OriginalMap& map) {
            std::vector<MissionField> fields = map.fields;
            std::ranges::sort(
                fields, {}, [](const MissionField& field) { return std::pair(field.tile.y, field.tile.x); });
            writer.beginArray("fields");
            for (const MissionField& field : fields) {
                writer.beginObject({}, JsonLayout::Compact);
                addTile(writer, "tile", field.tile);
                addName(writer, "kind", kFieldKinds, field.kind);
                writer.addInt("stage", field.stage);
                writer.endObject();
            }
            writer.endArray();
        }

        void writeRules(JsonWriter& writer, const OriginalMap& map, const KrMapRules& rules) {
            writer.beginArray("alliances");
            for (const MissionAlliance& alliance : map.alliances) {
                writer.beginObject({}, JsonLayout::Compact);
                writer.addInt("player", alliance.hand);
                writer.addInt("other", alliance.other);
                addName(writer, "relation", kAlliances, alliance.alliance);
                writer.endObject();
            }
            writer.endArray();
            writer.beginArray("houseLocks");
            for (const MissionHouseLock& lock : map.houseLocks) {
                writer.beginObject({}, JsonLayout::Compact);
                writer.addInt("player", lock.hand);
                if (lock.all) {
                    writer.addBool("releaseAll", true);
                } else {
                    writer.addString("type", rules.houses.types[lock.type].key);
                    addName(writer, "mode", kLockModes, lock.mode);
                }
                writer.endObject();
            }
            writer.endArray();
            writer.beginArray("unitLocks");
            for (const MissionUnitLock& lock : map.unitLocks) {
                writer.beginObject({}, JsonLayout::Compact);
                writer.addInt("player", lock.hand);
                writer.addString("type", rules.units.types[lock.type].key);
                if (lock.townHall) {
                    writer.addBool("townHall", true);
                }
                writer.endObject();
            }
            writer.endArray();
            writer.beginArray("tradeLocks");
            for (const MissionTradeLock& lock : map.tradeLocks) {
                writer.beginObject({}, JsonLayout::Compact);
                writer.addInt("player", lock.hand);
                writer.addString("ware", rules.wares.types[lock.ware].key);
                writer.endObject();
            }
            writer.endArray();
            writer.beginArray("unlockRules");
            for (const MissionUnlockRule& rule : map.unlockRules) {
                writer.beginObject({}, JsonLayout::Compact);
                writer.addInt("player", rule.hand);
                writer.addString("when", rules.houses.types[rule.when].key);
                writer.addString("type", rules.houses.types[rule.type].key);
                addName(writer, "mode", kLockModes, rule.mode);
                writer.endObject();
            }
            writer.endArray();
            writer.beginArray("goals");
            for (const MissionGoal& goal : map.goals) {
                writer.beginObject({}, JsonLayout::Compact);
                writer.addInt("player", goal.hand);
                addName(writer, "kind", kGoalKinds, goal.kind);
                writer.addInt("condition", goal.condition);
                writer.addInt("target", goal.target);
                writer.endObject();
            }
            writer.endArray();
            writer.beginArray("clearUps");
            for (const MissionClearUp& clearUp : map.clearUps) {
                writer.beginObject({}, JsonLayout::Compact);
                writer.addInt("player", clearUp.hand);
                if (clearUp.all) {
                    writer.addBool("all", true);
                } else {
                    addTile(writer, "at", clearUp.at);
                    writer.addInt("radius", clearUp.radius);
                }
                writer.endObject();
            }
            writer.endArray();
        }

        void writeAi(JsonWriter& writer, const OriginalMap& map) {
            writer.beginArray("ai");
            for (std::size_t player = 0; player < map.aiSetups.size(); ++player) {
                if (!map.aiSetups[player]) {
                    continue;
                }
                const data::AiSetup& setup = *map.aiSetups[player];
                writer.beginObject();
                writer.addInt("player", static_cast<std::int64_t>(player));
                addInts(writer, "start", {setup.startX, setup.startY});
                writer.beginArray("troops", JsonLayout::Compact); // [size, perRow] by group type
                for (const data::AiTroopParams& troop : setup.troops) {
                    addInts(writer, {}, {troop.groupSize, troop.unitsPerRow});
                }
                writer.endArray();
                writer.beginArray("defence");
                for (const data::AiDefencePosition& place : setup.defence) {
                    writer.beginObject({}, JsonLayout::Compact);
                    addInts(writer, "tile", {place.x, place.y});
                    addName(writer, "dir", kDirections, place.direction);
                    addName(writer, "groupType", kGroupTypes, place.groupType);
                    writer.addInt("radius", place.radius);
                    writer.addBool("backLine", place.backLine);
                    writer.endObject();
                }
                writer.endArray();
                writer.beginArray("attacks");
                for (const data::AiAttack& attack : setup.attacks) {
                    writer.beginObject({}, JsonLayout::Compact);
                    addName(writer, "type", kAttackTypes, attack.type);
                    writer.addInt("counter", attack.counter);
                    writer.addInt("total", attack.total);
                    addInts(writer, "groups",
                            {attack.groupAmounts[0], attack.groupAmounts[1], attack.groupAmounts[2],
                             attack.groupAmounts[3]});
                    writer.addBool("takeAll", attack.takeAll);
                    addName(writer, "target", kAttackTargets, attack.target);
                    addInts(writer, "at", {attack.x, attack.y});
                    writer.endObject();
                }
                writer.endArray();
                addName(writer, "armyType", kArmyTypes, setup.armyType);
                writer.addInt("equipRateIron", setup.equipRateIron);
                writer.addInt("equipRateLeather", setup.equipRateLeather);
                writer.addInt("maxSoldiers", setup.maxSoldiers);
                writer.addBool("noBuild", setup.noBuild);
                writer.endObject();
            }
            writer.endArray();
        }

        // ------------------------------------------------------------------------------------ reading

        // Keeps the first problem. Every accessor then still returns a value inside its range (zero, the
        // first name, an empty list), so a caller may go on to the end of its entry before it looks.
        class Reader {
        public:
            [[nodiscard]] bool ok() const noexcept { return !m_issue.has_value(); }
            [[nodiscard]] std::optional<MapIssue> take() { return std::move(m_issue); }

            void fail(MapError error, std::string where, std::string message) {
                if (!m_issue) {
                    m_issue = MapIssue{error, std::move(where), std::move(message)};
                }
            }

            void bad(std::string where, std::string message) {
                fail(MapError::BadValue, std::move(where), std::move(message));
            }

            // Whether `value` is an object with no other keys than `keys`.
            bool object(const JsonValue& value, const std::string& where,
                        std::initializer_list<std::string_view> keys) {
                if (!value.isObject()) {
                    bad(where, "expected an object");
                    return false;
                }
                for (const data::JsonMember& entry : value.members()) {
                    if (std::ranges::find(keys, entry.key) == keys.end()) {
                        fail(MapError::UnknownKey, member(where, entry.key), "unknown key");
                        return false;
                    }
                }
                return true;
            }

            // At most `limit` elements; the length is checked before anything is made of them.
            std::vector<JsonValue> list(const JsonValue& value, const std::string& where, std::size_t limit) {
                if (!value.isArray()) {
                    bad(where, "expected an array");
                    return {};
                }
                if (value.size() > limit) {
                    bad(where, "too many entries");
                    return {};
                }
                return value.elements();
            }

            std::int64_t number(const JsonValue& value, const std::string& where, std::int64_t min,
                                std::int64_t max) {
                const auto result = value.asInt64();
                if (!result || *result < min || *result > max) {
                    bad(where,
                        "expected a whole number of " + std::to_string(min) + " to " + std::to_string(max));
                    return std::clamp<std::int64_t>(0, min, max);
                }
                return *result;
            }

            bool boolean(const JsonValue& object, const std::string& where, std::string_view key) {
                const auto result = object.find(key).asBool();
                if (!result) {
                    bad(member(where, key), "expected true or false");
                }
                return result.value_or(false);
            }

            std::string_view text(const JsonValue& object, const std::string& where, std::string_view key) {
                const auto result = object.find(key).asString();
                if (!result) {
                    bad(member(where, key), "expected a string");
                }
                return result.value_or(std::string_view{});
            }

            template <class T>
            T integer(const JsonValue& object, const std::string& where, std::string_view key,
                      std::int64_t min, std::int64_t max) {
                return static_cast<T>(number(object.find(key), member(where, key), min, max));
            }

            template <class Enum, std::size_t N>
            Enum name(const JsonValue& object, const std::string& where, std::string_view key,
                      const std::array<std::string_view, N>& names) {
                const auto found = std::ranges::find(names, text(object, where, key));
                if (found == names.end()) {
                    bad(member(where, key), "unknown name");
                    return Enum{};
                }
                return static_cast<Enum>(found - names.begin());
            }

            // `count` whole numbers in one array.
            std::vector<std::int64_t> numbers(const JsonValue& value, const std::string& where,
                                              std::size_t count, std::int64_t min, std::int64_t max) {
                std::vector<std::int64_t> result(count, std::clamp<std::int64_t>(0, min, max));
                if (!value.isArray() || value.size() != count) {
                    bad(where, "expected " + std::to_string(count) + " numbers");
                    return result;
                }
                const std::vector<JsonValue> elements = value.elements();
                for (std::size_t i = 0; i < count; ++i) {
                    result[i] = number(elements[i], where, min, max);
                }
                return result;
            }

            sim::TilePos tile(const JsonValue& value, const std::string& where) {
                const auto xy = numbers(value, where, 2, kMinI32, kMaxI32);
                return {static_cast<std::int32_t>(xy[0]), static_cast<std::int32_t>(xy[1])};
            }

        private:
            std::optional<MapIssue> m_issue;
        };

        std::uint8_t houseType(Reader& reader, const JsonValue& object, const std::string& where,
                               std::string_view key, const KrMapRules& rules) {
            const std::string_view name = reader.text(object, where, key);
            const auto found = std::ranges::find(rules.houses.types, name, &data::HouseTypeDefinition::key);
            if (found == rules.houses.types.end()) {
                reader.bad(member(where, key), "unknown house type");
                return 0;
            }
            return found->id;
        }

        sim::UnitType unitType(Reader& reader, const JsonValue& object, const std::string& where,
                               std::string_view key, const KrMapRules& rules) {
            const auto id = rules.units.idOfKey(reader.text(object, where, key));
            if (!id) {
                reader.bad(member(where, key), "unknown unit type");
            }
            return static_cast<sim::UnitType>(id.value_or(0));
        }

        std::uint8_t player(Reader& reader, const JsonValue& object, const std::string& where,
                            std::string_view key) {
            return reader.integer<std::uint8_t>(object, where, key, 0,
                                                static_cast<std::int64_t>(kMaxPlayers) - 1);
        }

        // Absent: no wares.
        std::array<std::uint16_t, sim::kWareCount> readWares(Reader& reader, const JsonValue& object,
                                                             const std::string& where, std::string_view key,
                                                             const KrMapRules& rules) {
            std::array<std::uint16_t, sim::kWareCount> result{};
            const JsonValue wares = object.find(key);
            if (!wares.valid()) {
                return result;
            }
            if (!wares.isObject()) {
                reader.bad(member(where, key), "expected an object");
                return result;
            }
            for (const data::JsonMember& entry : wares.members()) {
                const std::string path = member(member(where, key), entry.key);
                const auto ware = rules.wares.idOfKey(entry.key);
                if (!ware || *ware >= result.size()) {
                    reader.bad(path, "unknown ware");
                    break;
                }
                result[*ware] = static_cast<std::uint16_t>(reader.number(entry.value, path, 0, kMaxU16));
            }
            return result;
        }

        void readTexts(Reader& reader, const JsonValue& root, MapDocument& document) {
            MapMeta& meta = document.meta;
            const JsonValue texts = root.find("texts");
            if (reader.object(texts, "texts", {"title", "description", "author"})) {
                meta.title = reader.text(texts, "texts", "title");
                meta.description = reader.text(texts, "texts", "description");
                meta.author = reader.text(texts, "texts", "author");
            }
            const JsonValue flags = root.find("flags");
            if (reader.object(flags, "flags",
                              {"playableAsSp", "special", "coop", "blockTeams", "blockColors",
                               "blockFullMapPreview", "fight", "dynamicFog", "lockFog"})) {
                meta.playableAsSp = reader.boolean(flags, "flags", "playableAsSp");
                meta.special = reader.boolean(flags, "flags", "special");
                meta.coop = reader.boolean(flags, "flags", "coop");
                meta.blockTeams = reader.boolean(flags, "flags", "blockTeams");
                meta.blockColors = reader.boolean(flags, "flags", "blockColors");
                meta.blockFullMapPreview = reader.boolean(flags, "flags", "blockFullMapPreview");
                document.map.fightMode = reader.boolean(flags, "flags", "fight");
                // Both or neither: a lock says nothing without the value it holds.
                if (flags.find("dynamicFog").valid() || flags.find("lockFog").valid()) {
                    meta.fog = MapFog{.dynamic = reader.boolean(flags, "flags", "dynamicFog"),
                                      .locked = reader.boolean(flags, "flags", "lockFog")};
                }
            }
        }

        std::optional<data::Rgb8> parseColor(std::string_view text) {
            if (text.size() != 7 || text.front() != '#') {
                return std::nullopt;
            }
            std::uint32_t value = 0;
            for (const char c : text.substr(1)) {
                std::uint32_t digit = 0;
                if (c >= '0' && c <= '9') {
                    digit = static_cast<std::uint32_t>(c - '0');
                } else if (c >= 'a' && c <= 'f') {
                    digit = static_cast<std::uint32_t>(c - 'a') + 10;
                } else if (c >= 'A' && c <= 'F') {
                    digit = static_cast<std::uint32_t>(c - 'A') + 10;
                } else {
                    return std::nullopt;
                }
                value = value * 16 + digit;
            }
            return data::Rgb8{.r = static_cast<std::uint8_t>(value >> 16U),
                              .g = static_cast<std::uint8_t>((value >> 8U) & 0xFFU),
                              .b = static_cast<std::uint8_t>(value & 0xFFU)};
        }

        void readLocations(Reader& reader, const JsonValue& root, std::span<const data::Rgb8> playerColors,
                           MapDocument& document) {
            for (std::size_t i = 0; i < kMaxPlayers; ++i) {
                document.map.playerColors[i] = defaultColor(playerColors, i);
            }
            const auto locations = reader.list(root.find("locations"), "locations", kMaxPlayers);
            for (std::size_t i = 0; i < locations.size() && reader.ok(); ++i) {
                const JsonValue& entry = locations[i];
                const std::string where = at("locations", i);
                if (!reader.object(entry, where, {"human", "classicAi", "advancedAi", "color", "camera"})) {
                    return;
                }
                document.meta.locations.push_back({.human = reader.boolean(entry, where, "human"),
                                                   .classicAi = reader.boolean(entry, where, "classicAi"),
                                                   .advancedAi = reader.boolean(entry, where, "advancedAi")});
                if (entry.find("color").valid()) {
                    const auto color = parseColor(reader.text(entry, where, "color"));
                    if (!color) {
                        reader.bad(member(where, "color"), "expected \"#rrggbb\"");
                    }
                    document.map.playerColors[i] = color.value_or(data::Rgb8{});
                }
                if (entry.find("camera").valid()) {
                    document.map.centerScreens[i] =
                        reader.tile(entry.find("camera"), member(where, "camera"));
                }
            }
            document.meta.defaultHuman = static_cast<std::uint8_t>(reader.number(
                root.find("defaultHuman"), "defaultHuman", 0, static_cast<std::int64_t>(kMaxPlayers) - 1));
        }

        void readHouses(Reader& reader, const JsonValue& root, const KrMapRules& rules, OriginalMap& map) {
            const auto houses = reader.list(root.find("houses"), "houses", kMaxHouses);
            for (std::size_t i = 0; i < houses.size() && reader.ok(); ++i) {
                const JsonValue& entry = houses[i];
                const std::string where = at("houses", i);
                if (!reader.object(entry, where,
                                   {"type", "owner", "tile", "stock", "input", "output", "recruits", "repair",
                                    "damage", "delivery", "closed", "flag"})) {
                    return;
                }
                MissionHouse house;
                house.type = houseType(reader, entry, where, "type", rules);
                house.owner = player(reader, entry, where, "owner");
                const sim::TilePos tile = reader.tile(entry.find("tile"), member(where, "tile"));
                house.x = tile.x;
                house.y = tile.y;
                house.stock = readWares(reader, entry, where, "stock", rules);
                house.input = readWares(reader, entry, where, "input", rules);
                house.output = readWares(reader, entry, where, "output", rules);
                if (entry.find("recruits").valid()) {
                    house.recruits = reader.integer<std::uint8_t>(entry, where, "recruits", 0, 255);
                }
                if (entry.find("repair").valid()) {
                    house.repair = reader.boolean(entry, where, "repair");
                }
                if (entry.find("damage").valid()) {
                    house.damage = reader.integer<std::uint16_t>(entry, where, "damage", 0, kMaxU16);
                }
                if (entry.find("delivery").valid()) {
                    house.deliveryMode =
                        reader.name<sim::DeliveryMode>(entry, where, "delivery", kDeliveryModes);
                }
                if (entry.find("closed").valid()) {
                    house.closedForWorker = reader.boolean(entry, where, "closed");
                }
                if (entry.find("flag").valid()) {
                    house.rallyPoint = reader.tile(entry.find("flag"), member(where, "flag"));
                }
                map.houses.push_back(house);
            }
        }

        void readUnit(Reader& reader, const JsonValue& entry, const std::string& where, std::uint32_t command,
                      const KrMapRules& rules, OriginalMap& map) {
            if (!reader.object(entry, where, {"type", "owner", "tile", "dir", "condition", "fish"})) {
                return;
            }
            MissionUnit unit;
            unit.command = command;
            unit.type = unitType(reader, entry, where, "type", rules);
            const auto owner = entry.find("owner").asString();
            unit.owner = owner == kNature ? sim::kNatureOwner : player(reader, entry, where, "owner");
            unit.tile = reader.tile(entry.find("tile"), member(where, "tile"));
            unit.direction = reader.name<sim::Direction>(entry, where, "dir", kDirections);
            unit.condition = reader.integer<std::int32_t>(entry, where, "condition", kMinI32, kMaxI32);
            if (entry.find("fish").valid()) {
                unit.fishCount = reader.integer<std::uint8_t>(entry, where, "fish", 1, 255);
            }
            map.units.push_back(unit);
        }

        // `placed` counts the units of the list so far, group members included.
        void readGroup(Reader& reader, const JsonValue& entry, const std::string& where,
                       std::uint32_t command, const KrMapRules& rules, std::size_t placed, OriginalMap& map) {
            if (!reader.object(
                    entry, where,
                    {"group", "owner", "dir", "perRow", "condition", "members", "walkTo", "walkDir"})) {
                return;
            }
            const sim::UnitType type = unitType(reader, entry, where, "group", rules);
            MissionGroup group;
            group.command = command;
            group.owner = player(reader, entry, where, "owner");
            group.direction = reader.name<sim::Direction>(entry, where, "dir", kDirections);
            group.unitsPerRow = reader.integer<std::uint8_t>(entry, where, "perRow", 1, kMaxUnitsPerRow);
            const auto condition = reader.integer<std::int32_t>(entry, where, "condition", kMinI32, kMaxI32);
            const std::string members = member(where, "members");
            const std::size_t room =
                std::min<std::size_t>(kMaxUnits - std::min(placed, kMaxUnits), sim::Group::kMaxMembers);
            for (const JsonValue& tile : reader.list(entry.find("members"), members, room)) {
                group.members.push_back(
                    {.type = type, .tile = reader.tile(tile, members), .condition = condition});
            }
            if (entry.find("walkTo").valid()) {
                MissionGroupOrder order;
                order.group = map.groups.size();
                order.tile = reader.tile(entry.find("walkTo"), member(where, "walkTo"));
                if (entry.find("walkDir").valid()) {
                    order.direction = reader.name<sim::Direction>(entry, where, "walkDir", kDirections);
                }
                map.groupOrders.push_back(order);
            } else if (entry.find("walkDir").valid()) {
                reader.bad(member(where, "walkDir"), "a facing without a place to walk to");
            }
            map.groups.push_back(std::move(group));
        }

        void readUnits(Reader& reader, const JsonValue& root, const KrMapRules& rules, OriginalMap& map) {
            const auto units = reader.list(root.find("units"), "units", kMaxUnits);
            std::size_t placed = 0;
            for (std::size_t i = 0; i < units.size() && reader.ok(); ++i) {
                const std::string where = at("units", i);
                const auto command = static_cast<std::uint32_t>(i);
                if (units[i].find("group").valid()) {
                    readGroup(reader, units[i], where, command, rules, placed, map);
                    placed += map.groups.empty() ? 0 : map.groups.back().members.size();
                } else {
                    readUnit(reader, units[i], where, command, rules, map);
                    ++placed;
                }
            }
        }

        void readFields(Reader& reader, const JsonValue& root, OriginalMap& map) {
            const auto limit = static_cast<std::size_t>(sim::Terrain::kMaxEdge) * sim::Terrain::kMaxEdge;
            const auto fields = reader.list(root.find("fields"), "fields", limit);
            for (std::size_t i = 0; i < fields.size() && reader.ok(); ++i) {
                const JsonValue& entry = fields[i];
                const std::string where = at("fields", i);
                if (!reader.object(entry, where, {"tile", "kind", "stage"})) {
                    return;
                }
                map.fields.push_back({.tile = reader.tile(entry.find("tile"), member(where, "tile")),
                                      .kind = reader.name<sim::FieldKind>(entry, where, "kind", kFieldKinds),
                                      .stage = reader.integer<std::uint8_t>(entry, where, "stage", 0, 255)});
            }
            // A hand edit may add a field anywhere in the list; the map holds them row by row.
            std::ranges::stable_sort(map.fields, {}, [](const MissionField& field) {
                return std::pair(field.tile.y, field.tile.x);
            });
        }

        // Calls `read(entry, where)` for every object of the list `section` that has only `keys`.
        template <class Read>
        void readEach(Reader& reader, const JsonValue& root, std::string_view section,
                      std::initializer_list<std::string_view> keys, Read&& read) {
            const auto entries = reader.list(root.find(section), std::string(section), kMaxRules);
            for (std::size_t i = 0; i < entries.size() && reader.ok(); ++i) {
                const std::string where = at(section, i);
                if (reader.object(entries[i], where, keys)) {
                    read(entries[i], where);
                }
            }
        }

        void readAlliances(Reader& reader, const JsonValue& root, OriginalMap& map) {
            readEach(reader, root, "alliances", {"player", "other", "relation"},
                     [&](const JsonValue& entry, const std::string& where) {
                         map.alliances.push_back(
                             {.hand = player(reader, entry, where, "player"),
                              .other = player(reader, entry, where, "other"),
                              .alliance = reader.name<sim::Alliance>(entry, where, "relation", kAlliances)});
                     });
        }

        void readRules(Reader& reader, const JsonValue& root, const KrMapRules& rules, OriginalMap& map) {
            readAlliances(reader, root, map);
            readEach(reader, root, "houseLocks", {"player", "type", "mode", "releaseAll"},
                     [&](const JsonValue& entry, const std::string& where) {
                         MissionHouseLock lock{.hand = player(reader, entry, where, "player")};
                         if (entry.find("releaseAll").valid()) {
                             lock.all = true;
                             lock.mode = sim::HouseLock::Granted;
                             if (!reader.boolean(entry, where, "releaseAll") || entry.find("type").valid() ||
                                 entry.find("mode").valid()) {
                                 reader.bad(where, "releaseAll is true and stands without type and mode");
                             }
                         } else {
                             lock.type = houseType(reader, entry, where, "type", rules);
                             lock.mode = reader.name<sim::HouseLock>(entry, where, "mode", kLockModes);
                         }
                         map.houseLocks.push_back(lock);
                     });
            // A map file may leave out the unit and trade locks; it then has none.
            if (root.find("unitLocks").valid()) {
                readEach(reader, root, "unitLocks", {"player", "type", "townHall"},
                         [&](const JsonValue& entry, const std::string& where) {
                             MissionUnitLock lock{.hand = player(reader, entry, where, "player")};
                             lock.type =
                                 static_cast<std::uint8_t>(unitType(reader, entry, where, "type", rules));
                             if (entry.find("townHall").valid()) {
                                 lock.townHall = true;
                                 if (!reader.boolean(entry, where, "townHall")) {
                                     reader.bad(where, "townHall is true or left out");
                                 }
                             }
                             map.unitLocks.push_back(lock);
                         });
            }
            if (root.find("tradeLocks").valid()) {
                readEach(reader, root, "tradeLocks", {"player", "ware"},
                         [&](const JsonValue& entry, const std::string& where) {
                             MissionTradeLock lock{.hand = player(reader, entry, where, "player")};
                             const std::string_view name = reader.text(entry, where, "ware");
                             const auto found =
                                 std::ranges::find(rules.wares.types, name, &data::WareDefinition::key);
                             if (found == rules.wares.types.end()) {
                                 reader.bad(member(where, "ware"), "unknown ware");
                             } else {
                                 lock.ware = static_cast<std::uint8_t>(found - rules.wares.types.begin());
                             }
                             map.tradeLocks.push_back(lock);
                         });
            }
            readEach(reader, root, "unlockRules", {"player", "when", "type", "mode"},
                     [&](const JsonValue& entry, const std::string& where) {
                         map.unlockRules.push_back(
                             {.hand = player(reader, entry, where, "player"),
                              .when = houseType(reader, entry, where, "when", rules),
                              .type = houseType(reader, entry, where, "type", rules),
                              .mode = reader.name<sim::HouseLock>(entry, where, "mode", kLockModes)});
                     });
            readEach(reader, root, "goals", {"player", "kind", "condition", "target"},
                     [&](const JsonValue& entry, const std::string& where) {
                         map.goals.push_back(
                             {.hand = player(reader, entry, where, "player"),
                              .kind = reader.name<MissionGoalKind>(entry, where, "kind", kGoalKinds),
                              .condition = reader.integer<std::uint8_t>(entry, where, "condition", 0, 255),
                              .target = player(reader, entry, where, "target")});
                     });
            readEach(reader, root, "clearUps", {"player", "all", "at", "radius"},
                     [&](const JsonValue& entry, const std::string& where) {
                         MissionClearUp clearUp{.hand = player(reader, entry, where, "player"), .at = {}};
                         if (entry.find("all").valid()) {
                             clearUp.all = true;
                             if (!reader.boolean(entry, where, "all") || entry.find("at").valid() ||
                                 entry.find("radius").valid()) {
                                 reader.bad(where, "all is true and stands without at and radius");
                             }
                         } else {
                             clearUp.at = reader.tile(entry.find("at"), member(where, "at"));
                             clearUp.radius =
                                 reader.integer<std::int32_t>(entry, where, "radius", kMinI32, kMaxI32);
                         }
                         map.clearUps.push_back(clearUp);
                     });
        }

        std::uint16_t u16(std::int64_t value) {
            return static_cast<std::uint16_t>(value);
        }

        void readAiSetup(Reader& reader, const JsonValue& entry, const std::string& where,
                         data::AiSetup& setup) {
            const auto start = reader.numbers(entry.find("start"), member(where, "start"), 2, 0, kMaxU16);
            setup.startX = u16(start[0]);
            setup.startY = u16(start[1]);

            const std::string troopsWhere = member(where, "troops");
            const auto troops = reader.list(entry.find("troops"), troopsWhere, setup.troops.size());
            if (troops.size() != setup.troops.size()) {
                reader.bad(troopsWhere, "expected one pair per group type");
            }
            for (std::size_t i = 0; i < troops.size() && i < setup.troops.size(); ++i) {
                const auto pair = reader.numbers(troops[i], troopsWhere, 2, 0, kMaxU16);
                setup.troops[i] = {.groupSize = u16(pair[0]), .unitsPerRow = u16(pair[1])};
            }

            const std::string defence = member(where, "defence");
            const auto places = reader.list(entry.find("defence"), defence, kMaxAiEntries);
            for (std::size_t i = 0; i < places.size() && reader.ok(); ++i) {
                const std::string path = at(defence, i);
                const JsonValue& place = places[i];
                if (!reader.object(place, path, {"tile", "dir", "groupType", "radius", "backLine"})) {
                    return;
                }
                const auto tile = reader.numbers(place.find("tile"), member(path, "tile"), 2, 0, kMaxU16);
                setup.defence.push_back(
                    {.x = u16(tile[0]),
                     .y = u16(tile[1]),
                     .direction = reader.name<std::uint8_t>(place, path, "dir", kDirections),
                     .groupType = reader.name<data::UnitGroupType>(place, path, "groupType", kGroupTypes),
                     .radius = reader.integer<std::uint16_t>(place, path, "radius", 0, kMaxU16),
                     .backLine = reader.boolean(place, path, "backLine")});
            }

            const std::string attacks = member(where, "attacks");
            const auto list = reader.list(entry.find("attacks"), attacks, kMaxAiEntries);
            for (std::size_t i = 0; i < list.size() && reader.ok(); ++i) {
                const std::string path = at(attacks, i);
                const JsonValue& source = list[i];
                if (!reader.object(source, path,
                                   {"type", "counter", "total", "groups", "takeAll", "target", "at"})) {
                    return;
                }
                data::AiAttack attack;
                attack.type = reader.name<data::AiAttackType>(source, path, "type", kAttackTypes);
                attack.counter = reader.integer<std::uint32_t>(source, path, "counter", 0,
                                                               std::numeric_limits<std::uint32_t>::max());
                attack.total = reader.integer<std::uint16_t>(source, path, "total", 0, kMaxU16);
                const auto groups = reader.numbers(source.find("groups"), member(path, "groups"),
                                                   attack.groupAmounts.size(), 0, kMaxU16);
                for (std::size_t g = 0; g < attack.groupAmounts.size(); ++g) {
                    attack.groupAmounts[g] = u16(groups[g]);
                }
                attack.takeAll = reader.boolean(source, path, "takeAll");
                attack.target = reader.name<data::AiAttackTarget>(source, path, "target", kAttackTargets);
                const auto tile = reader.numbers(source.find("at"), member(path, "at"), 2, 0, kMaxU16);
                attack.x = u16(tile[0]);
                attack.y = u16(tile[1]);
                setup.attacks.push_back(attack);
            }

            setup.armyType = reader.name<data::AiArmyType>(entry, where, "armyType", kArmyTypes);
            setup.equipRateIron = reader.integer<std::uint16_t>(entry, where, "equipRateIron", 0, kMaxU16);
            setup.equipRateLeather =
                reader.integer<std::uint16_t>(entry, where, "equipRateLeather", 0, kMaxU16);
            setup.maxSoldiers = reader.integer<std::int32_t>(entry, where, "maxSoldiers", kMinI32, kMaxI32);
            setup.noBuild = reader.boolean(entry, where, "noBuild");
        }

        void readAi(Reader& reader, const JsonValue& root, OriginalMap& map) {
            const auto entries = reader.list(root.find("ai"), "ai", kMaxPlayers);
            for (std::size_t i = 0; i < entries.size() && reader.ok(); ++i) {
                const std::string where = at("ai", i);
                if (!reader.object(entries[i], where,
                                   {"player", "start", "troops", "defence", "attacks", "armyType",
                                    "equipRateIron", "equipRateLeather", "maxSoldiers", "noBuild"})) {
                    return;
                }
                const std::uint8_t hand = player(reader, entries[i], where, "player");
                if (map.aiSetups[hand]) {
                    reader.bad(member(where, "player"), "the player is listed twice");
                    return;
                }
                readAiSetup(reader, entries[i], where, map.aiSetups[hand].emplace());
            }
        }

        // ------------------------------------------------------------------------------------ checking

        // The length in bytes of the UTF-8 character at `i` (no overlong forms or surrogates), and its code
        // point; 0 when the bytes there are none.
        std::size_t utf8Character(std::string_view text, std::size_t i, std::uint32_t& code) {
            const auto lead = static_cast<std::uint8_t>(text[i]);
            std::size_t length = 1;
            std::uint32_t least = 0;
            code = lead;
            if (lead >= 0x80) {
                if ((lead & 0xE0U) == 0xC0U) {
                    length = 2;
                    code = lead & 0x1FU;
                    least = 0x80;
                } else if ((lead & 0xF0U) == 0xE0U) {
                    length = 3;
                    code = lead & 0x0FU;
                    least = 0x800;
                } else if ((lead & 0xF8U) == 0xF0U) {
                    length = 4;
                    code = lead & 0x07U;
                    least = 0x10000;
                } else {
                    return 0;
                }
            }
            if (length > text.size() - i) {
                return 0;
            }
            for (std::size_t k = 1; k < length; ++k) {
                const auto next = static_cast<std::uint8_t>(text[i + k]);
                if ((next & 0xC0U) != 0x80U) {
                    return 0;
                }
                code = (code << 6U) | (next & 0x3FU);
            }
            if (code < least || code > 0x10FFFF || (code >= 0xD800 && code <= 0xDFFF)) {
                return 0;
            }
            return length;
        }

        bool isControl(std::uint32_t code) {
            return code < 0x20 || (code >= 0x7F && code <= 0x9F);
        }

        // UTF-8 without control characters other than line breaks.
        bool isPlainText(std::string_view text) {
            std::size_t i = 0;
            while (i < text.size()) {
                std::uint32_t code = 0;
                const std::size_t length = utf8Character(text, i, code);
                if (length == 0 || (isControl(code) && code != '\n' && code != '\r')) {
                    return false;
                }
                i += length;
            }
            return true;
        }

        class Checker {
        public:
            Checker(const MapDocument& document, const KrMapRules& rules, std::vector<MapIssue>& issues)
                : m_document(document), m_map(document.map), m_rules(rules), m_issues(issues),
                  m_locations(document.meta.locations.size()), m_houseTiles(tileCount(), 0),
                  m_unitTiles(tileCount(), 0) {}

            void run() {
                checkMeta();
                checkPlayers();
                checkHouses();
                checkUnits();
                checkOrders();
                checkFields();
                checkRules();
            }

        private:
            const MapDocument& m_document;
            const OriginalMap& m_map;
            const KrMapRules& m_rules;
            std::vector<MapIssue>& m_issues;
            std::size_t m_locations;
            std::vector<std::uint8_t> m_houseTiles;
            std::vector<std::uint8_t> m_unitTiles;

            [[nodiscard]] std::size_t tileCount() const {
                return static_cast<std::size_t>(m_map.terrain.width()) *
                       static_cast<std::size_t>(m_map.terrain.height());
            }

            void add(MapError error, std::string where, std::string message) {
                m_issues.push_back({error, std::move(where), std::move(message)});
            }

            bool expect(bool holds, const std::string& where, const char* message) {
                if (!holds) {
                    add(MapError::BadValue, where, message);
                }
                return holds;
            }

            bool onTile(sim::TilePos tile, const std::string& where) {
                const bool inside = m_map.terrain.containsTile(tile.x, tile.y);
                if (!inside) {
                    add(MapError::OutOfMap, where, "not a tile of the map");
                }
                return inside;
            }

            // The last vertex column and row count as on the map, as for camera and march targets.
            void onVertex(sim::TilePos tile, const std::string& where) {
                if (!m_map.terrain.containsVertex(tile.x, tile.y)) {
                    add(MapError::OutOfMap, where, "off the map");
                }
            }

            bool listFits(std::size_t size, std::size_t limit, const char* where) {
                return expect(size <= limit, where, "too many entries");
            }

            void owner(std::uint8_t hand, const std::string& where) {
                expect(hand < m_locations, member(where, "owner"), "not a location of the map");
            }

            void handNumber(std::uint8_t hand, const std::string& where) {
                expect(hand < kMaxPlayers, where, "not a player number");
            }

            void checkText(const std::string& text, std::size_t limit, const char* where) {
                expect(text.size() <= limit, where, "too long");
                expect(isPlainText(text), where, "not UTF-8 text without control characters");
            }

            void checkMeta() {
                const MapMeta& meta = m_document.meta;
                checkText(meta.title, kMaxMapTitleBytes, "texts/title");
                checkText(meta.description, kMaxMapDescriptionBytes, "texts/description");
                checkText(meta.author, kMaxMapTitleBytes, "texts/author");
                listFits(m_locations, kMaxPlayers, "locations");
                expect(meta.defaultHuman < std::max<std::size_t>(m_locations, 1), "defaultHuman",
                       "not a location of the map");
            }

            // What the map holds per player number.
            void checkPlayers() {
                for (std::size_t i = 0; i < kMaxPlayers; ++i) {
                    const std::string where = at("locations", i);
                    if (i >= m_locations) {
                        expect(m_map.playerColors[i] == defaultColor(m_rules.playerColors, i), where,
                               "a colour for a player without a location");
                        expect(!m_map.centerScreens[i], where, "a camera for a player without a location");
                        expect(!m_map.aiSetups[i], at("ai", i),
                               "computer settings for a player without a location");
                        continue;
                    }
                    if (m_map.centerScreens[i]) {
                        onVertex(*m_map.centerScreens[i], member(where, "camera"));
                    }
                    if (m_map.aiSetups[i]) {
                        checkAi(*m_map.aiSetups[i], at("ai", i));
                    }
                }
            }

            void checkAi(const data::AiSetup& setup, const std::string& where) {
                onVertex({setup.startX, setup.startY}, member(where, "start"));
                expect(setup.defence.size() <= kMaxAiEntries && setup.attacks.size() <= kMaxAiEntries, where,
                       "too many entries");
                expect(setup.armyType <= data::AiArmyType::IronAndLeather, member(where, "armyType"),
                       "unknown army type");
                for (std::size_t i = 0; i < setup.defence.size(); ++i) {
                    const data::AiDefencePosition& place = setup.defence[i];
                    const std::string path = at(member(where, "defence"), i);
                    onTile({place.x, place.y}, member(path, "tile"));
                    expect(place.direction < sim::kDirectionCount &&
                               static_cast<std::size_t>(place.groupType) < data::kUnitGroupTypeCount,
                           path, "unknown direction or group type");
                }
                for (std::size_t i = 0; i < setup.attacks.size(); ++i) {
                    const data::AiAttack& attack = setup.attacks[i];
                    const std::string path = at(member(where, "attacks"), i);
                    onTile({attack.x, attack.y}, member(path, "at"));
                    expect(static_cast<std::size_t>(attack.type) < data::kAiAttackTypeCount &&
                               static_cast<std::size_t>(attack.target) < data::kAiAttackTargetCount,
                           path, "unknown type or target");
                }
            }

            void checkHouses() {
                if (!listFits(m_map.houses.size(), kMaxHouses, "houses")) {
                    return;
                }
                for (std::size_t i = 0; i < m_map.houses.size(); ++i) {
                    const MissionHouse& house = m_map.houses[i];
                    const std::string where = at("houses", i);
                    owner(house.owner, where);
                    if (expect(house.type < m_rules.houses.types.size(), member(where, "type"),
                               "unknown house type")) {
                        checkFootprint(house, member(where, "tile"));
                        checkStart(house, where);
                    }
                }
            }

            // Only values the simulation can hold for a standing house of the type.
            void checkStart(const MissionHouse& house, const std::string& where) {
                const data::HouseTypeDefinition& type = m_rules.houses.types[house.type];
                expect(house.type >= m_rules.houseMaxHealth.size() ||
                           house.damage < m_rules.houseMaxHealth[house.type],
                       member(where, "damage"), "the house would have no health left");
                expect(house.deliveryMode <= sim::DeliveryMode::TakeOut &&
                           (house.deliveryMode == sim::DeliveryMode::Delivery || type.acceptsWares()),
                       member(where, "delivery"), "the house takes no wares");
                expect(!house.closedForWorker || type.closableForWorker(), member(where, "closed"),
                       "the house has no worker to close it to");
                if (house.rallyPoint && expect(type.accepts == data::HouseAccepts::Arms,
                                               member(where, "flag"), "only a barracks has a flag point")) {
                    onTile(*house.rallyPoint, member(where, "flag"));
                }
                expect(house.recruits == 0 || type.accepts == data::HouseAccepts::Arms,
                       member(where, "recruits"), "only a barracks holds recruits");
                checkWares(house, type, where);
            }

            // A match drops a ware the house has no place for, so the map may not name one.
            void checkWares(const MissionHouse& house, const data::HouseTypeDefinition& type,
                            const std::string& where) {
                const auto hasSlot = [this](const std::vector<std::string>& keys, std::size_t ware) {
                    const std::size_t slots = std::min(keys.size(), data::kHouseWareSlots);
                    return std::ranges::any_of(std::span(keys).first(slots), [&](const std::string& key) {
                        return m_rules.wares.idOfKey(key) == ware;
                    });
                };
                for (std::size_t ware = 0; ware < house.stock.size(); ++ware) {
                    const bool arms = ware < m_rules.wares.types.size() &&
                                      m_rules.wares.types[ware].group == data::WareGroup::Arms;
                    const bool stored = type.accepts == data::HouseAccepts::Any ||
                                        (type.accepts == data::HouseAccepts::Arms && arms);
                    expect(house.stock[ware] == 0 || stored, member(where, "stock"),
                           "the house does not store the ware");
                    expect(house.input[ware] == 0 || hasSlot(type.inputs, ware), member(where, "input"),
                           "the house takes no such ware in");
                    expect(house.output[ware] == 0 || hasSlot(type.outputs, ware), member(where, "output"),
                           "the house makes no such ware");
                }
            }

            void checkFootprint(const MissionHouse& house, const std::string& where) {
                const sim::Terrain& terrain = m_map.terrain;
                constexpr auto kReach = static_cast<std::int32_t>(data::kHousePlanSize);
                // First, so that the footprint's offsets cannot overflow.
                if (house.x < -kReach || house.y < -kReach || house.x > terrain.width() + kReach ||
                    house.y > terrain.height() + kReach) {
                    add(MapError::OutOfMap, where, "the house is off the map");
                    return;
                }
                bool inside = true;
                bool free = true;
                data::forEachFootprintTile(m_rules.houses.types[house.type], house.x, house.y,
                                           [&](data::FootprintTile tile, data::HousePlanTile) {
                                               if (!terrain.containsTile(tile.x, tile.y)) {
                                                   inside = false;
                                                   return;
                                               }
                                               std::uint8_t& taken =
                                                   m_houseTiles[terrain.tileIndex(tile.x, tile.y)];
                                               free = free && taken == 0;
                                               taken = 1;
                                           });
                if (!inside) {
                    add(MapError::OutOfMap, where, "the house reaches off the map");
                }
                if (!free) {
                    add(MapError::Overlap, where, "the house overlaps another");
                }
            }

            void unitTile(sim::TilePos tile, const std::string& where) {
                if (!onTile(tile, where)) {
                    return;
                }
                const std::size_t index = m_map.terrain.tileIndex(tile.x, tile.y);
                if (m_houseTiles[index] != 0) {
                    add(MapError::Overlap, where, "a unit inside a house");
                }
                std::uint8_t& taken = m_unitTiles[index];
                if (taken != 0) {
                    add(MapError::Overlap, where, "two units on one tile");
                }
                taken = 1;
            }

            void condition(std::int32_t value, const std::string& where) {
                expect(value >= 0 && value <= m_rules.units.rules.maxCondition, member(where, "condition"),
                       "out of range");
            }

            // Issues name the place of the unit or group in the file's one list.
            void checkUnits() {
                std::size_t total = m_map.units.size();
                for (const MissionGroup& group : m_map.groups) {
                    total += group.members.size();
                }
                if (!listFits(total, kMaxUnits, "units")) {
                    return;
                }
                std::size_t unit = 0;
                std::size_t group = 0;
                while (unit < m_map.units.size() || group < m_map.groups.size()) {
                    const std::string where = at("units", unit + group);
                    if (group == m_map.groups.size() ||
                        (unit < m_map.units.size() &&
                         m_map.units[unit].command < m_map.groups[group].command)) {
                        checkUnit(m_map.units[unit++], where);
                    } else {
                        checkGroup(m_map.groups[group++], where);
                    }
                }
            }

            void checkUnit(const MissionUnit& unit, const std::string& where) {
                unitTile(unit.tile, member(where, "tile"));
                expect(static_cast<std::int32_t>(unit.direction) < sim::kDirectionCount, member(where, "dir"),
                       "unknown direction");
                condition(unit.condition, where);
                const auto type = static_cast<std::size_t>(unit.type);
                if (!expect(type < m_rules.units.types.size(), member(where, "type"), "unknown unit type")) {
                    return;
                }
                if (m_rules.units.types[type].kind == data::UnitKind::Animal) {
                    expect(unit.owner == sim::kNatureOwner, member(where, "owner"),
                           "animals belong to nature");
                } else {
                    owner(unit.owner, where);
                }
                const bool fish = m_rules.units.rules.fishType == type;
                expect(fish == (unit.fishCount != 0), member(where, "fish"),
                       "a shoal and only a shoal has a fish count");
            }

            void checkGroup(const MissionGroup& group, const std::string& where) {
                owner(group.owner, where);
                expect(static_cast<std::int32_t>(group.direction) < sim::kDirectionCount,
                       member(where, "dir"), "unknown direction");
                if (!expect(!group.members.empty() && group.members.size() <= sim::Group::kMaxMembers,
                            member(where, "members"), "no members or too many")) {
                    return;
                }
                expect(group.unitsPerRow >= 1 && group.unitsPerRow <= group.members.size(),
                       member(where, "perRow"), "1 to the member count");
                const sim::World::MemberPlacement& first = group.members.front();
                const auto type = static_cast<std::size_t>(first.type);
                expect(type < m_rules.units.types.size() &&
                           m_rules.units.types[type].kind == data::UnitKind::Warrior,
                       member(where, "group"), "not a warrior type");
                condition(first.condition, where);
                for (const sim::World::MemberPlacement& placement : group.members) {
                    unitTile(placement.tile, member(where, "members"));
                    expect(placement.type == first.type && placement.condition == first.condition,
                           member(where, "members"), "members differ in type or condition");
                }
            }

            void checkOrders() {
                for (std::size_t i = 0; i < m_map.groupOrders.size(); ++i) {
                    const MissionGroupOrder& order = m_map.groupOrders[i];
                    const std::string where = at("groupOrders", i);
                    expect(order.group < m_map.groups.size(), where, "names no group");
                    expect(i == 0 || m_map.groupOrders[i - 1].group < order.group, where,
                           "orders are listed by group, one for each at most");
                    expect(!order.direction ||
                               static_cast<std::int32_t>(*order.direction) < sim::kDirectionCount,
                           where, "unknown direction");
                    onVertex(order.tile, where);
                }
            }

            void checkFields() {
                if (!listFits(m_map.fields.size(), tileCount(), "fields")) {
                    return;
                }
                std::vector<std::uint8_t> taken(tileCount(), 0);
                for (std::size_t i = 0; i < m_map.fields.size(); ++i) {
                    const MissionField& field = m_map.fields[i];
                    const std::string where = at("fields", i);
                    if (!expect(field.kind <= sim::FieldKind::Wine, where, "unknown kind")) {
                        continue;
                    }
                    const auto& stages = field.kind == sim::FieldKind::Corn ? m_rules.fieldStages.corn
                                                                            : m_rules.fieldStages.wine;
                    expect(field.stage < stages.size(), member(where, "stage"), "out of range");
                    if (!onTile(field.tile, member(where, "tile"))) {
                        continue;
                    }
                    const std::size_t index = m_map.terrain.tileIndex(field.tile.x, field.tile.y);
                    if (taken[index] != 0 || m_houseTiles[index] != 0) {
                        add(MapError::Overlap, where, "the tile holds another field or a house");
                    }
                    taken[index] = 1;
                }
            }

            void checkRules() {
                const std::size_t types = m_rules.houses.types.size();
                listFits(m_map.alliances.size(), kMaxRules, "alliances");
                for (std::size_t i = 0; i < m_map.alliances.size(); ++i) {
                    const MissionAlliance& alliance = m_map.alliances[i];
                    const std::string where = at("alliances", i);
                    handNumber(alliance.hand, where);
                    handNumber(alliance.other, where);
                    expect(alliance.hand != alliance.other && alliance.alliance <= sim::Alliance::Enemy,
                           where, "a relation of a player to another one");
                }
                listFits(m_map.houseLocks.size(), kMaxRules, "houseLocks");
                for (std::size_t i = 0; i < m_map.houseLocks.size(); ++i) {
                    const MissionHouseLock& lock = m_map.houseLocks[i];
                    const std::string where = at("houseLocks", i);
                    handNumber(lock.hand, where);
                    expect(lock.all ? lock.type == 0 && lock.mode == sim::HouseLock::Granted
                                    : lock.type < types && lock.mode <= sim::HouseLock::Granted,
                           where, "unknown house type or mode");
                }
                listFits(m_map.unitLocks.size(), kMaxRules, "unitLocks");
                for (std::size_t i = 0; i < m_map.unitLocks.size(); ++i) {
                    const MissionUnitLock& lock = m_map.unitLocks[i];
                    const std::string where = at("unitLocks", i);
                    handNumber(lock.hand, where);
                    const bool known = lock.type < m_rules.units.types.size() &&
                                       m_rules.units.types[lock.type].kind != data::UnitKind::Animal;
                    expect(known && (!lock.townHall || m_rules.units.types[lock.type].key == "militia"),
                           where, "a citizen or warrior, with townHall only the militia");
                }
                listFits(m_map.tradeLocks.size(), kMaxRules, "tradeLocks");
                for (std::size_t i = 0; i < m_map.tradeLocks.size(); ++i) {
                    const MissionTradeLock& lock = m_map.tradeLocks[i];
                    const std::string where = at("tradeLocks", i);
                    handNumber(lock.hand, where);
                    expect(lock.ware < sim::kWareCount, where, "unknown ware");
                }
                listFits(m_map.unlockRules.size(), kMaxRules, "unlockRules");
                for (std::size_t i = 0; i < m_map.unlockRules.size(); ++i) {
                    const MissionUnlockRule& rule = m_map.unlockRules[i];
                    const std::string where = at("unlockRules", i);
                    handNumber(rule.hand, where);
                    expect(rule.when < types && rule.type < types && rule.mode <= sim::HouseLock::Granted,
                           where, "unknown house type or mode");
                }
                listFits(m_map.goals.size(), kMaxRules, "goals");
                for (std::size_t i = 0; i < m_map.goals.size(); ++i) {
                    const MissionGoal& goal = m_map.goals[i];
                    const std::string where = at("goals", i);
                    handNumber(goal.hand, where);
                    handNumber(goal.target, where);
                    expect(data::isSupportedGoalCondition(goal.condition) &&
                               goal.kind <= MissionGoalKind::Survive,
                           where, "unsupported goal");
                }
                listFits(m_map.clearUps.size(), kMaxRules, "clearUps");
                for (std::size_t i = 0; i < m_map.clearUps.size(); ++i) {
                    const MissionClearUp& clearUp = m_map.clearUps[i];
                    const std::string where = at("clearUps", i);
                    handNumber(clearUp.hand, where);
                    if (clearUp.all) {
                        expect(clearUp.at == sim::TilePos{} && clearUp.radius == 0, where,
                               "the whole map takes no place and radius");
                        continue;
                    }
                    onVertex(clearUp.at, member(where, "at"));
                    expect(clearUp.radius >= 0 && clearUp.radius <= kMaxClearUpRadius,
                           member(where, "radius"), "out of range");
                }
            }
        };

    }

    bool isSectionKey(std::string_view key) noexcept {
        return std::ranges::find(kSections, key) != kSections.end();
    }

    void writeSections(data::JsonWriter& writer, const MapDocument& document, const KrMapRules& rules) {
        writeTexts(writer, document);
        writeLocations(writer, document);
        writeHouses(writer, document.map, rules);
        writeUnits(writer, document.map, rules);
        writeFields(writer, document.map);
        writeRules(writer, document.map, rules);
        writeAi(writer, document.map);
    }

    std::optional<MapIssue> readSections(const data::JsonValue& root, const KrMapRules& rules,
                                         MapDocument& document) {
        Reader reader;
        readTexts(reader, root, document);
        readLocations(reader, root, rules.playerColors, document);
        readHouses(reader, root, rules, document.map);
        readUnits(reader, root, rules, document.map);
        readFields(reader, root, document.map);
        readRules(reader, root, rules, document.map);
        readAi(reader, root, document.map);
        return reader.take();
    }

    std::optional<MapIssue> readSummarySections(const data::JsonValue& root,
                                                std::span<const data::Rgb8> playerColors,
                                                MapDocument& document) {
        Reader reader;
        readTexts(reader, root, document);
        readLocations(reader, root, playerColors, document);
        readAlliances(reader, root, document.map);
        const MapMeta& meta = document.meta;
        for (const auto& [text, limit, where] :
             {std::tuple{&meta.title, kMaxMapTitleBytes, "texts/title"},
              std::tuple{&meta.description, kMaxMapDescriptionBytes, "texts/description"},
              std::tuple{&meta.author, kMaxMapTitleBytes, "texts/author"}}) {
            if (text->size() > limit || !isPlainText(*text)) {
                reader.bad(where, "too long, or not UTF-8 text without control characters");
            }
        }
        if (meta.defaultHuman >= std::max<std::size_t>(meta.locations.size(), 1)) {
            reader.bad("defaultHuman", "not a location of the map");
        }
        return reader.take();
    }

    void checkContent(const MapDocument& document, const KrMapRules& rules, std::vector<MapIssue>& issues) {
        Checker(document, rules, issues).run();
    }

}

namespace kr::content {

    std::string toMapText(std::string_view text, std::size_t maxBytes) {
        std::string plain;
        std::size_t i = 0;
        while (i < text.size()) {
            std::uint32_t code = 0;
            const std::size_t length = detail::utf8Character(text, i, code);
            std::string_view next = text.substr(i, std::max<std::size_t>(length, 1));
            i += next.size();
            if (length == 0) {
                next = "?";
            } else if (code == '\r') {
                continue;
            } else if (code != '\n' && detail::isControl(code)) {
                next = " ";
            }
            if (next.size() > maxBytes - plain.size()) {
                break;
            }
            plain += next;
        }
        return plain;
    }

}
