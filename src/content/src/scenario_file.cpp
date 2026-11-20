#include <kr/content/scenario_file.hpp>
#include <kr/data/json_fields.hpp>

#include <algorithm>
#include <array>
#include <concepts>
#include <limits>
#include <map>
#include <optional>
#include <span>
#include <utility>

namespace kr::content {

    namespace {

        using data::DepositResource;
        using data::JsonError;
        using data::JsonMember;
        using data::JsonParseResult;
        using data::JsonValue;
        using data::parseJson;
        using data::readTextFile;
        using data::UnitDirection;
        using namespace data::json_fields;

        constexpr std::array<std::string_view, 8> kFacingNames{"N", "NE", "E", "SE", "S", "SW", "W", "NW"};

        enum class IdKind : std::uint8_t { House, Unit, Group };

        std::string memberPath(const std::string& base, std::string_view key) {
            return base.empty() ? std::string(key) : base + "." + std::string(key);
        }

        std::string indexPath(const std::string& base, std::size_t index) {
            return base + "[" + std::to_string(index) + "]";
        }

        // One parse of one document; every method returns false with m_error set.
        class Parser {
        public:
            explicit Parser(ScenarioFile& file) : m_file(file) {}

            bool run(const JsonValue& root);

            JsonError takeError() { return std::move(m_error); }

        private:
            bool fail(const JsonValue& at, const std::string& path, const std::string& message) {
                m_error = at.error(path + ": " + message);
                return false;
            }

            // Failures of the json_fields helpers do not name the place; the path goes in front.
            bool located(const std::string& path) {
                if (!path.empty()) {
                    m_error.message = path + ": " + m_error.message;
                }
                return false;
            }

            bool keys(const JsonValue& object, const std::string& path,
                      std::initializer_list<std::string_view> allowed) {
                return checkKeys(object, allowed, m_error) || located(path);
            }

            // Keys the format reserves but the simulation cannot hold yet are errors, never ignored.
            bool unsupported(const JsonValue& object, const std::string& path,
                             std::initializer_list<std::string_view> names) {
                for (const std::string_view name : names) {
                    if (const JsonValue value = object.find(name); value.valid()) {
                        return fail(value, memberPath(path, name),
                                    "unsupported, the simulation has no such state yet");
                    }
                }
                return true;
            }

            bool required(const JsonValue& object, std::string_view key, const std::string& path,
                          JsonValue& out) {
                return requireMember(object, key, out, m_error) || located(path);
            }

            template <std::integral T>
            bool integer(const JsonValue& value, const std::string& path, T& out, T lo, T hi) {
                return readInteger(value, path, out, m_error, lo, hi);
            }

            template <std::integral T>
            bool integerMember(const JsonValue& object, std::string_view key, const std::string& path, T& out,
                               T lo = std::numeric_limits<T>::min(), T hi = std::numeric_limits<T>::max()) {
                JsonValue value;
                return required(object, key, path, value) &&
                       integer(value, memberPath(path, key), out, lo, hi);
            }

            bool stringMember(const JsonValue& object, std::string_view key, const std::string& path,
                              std::string& out) {
                JsonValue value;
                std::string_view text;
                if (!required(object, key, path, value) ||
                    !readString(value, memberPath(path, key), text, m_error)) {
                    return false;
                }
                out = std::string(text);
                return true;
            }

            bool list(const JsonValue& root, std::string_view key, std::vector<JsonValue>& out) {
                const JsonValue value = root.find(key);
                return !value.valid() || readArray(value, std::string(key), out, m_error);
            }

            // Calls `parseOne(entry, "key[i]")` for every element of the optional array `key`.
            template <typename Fn> bool each(const JsonValue& root, std::string_view key, Fn&& parseOne) {
                std::vector<JsonValue> entries;
                if (!list(root, key, entries)) {
                    return false;
                }
                for (std::size_t i = 0; i < entries.size(); ++i) {
                    if (!parseOne(entries[i], indexPath(std::string(key), i))) {
                        return false;
                    }
                }
                return true;
            }

            bool isObject(const JsonValue& value, const std::string& path) {
                return expectObject(value, path, m_error);
            }

            bool ref(const JsonValue& value, const std::string& path, ScenarioRef& out);
            bool point(const JsonValue& value, const std::string& path, ScenarioPoint& out);
            bool claimId(const JsonValue& object, const std::string& path, IdKind kind, std::string& out);
            bool checkId(const JsonValue& value, const std::string& path, const std::string& id,
                         std::initializer_list<IdKind> allowed);
            bool readTerrain(const JsonValue& value);
            bool legendEntry(const JsonValue& value, const std::string& path, ScenarioLegendEntry& out);
            bool readPlayer(const JsonValue& value, const std::string& path);
            bool placement(const JsonValue& value, const std::string& path, IdKind kind,
                           ScenarioPlacement& out);
            bool readPlacementEntry(const JsonValue& value, const std::string& path, IdKind kind);
            bool readGroup(const JsonValue& value, const std::string& path);
            bool readOrder(const JsonValue& value, const std::string& path);
            bool readFieldSetup(const JsonValue& value, const std::string& path);
            bool oneOf(const JsonValue& object, const std::string& path,
                       std::span<const std::string_view> names, std::size_t& index);
            template <std::integral T>
            bool optionalInteger(const JsonValue& object, std::string_view key, const std::string& path,
                                 std::optional<T>& out, T lo, T hi) {
                const JsonValue value = object.find(key);
                if (!value.valid()) {
                    return true;
                }
                T number{};
                if (!integer(value, memberPath(path, key), number, lo, hi)) {
                    return false;
                }
                out = number;
                return true;
            }
            bool optionalBool(const JsonValue& object, std::string_view key, const std::string& path,
                              std::optional<bool>& out);
            // A string naming one of `names`; its index is the enum value, so the names follow the enum.
            template <typename Enum, std::size_t N>
            bool optionalName(const JsonValue& object, std::string_view key, const std::string& path,
                              const std::array<std::string_view, N>& names, std::optional<Enum>& out) {
                const JsonValue value = object.find(key);
                if (!value.valid()) {
                    return true;
                }
                Enum chosen{};
                if (!readName(value, memberPath(path, key), names, chosen, m_error)) {
                    return false;
                }
                out = chosen;
                return true;
            }
            bool optionalDeposit(const JsonValue& object, const std::string& path,
                                 std::optional<ScenarioDepositExpect>& out);
            bool optionalString(const JsonValue& object, std::string_view key, const std::string& path,
                                std::optional<std::string>& out);
            bool rect(const JsonValue& value, const std::string& path, ScenarioRect& out);
            bool wareCounts(const JsonValue& value, const std::string& path, std::uint16_t lowest,
                            std::vector<ScenarioWareCount>& out);
            bool optionalWareCounts(const JsonValue& object, std::string_view key, const std::string& path,
                                    std::uint16_t lowest, std::vector<ScenarioWareCount>& out) {
                const JsonValue value = object.find(key);
                return !value.valid() || wareCounts(value, memberPath(path, key), lowest, out);
            }
            // Exactly kBeastSlots integers 0..3 (a slot at 4 would have released its beast).
            bool optionalBeastAges(const JsonValue& object, const std::string& path,
                                   std::optional<ScenarioBeastAges>& out);
            // An object type key -> counters; houses read quantity, wip and open, units quantity and
            // training.
            bool statCounts(const JsonValue& value, const std::string& path, bool houses,
                            std::vector<ScenarioStatCount>& out);
            bool distance(const JsonValue& value, const std::string& path, ScenarioDistance& out);
            bool readTime(const JsonValue& value, const std::string& path, ScenarioExpect& out);
            bool readExpect(const JsonValue& value, const std::string& path);
            bool readChecks(const JsonValue& value);

            ScenarioFile& m_file;
            JsonError m_error;
            std::map<std::string, IdKind, std::less<>> m_ids; // houses, units and groups share one namespace
        };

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

        bool Parser::claimId(const JsonValue& object, const std::string& path, IdKind kind,
                             std::string& out) {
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

        bool Parser::legendEntry(const JsonValue& value, const std::string& path, ScenarioLegendEntry& out) {
            if (!value.isObject()) {
                return ref(value, path, out.tile); // a bare name or number: only the tile
            }
            JsonValue tile;
            if (!keys(value, path, {"tile", "height", "object"}) || !required(value, "tile", path, tile) ||
                !ref(tile, memberPath(path, "tile"), out.tile)) {
                return false;
            }
            if (const JsonValue height = value.find("height"); height.valid()) {
                std::uint8_t number = 0;
                if (!integer(height, memberPath(path, "height"), number, std::uint8_t{0},
                             std::uint8_t{255})) {
                    return false;
                }
                out.height = number;
            }
            if (const JsonValue object = value.find("object"); object.valid()) {
                if (!ref(object, memberPath(path, "object"), out.object.emplace())) {
                    return false;
                }
            }
            return true;
        }

        bool Parser::readTerrain(const JsonValue& value) {
            const std::string path = "terrain";
            JsonValue legend;
            JsonValue rowsValue;
            std::vector<JsonValue> rows;
            if (!isObject(value, path) || !keys(value, path, {"legend", "rows"}) ||
                !required(value, "legend", path, legend) || !isObject(legend, "terrain.legend") ||
                !required(value, "rows", path, rowsValue) ||
                !readArray(rowsValue, "terrain.rows", rows, m_error)) {
                return false;
            }
            ScenarioTerrain& grid = m_file.terrain;
            for (const JsonMember& member : legend.members()) {
                const std::string entryPath = memberPath("terrain.legend", member.key);
                if (member.key.size() != 1 || member.key.front() <= ' ' || member.key.front() > '~') {
                    return fail(member.value, entryPath,
                                "a legend symbol must be one visible ASCII character");
                }
                if (grid.find(member.key.front()) != nullptr) {
                    return fail(member.value, entryPath, "duplicate legend symbol");
                }
                ScenarioLegendEntry entry;
                entry.symbol = member.key.front();
                if (!legendEntry(member.value, entryPath, entry)) {
                    return false;
                }
                grid.legend.push_back(std::move(entry));
            }
            if (rows.empty()) {
                return fail(rowsValue, "terrain.rows", "must not be empty");
            }
            for (std::size_t y = 0; y < rows.size(); ++y) {
                const std::string rowPath = indexPath("terrain.rows", y);
                std::string_view row;
                if (!readString(rows[y], rowPath, row, m_error)) {
                    return false;
                }
                if (!grid.rows.empty() && row.size() != grid.width()) {
                    return fail(rows[y], rowPath,
                                "row " + std::to_string(y) + " has " + std::to_string(row.size()) +
                                    " tiles, the first row has " + std::to_string(grid.width()));
                }
                for (std::size_t x = 0; x < row.size(); ++x) {
                    if (grid.find(row[x]) == nullptr) {
                        return fail(rows[y], rowPath,
                                    "character '" + std::string(1, row[x]) + "' at row " + std::to_string(y) +
                                        ", column " + std::to_string(x) + " is not in the legend");
                    }
                }
                grid.rows.emplace_back(row);
            }
            if (grid.width() > 65535 || grid.height() > 65535) {
                return fail(rowsValue, "terrain.rows", "the map is larger than 65535 tiles on a side");
            }
            return true;
        }

        bool Parser::readPlayer(const JsonValue& value, const std::string& path) {
            ScenarioPlayer player;
            if (!isObject(value, path) || !unsupported(value, path, {"controller"}) ||
                !keys(value, path, {"hand", "allyOf"}) || !integerMember(value, "hand", path, player.hand)) {
                return false;
            }
            for (const ScenarioPlayer& other : m_file.players) {
                if (other.hand == player.hand) {
                    return fail(value.find("hand"), memberPath(path, "hand"), "duplicate hand");
                }
            }
            if (const JsonValue allies = value.find("allyOf"); allies.valid()) {
                std::vector<JsonValue> items;
                if (!readArray(allies, memberPath(path, "allyOf"), items, m_error)) {
                    return false;
                }
                for (std::size_t i = 0; i < items.size(); ++i) {
                    std::uint8_t ally = 0;
                    if (!integer(items[i], indexPath(memberPath(path, "allyOf"), i), ally, std::uint8_t{0},
                                 std::uint8_t{255})) {
                        return false;
                    }
                    player.allyOf.push_back(ally);
                }
            }
            m_file.players.push_back(std::move(player));
            return true;
        }

        bool Parser::placement(const JsonValue& value, const std::string& path, IdKind kind,
                               ScenarioPlacement& out) {
            JsonValue at;
            return claimId(value, path, kind, out.id) && stringMember(value, "type", path, out.type) &&
                   integerMember(value, "owner", path, out.owner) && required(value, "at", path, at) &&
                   point(at, memberPath(path, "at"), out.at);
        }

        bool Parser::readGroup(const JsonValue& value, const std::string& path) {
            ScenarioGroup group;
            JsonValue facing;
            if (!isObject(value, path) ||
                !keys(
                    value, path,
                    {"id", "type", "owner", "at", "count", "columns", "facing", "condition", "conditions"}) ||
                !placement(value, path, IdKind::Group, group) ||
                !integerMember(value, "count", path, group.count, std::uint16_t{1}) ||
                !integerMember(value, "columns", path, group.columns, std::uint16_t{1}) ||
                !required(value, "facing", path, facing) ||
                !readName(facing, memberPath(path, "facing"), kFacingNames, group.facing, m_error) ||
                !optionalInteger(value, "condition", path, group.condition, std::int32_t{0},
                                 std::numeric_limits<std::int32_t>::max())) {
                return false;
            }
            if (const JsonValue list = value.find("conditions"); list.valid()) {
                const std::string listPath = memberPath(path, "conditions");
                if (group.condition) {
                    return fail(list, listPath, "cannot go with condition");
                }
                std::vector<JsonValue> items;
                if (!readArray(list, listPath, items, m_error)) {
                    return false;
                }
                if (items.size() != group.count) {
                    return fail(list, listPath,
                                "needs one condition per member (count is " + std::to_string(group.count) +
                                    ")");
                }
                for (std::size_t i = 0; i < items.size(); ++i) {
                    std::int32_t condition = 0;
                    if (!integer(items[i], indexPath(listPath, i), condition, std::int32_t{0},
                                 std::numeric_limits<std::int32_t>::max())) {
                        return false;
                    }
                    group.conditions.push_back(condition);
                }
            }
            m_file.groups.push_back(std::move(group));
            return true;
        }

        bool Parser::readOrder(const JsonValue& value, const std::string& path) {
            static constexpr std::array<std::string_view, 27> kKindKeys{"walk",
                                                                        "halt",
                                                                        "formation",
                                                                        "attackUnit",
                                                                        "attackHouse",
                                                                        "storm",
                                                                        "feed",
                                                                        "housePlan",
                                                                        "fieldPlan",
                                                                        "removeHousePlan",
                                                                        "removeFieldPlan",
                                                                        "repair",
                                                                        "demolish",
                                                                        "schoolEnqueue",
                                                                        "schoolRemove",
                                                                        "schoolMove",
                                                                        "equip",
                                                                        "rallyPoint",
                                                                        "setMarketWares",
                                                                        "setMarketAmount",
                                                                        "setDeliveryMode",
                                                                        "setHouseAccept",
                                                                        "setRecruitAccept",
                                                                        "setWareDistribution",
                                                                        "setClosedForWorker",
                                                                        "setHouseTakeOut",
                                                                        "setWoodcutterMode"};
            static constexpr std::size_t kFirstHandKind = 7;
            static constexpr std::array<std::string_view, 3> kFieldNames{"road", "corn", "wine"};
            if (!isObject(value, path) || !keys(value, path,
                                                {"tick",
                                                 "group",
                                                 "hand",
                                                 "facing",
                                                 "walk",
                                                 "halt",
                                                 "formation",
                                                 "attackUnit",
                                                 "attackHouse",
                                                 "storm",
                                                 "feed",
                                                 "housePlan",
                                                 "fieldPlan",
                                                 "removeHousePlan",
                                                 "removeFieldPlan",
                                                 "repair",
                                                 "demolish",
                                                 "schoolEnqueue",
                                                 "schoolRemove",
                                                 "schoolMove",
                                                 "equip",
                                                 "rallyPoint",
                                                 "setMarketWares",
                                                 "setMarketAmount",
                                                 "setDeliveryMode",
                                                 "setHouseAccept",
                                                 "setRecruitAccept",
                                                 "setWareDistribution",
                                                 "setClosedForWorker",
                                                 "setHouseTakeOut",
                                                 "setWoodcutterMode"})) {
                return false;
            }
            ScenarioOrder order;
            const JsonValue groupValue = value.find("group");
            const JsonValue handValue = value.find("hand");
            if (groupValue.valid() == handValue.valid()) {
                return fail(value, path,
                            std::string("needs exactly one of group, hand (found ") +
                                (groupValue.valid() ? "both" : "neither") + ")");
            }
            if (!integerMember(value, "tick", path, order.tick)) {
                return false;
            }
            if (groupValue.valid()) {
                if (!stringMember(value, "group", path, order.group) ||
                    !checkId(groupValue, memberPath(path, "group"), order.group, {IdKind::Group})) {
                    return false;
                }
            } else if (!optionalInteger(value, "hand", path, order.hand, std::uint8_t{0},
                                        std::uint8_t{255})) {
                return false;
            }
            if (!m_file.orders.empty() && order.tick < m_file.orders.back().tick) {
                return fail(value.find("tick"), memberPath(path, "tick"),
                            "ticks must not decrease (the previous order is at tick " +
                                std::to_string(m_file.orders.back().tick) + ")");
            }
            std::size_t kindIndex = kKindKeys.size();
            std::size_t kindCount = 0;
            for (std::size_t i = 0; i < kKindKeys.size(); ++i) {
                if (value.find(kKindKeys[i]).valid()) {
                    kindIndex = i;
                    ++kindCount;
                }
            }
            if (kindCount != 1) {
                return fail(value, path,
                            "needs exactly one of walk, halt, formation, attackUnit, attackHouse, storm, "
                            "feed, housePlan, "
                            "fieldPlan, removeHousePlan, removeFieldPlan, repair, demolish, schoolEnqueue, "
                            "schoolRemove, schoolMove, equip, rallyPoint, setMarketWares, setMarketAmount, "
                            "setDeliveryMode, setHouseAccept, setRecruitAccept, setWareDistribution, "
                            "setClosedForWorker, setHouseTakeOut, setWoodcutterMode (found " +
                                std::to_string(kindCount) + ")");
            }
            const JsonValue body = value.find(kKindKeys[kindIndex]);
            const std::string bodyPath = memberPath(path, kKindKeys[kindIndex]);
            if ((kindIndex >= kFirstHandKind) != handValue.valid()) {
                return fail(body, bodyPath,
                            kindIndex >= kFirstHandKind ? "a plan order is given with hand, not group"
                                                        : "a group order is given with group, not hand");
            }
            order.kind = static_cast<ScenarioOrderKind>(kindIndex);
            if (const JsonValue facing = value.find("facing"); facing.valid()) {
                UnitDirection direction = UnitDirection::N;
                if (order.kind != ScenarioOrderKind::Walk) {
                    return fail(facing, memberPath(path, "facing"), "only a walk order has a facing");
                }
                if (!readName(facing, memberPath(path, "facing"), kFacingNames, direction, m_error)) {
                    return false;
                }
                order.facing = direction;
            }
            switch (order.kind) {
            case ScenarioOrderKind::Walk:
                if (!point(body, bodyPath, order.walkTo)) {
                    return false;
                }
                break;
            case ScenarioOrderKind::Halt:
            case ScenarioOrderKind::Storm:
            case ScenarioOrderKind::Feed: {
                bool flag = false;
                if (!readBool(body, bodyPath, flag, m_error)) {
                    return false;
                }
                if (!flag) {
                    return fail(body, bodyPath, "must be true; leave the order out instead");
                }
                break;
            }
            case ScenarioOrderKind::Formation:
                if (!isObject(body, bodyPath) || !keys(body, bodyPath, {"turn", "rows"})) {
                    return false;
                }
                if (const JsonValue turn = body.find("turn");
                    turn.valid() && !integer(turn, memberPath(bodyPath, "turn"), order.turn,
                                             std::int8_t{-127}, std::int8_t{127})) {
                    return false;
                }
                if (const JsonValue rows = body.find("rows");
                    rows.valid() && !integer(rows, memberPath(bodyPath, "rows"), order.rows,
                                             std::int16_t{-32767}, std::int16_t{32767})) {
                    return false;
                }
                break;
            case ScenarioOrderKind::AttackUnit:
            case ScenarioOrderKind::AttackHouse: {
                std::string_view target;
                const bool house = order.kind == ScenarioOrderKind::AttackHouse;
                if (!readString(body, bodyPath, target, m_error)) {
                    return false;
                }
                order.target = std::string(target);
                if (!checkId(body, bodyPath, order.target,
                             house ? std::initializer_list<IdKind>{IdKind::House}
                                   : std::initializer_list<IdKind>{IdKind::Unit, IdKind::Group})) {
                    return false;
                }
                break;
            }
            case ScenarioOrderKind::PlaceHousePlan:
            case ScenarioOrderKind::AddFieldPlan:
            case ScenarioOrderKind::RemoveHousePlan:
            case ScenarioOrderKind::RemoveFieldPlan:
            case ScenarioOrderKind::Repair:
            case ScenarioOrderKind::Demolish: {
                if (!isObject(body, bodyPath)) {
                    return false;
                }
                JsonValue member;
                if (order.kind == ScenarioOrderKind::Repair || order.kind == ScenarioOrderKind::Demolish) {
                    const bool repair = order.kind == ScenarioOrderKind::Repair;
                    if (!keys(body, bodyPath,
                              repair ? std::initializer_list<std::string_view>{"house", "on"}
                                     : std::initializer_list<std::string_view>{"house"}) ||
                        !stringMember(body, "house", bodyPath, order.target) ||
                        !checkId(body.find("house"), memberPath(bodyPath, "house"), order.target,
                                 {IdKind::House})) {
                        return false;
                    }
                    if (repair && (!required(body, "on", bodyPath, member) ||
                                   !readBool(member, memberPath(bodyPath, "on"), order.on, m_error))) {
                        return false;
                    }
                    break;
                }
                const bool house = order.kind == ScenarioOrderKind::PlaceHousePlan;
                const bool field = order.kind == ScenarioOrderKind::AddFieldPlan;
                if (!keys(body, bodyPath,
                          house   ? std::initializer_list<std::string_view>{"type", "at"}
                          : field ? std::initializer_list<std::string_view>{"kind", "at"}
                                  : std::initializer_list<std::string_view>{"at"})) {
                    return false;
                }
                if (house && !stringMember(body, "type", bodyPath, order.houseType)) {
                    return false;
                }
                if (field &&
                    (!required(body, "kind", bodyPath, member) ||
                     !readName(member, memberPath(bodyPath, "kind"), kFieldNames, order.field, m_error))) {
                    return false;
                }
                if (!required(body, "at", bodyPath, member) ||
                    !point(member, memberPath(bodyPath, "at"), order.at)) {
                    return false;
                }
                break;
            }
            case ScenarioOrderKind::SchoolEnqueue:
            case ScenarioOrderKind::SchoolRemove:
            case ScenarioOrderKind::SchoolMove: {
                const bool enqueue = order.kind == ScenarioOrderKind::SchoolEnqueue;
                const bool remove = order.kind == ScenarioOrderKind::SchoolRemove;
                if (!isObject(body, bodyPath) ||
                    !keys(body, bodyPath,
                          enqueue
                              ? std::initializer_list<std::string_view>{"house", "type", "count", "moveTo"}
                          : remove ? std::initializer_list<std::string_view>{"house", "slot", "following"}
                                   : std::initializer_list<std::string_view>{"house", "from", "to"}) ||
                    !stringMember(body, "house", bodyPath, order.target) ||
                    !checkId(body.find("house"), memberPath(bodyPath, "house"), order.target,
                             {IdKind::House})) {
                    return false;
                }
                if (enqueue) {
                    if (!stringMember(body, "type", bodyPath, order.unitType) ||
                        !integerMember(body, "count", bodyPath, order.count, std::uint8_t{1},
                                       std::uint8_t{6}) ||
                        !optionalInteger(body, "moveTo", bodyPath, order.moveTo, std::uint8_t{0},
                                         std::uint8_t{1})) {
                        return false;
                    }
                    if (order.moveTo && order.count != 1) {
                        return fail(body.find("moveTo"), memberPath(bodyPath, "moveTo"), "needs count 1");
                    }
                } else if (remove) {
                    JsonValue member;
                    if (!required(body, "slot", bodyPath, member) ||
                        !integer(member, memberPath(bodyPath, "slot"), order.slot, std::uint8_t{0},
                                 std::uint8_t{5})) {
                        return false;
                    }
                    if (const JsonValue flag = body.find("following");
                        flag.valid() &&
                        !readBool(flag, memberPath(bodyPath, "following"), order.following, m_error)) {
                        return false;
                    }
                } else {
                    JsonValue from;
                    JsonValue to;
                    if (!required(body, "from", bodyPath, from) ||
                        !integer(from, memberPath(bodyPath, "from"), order.from, std::uint8_t{1},
                                 std::uint8_t{5}) ||
                        !required(body, "to", bodyPath, to) ||
                        !integer(to, memberPath(bodyPath, "to"), order.to, std::uint8_t{0},
                                 std::uint8_t{4})) {
                        return false;
                    }
                    if (order.to >= order.from) {
                        return fail(to, memberPath(bodyPath, "to"), "must be below from");
                    }
                }
                break;
            }
            case ScenarioOrderKind::RallyPoint: {
                if (!isObject(body, bodyPath) || !keys(body, bodyPath, {"house", "at"}) ||
                    !stringMember(body, "house", bodyPath, order.target) ||
                    !checkId(body.find("house"), memberPath(bodyPath, "house"), order.target,
                             {IdKind::House})) {
                    return false;
                }
                JsonValue at;
                if (!required(body, "at", bodyPath, at) || !point(at, memberPath(bodyPath, "at"), order.at)) {
                    return false;
                }
                break;
            }
            case ScenarioOrderKind::EquipWarriors: {
                if (!isObject(body, bodyPath) || !keys(body, bodyPath, {"house", "type", "count"}) ||
                    !stringMember(body, "house", bodyPath, order.target) ||
                    !checkId(body.find("house"), memberPath(bodyPath, "house"), order.target,
                             {IdKind::House}) ||
                    !stringMember(body, "type", bodyPath, order.unitType) ||
                    !integerMember(body, "count", bodyPath, order.count, std::uint8_t{1},
                                   std::uint8_t{100})) {
                    return false;
                }
                break;
            }
            case ScenarioOrderKind::SetMarketWares: {
                std::optional<std::string> from;
                std::optional<std::string> to;
                if (!isObject(body, bodyPath) || !keys(body, bodyPath, {"house", "from", "to"}) ||
                    !stringMember(body, "house", bodyPath, order.target) ||
                    !checkId(body.find("house"), memberPath(bodyPath, "house"), order.target,
                             {IdKind::House}) ||
                    !optionalString(body, "from", bodyPath, from) ||
                    !optionalString(body, "to", bodyPath, to)) {
                    return false;
                }
                if (!from && !to) {
                    return fail(body, bodyPath, "needs from, to or both");
                }
                if (from && to && *from == *to) {
                    return fail(body.find("to"), memberPath(bodyPath, "to"), "must differ from from");
                }
                order.fromWare = from.value_or("");
                order.toWare = to.value_or("");
                break;
            }
            case ScenarioOrderKind::SetMarketAmount: {
                if (!isObject(body, bodyPath) || !keys(body, bodyPath, {"house", "delta"}) ||
                    !stringMember(body, "house", bodyPath, order.target) ||
                    !checkId(body.find("house"), memberPath(bodyPath, "house"), order.target,
                             {IdKind::House}) ||
                    !integerMember(body, "delta", bodyPath, order.delta, std::int16_t{-999},
                                   std::int16_t{999})) {
                    return false;
                }
                break;
            }
            case ScenarioOrderKind::SetDeliveryMode: {
                static constexpr std::array<std::string_view, 3> kModeNames{"delivery", "closed", "takeOut"};
                JsonValue modeValue;
                if (!isObject(body, bodyPath) || !keys(body, bodyPath, {"house", "mode"}) ||
                    !stringMember(body, "house", bodyPath, order.target) ||
                    !checkId(body.find("house"), memberPath(bodyPath, "house"), order.target,
                             {IdKind::House}) ||
                    !required(body, "mode", bodyPath, modeValue) ||
                    !readName(modeValue, memberPath(bodyPath, "mode"), kModeNames, order.mode, m_error)) {
                    return false;
                }
                break;
            }
            case ScenarioOrderKind::SetWoodcutterMode: {
                static constexpr std::array<std::string_view, 3> kModeNames{"plantAndFell", "fellOnly",
                                                                            "plantOnly"};
                JsonValue modeValue;
                if (!isObject(body, bodyPath) || !keys(body, bodyPath, {"house", "mode"}) ||
                    !stringMember(body, "house", bodyPath, order.target) ||
                    !checkId(body.find("house"), memberPath(bodyPath, "house"), order.target,
                             {IdKind::House}) ||
                    !required(body, "mode", bodyPath, modeValue) ||
                    !readName(modeValue, memberPath(bodyPath, "mode"), kModeNames, order.woodcutterMode,
                              m_error)) {
                    return false;
                }
                break;
            }
            case ScenarioOrderKind::SetHouseAccept: {
                JsonValue acceptValue;
                std::optional<bool> all;
                if (!isObject(body, bodyPath) || !keys(body, bodyPath, {"house", "ware", "accept", "all"}) ||
                    !stringMember(body, "house", bodyPath, order.target) ||
                    !checkId(body.find("house"), memberPath(bodyPath, "house"), order.target,
                             {IdKind::House}) ||
                    !stringMember(body, "ware", bodyPath, order.fromWare) ||
                    !required(body, "accept", bodyPath, acceptValue) ||
                    !readBool(acceptValue, memberPath(bodyPath, "accept"), order.accept, m_error) ||
                    !optionalBool(body, "all", bodyPath, all)) {
                    return false;
                }
                order.all = all.value_or(false);
                break;
            }
            case ScenarioOrderKind::SetHouseTakeOut: {
                JsonValue allowValue;
                std::optional<bool> all;
                if (!isObject(body, bodyPath) || !keys(body, bodyPath, {"house", "ware", "allow", "all"}) ||
                    !stringMember(body, "house", bodyPath, order.target) ||
                    !checkId(body.find("house"), memberPath(bodyPath, "house"), order.target,
                             {IdKind::House}) ||
                    !stringMember(body, "ware", bodyPath, order.fromWare) ||
                    !required(body, "allow", bodyPath, allowValue) ||
                    !readBool(allowValue, memberPath(bodyPath, "allow"), order.allow, m_error) ||
                    !optionalBool(body, "all", bodyPath, all)) {
                    return false;
                }
                order.all = all.value_or(false);
                break;
            }
            case ScenarioOrderKind::SetRecruitAccept: {
                JsonValue acceptValue;
                if (!isObject(body, bodyPath) || !keys(body, bodyPath, {"house", "accept"}) ||
                    !stringMember(body, "house", bodyPath, order.target) ||
                    !checkId(body.find("house"), memberPath(bodyPath, "house"), order.target,
                             {IdKind::House}) ||
                    !required(body, "accept", bodyPath, acceptValue) ||
                    !readBool(acceptValue, memberPath(bodyPath, "accept"), order.accept, m_error)) {
                    return false;
                }
                break;
            }
            case ScenarioOrderKind::SetClosedForWorker: {
                if (!isObject(body, bodyPath) || !keys(body, bodyPath, {"house"}) ||
                    !stringMember(body, "house", bodyPath, order.target) ||
                    !checkId(body.find("house"), memberPath(bodyPath, "house"), order.target,
                             {IdKind::House})) {
                    return false;
                }
                break;
            }
            case ScenarioOrderKind::SetWareDistribution: {
                if (!isObject(body, bodyPath) || !keys(body, bodyPath, {"ware", "house", "value"}) ||
                    !stringMember(body, "ware", bodyPath, order.fromWare) ||
                    !stringMember(body, "house", bodyPath, order.houseType) ||
                    !integerMember(body, "value", bodyPath, order.value, std::uint8_t{0},
                                   std::uint8_t{255})) {
                    return false;
                }
                break;
            }
            }
            m_file.orders.push_back(std::move(order));
            return true;
        }

        // Exactly one of `names` is a key of `object`; `index` is which.
        bool Parser::oneOf(const JsonValue& object, const std::string& path,
                           std::span<const std::string_view> names, std::size_t& index) {
            std::size_t count = 0;
            for (std::size_t i = 0; i < names.size(); ++i) {
                if (object.find(names[i]).valid()) {
                    index = i;
                    ++count;
                }
            }
            if (count == 1) {
                return true;
            }
            std::string list;
            for (const std::string_view name : names) {
                list += (list.empty() ? "" : ", ") + std::string(name);
            }
            return fail(object, path,
                        "needs exactly one of " + list + " (found " + std::to_string(count) + ")");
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

        // "none", "<resource>:<stage>" (stage 0..5) or "<resource>:exhausted" (iron and gold).
        bool Parser::optionalDeposit(const JsonValue& object, const std::string& path,
                                     std::optional<ScenarioDepositExpect>& out) {
            static constexpr std::array<std::string_view, 4> kResources{"stone", "coal", "iron", "gold"};
            const JsonValue value = object.find("deposit");
            if (!value.valid()) {
                return true;
            }
            const std::string where = memberPath(path, "deposit");
            std::string_view text;
            if (!readString(value, where, text, m_error)) {
                return false;
            }
            ScenarioDepositExpect parsed;
            if (text != "none") {
                const std::size_t colon = text.find(':');
                const std::string_view name = text.substr(0, colon);
                const std::string_view stage = colon == std::string_view::npos ? "" : text.substr(colon + 1);
                const auto resource = std::ranges::find(kResources, name);
                const bool exhausted = stage == "exhausted";
                const bool digit = stage.size() == 1 && stage[0] >= '0' && stage[0] <= '5';
                const auto index = static_cast<std::size_t>(resource - kResources.begin());
                const bool metal = index == static_cast<std::size_t>(DepositResource::Iron) ||
                                   index == static_cast<std::size_t>(DepositResource::Gold);
                if (resource == kResources.end() || (!digit && !(exhausted && metal))) {
                    return fail(value, where,
                                "expected none, <resource>:<stage 0-5> or iron|gold:exhausted, got '" +
                                    std::string(text) + "'");
                }
                parsed.none = false;
                parsed.deposit.resource = static_cast<DepositResource>(index);
                parsed.deposit.exhausted = exhausted;
                parsed.deposit.stage =
                    exhausted ? std::uint8_t{0} : static_cast<std::uint8_t>(stage[0] - '0');
            }
            out = parsed;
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

        bool Parser::rect(const JsonValue& value, const std::string& path, ScenarioRect& out) {

            std::vector<JsonValue> parts;
            if (!readArray(value, path, parts, m_error)) {
                return false;
            }
            if (parts.size() != 4) {
                return fail(value, path, "must be [x0, y0, x1, y1]");
            }
            constexpr std::uint16_t kMax = 65535;
            if (!integer(parts[0], indexPath(path, 0), out.x0, std::uint16_t{0}, kMax) ||
                !integer(parts[1], indexPath(path, 1), out.y0, std::uint16_t{0}, kMax) ||
                !integer(parts[2], indexPath(path, 2), out.x1, std::uint16_t{0}, kMax) ||
                !integer(parts[3], indexPath(path, 3), out.y1, std::uint16_t{0}, kMax)) {
                return false;
            }
            if (out.x0 > out.x1 || out.y0 > out.y1) {
                return fail(value, path, "must have x0 <= x1 and y0 <= y1");
            }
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

        bool Parser::statCounts(const JsonValue& value, const std::string& path, bool houses,
                                std::vector<ScenarioStatCount>& out) {
            if (!isObject(value, path)) {
                return false;
            }
            for (const JsonMember& member : value.members()) {
                const std::string memberText = memberPath(path, member.key);
                ScenarioStatCount entry;
                entry.type = std::string(member.key);
                constexpr std::uint16_t kMax = 65535;
                const bool ok =
                    isObject(member.value, memberText) &&
                    (houses ? keys(member.value, memberText, {"quantity", "wip", "open"})
                            : keys(member.value, memberText, {"quantity", "training"})) &&
                    optionalInteger(member.value, "quantity", memberText, entry.quantity, std::uint16_t{0},
                                    kMax) &&
                    optionalInteger(member.value, "wip", memberText, entry.wip, std::uint16_t{0}, kMax) &&
                    optionalInteger(member.value, "open", memberText, entry.open, std::uint16_t{0}, kMax) &&
                    optionalInteger(member.value, "training", memberText, entry.training, std::uint16_t{0},
                                    kMax);
                if (!ok) {
                    return false;
                }
                if (!entry.quantity && !entry.wip && !entry.open && !entry.training) {
                    return fail(member.value, memberText, "needs at least one counter");
                }
                out.push_back(std::move(entry));
            }
            if (out.empty()) {
                return fail(value, path, "must not be empty");
            }
            return true;
        }

        bool Parser::distance(const JsonValue& value, const std::string& path, ScenarioDistance& out) {
            static constexpr std::array<std::string_view, 2> kTargetKeys{"house", "tile"};
            constexpr std::uint32_t kMax = 1'000'000; // 10000 tiles; far above any map, squares fit 64 bits
            std::size_t target = 0;
            if (!isObject(value, path) || !keys(value, path, {"house", "tile", "min100", "max100"}) ||
                !oneOf(value, path, kTargetKeys, target)) {
                return false;
            }
            const JsonValue body = value.find(kTargetKeys[target]);
            const std::string bodyPath = memberPath(path, kTargetKeys[target]);
            if (target == 0) {
                std::string_view id;
                if (!readString(body, bodyPath, id, m_error)) {
                    return false;
                }
                out.house = std::string(id);
                if (!checkId(body, bodyPath, out.house, {IdKind::House})) {
                    return false;
                }
            } else if (!point(body, bodyPath, out.tile)) {
                return false;
            }
            if (!optionalInteger(value, "min100", path, out.min100, std::uint32_t{0}, kMax) ||
                !optionalInteger(value, "max100", path, out.max100, std::uint32_t{0}, kMax)) {
                return false;
            }
            if (!out.min100 && !out.max100) {
                return fail(value, path, "needs min100, max100 or both");
            }
            if (out.min100 && out.max100 && *out.min100 > *out.max100) {
                return fail(value, path, "min100 must not exceed max100");
            }
            return true;
        }

        bool Parser::readTime(const JsonValue& value, const std::string& path, ScenarioExpect& out) {
            static constexpr std::array<std::string_view, 3> kTimeKeys{"at", "by", "during"};
            std::size_t kind = 0;
            if (!oneOf(value, path, kTimeKeys, kind)) {
                return false;
            }
            const JsonValue body = value.find(kTimeKeys[kind]);
            const std::string bodyPath = memberPath(path, kTimeKeys[kind]);
            out.time = static_cast<ScenarioTimeKind>(kind);
            if (out.time != ScenarioTimeKind::During) {
                if (!integer(body, bodyPath, out.tick, std::uint32_t{0},
                             std::numeric_limits<std::uint32_t>::max())) {
                    return false;
                }
                out.lastTick = out.tick;
                return true;
            }
            std::vector<JsonValue> parts;
            if (!readArray(body, bodyPath, parts, m_error)) {
                return false;
            }
            if (parts.size() != 2) {
                return fail(body, bodyPath, "must be [first tick, last tick]");
            }
            if (!integer(parts[0], indexPath(bodyPath, 0), out.tick, std::uint32_t{0},
                         std::numeric_limits<std::uint32_t>::max()) ||
                !integer(parts[1], indexPath(bodyPath, 1), out.lastTick, std::uint32_t{0},
                         std::numeric_limits<std::uint32_t>::max())) {
                return false;
            }
            if (out.tick > out.lastTick) {
                return fail(body, bodyPath, "the first tick must not be after the last tick");
            }
            return true;
        }

        bool Parser::readExpect(const JsonValue& value, const std::string& path) {
            static constexpr std::array<std::string_view, 8> kSubjectKeys{"group", "unit",  "house",  "area",
                                                                          "tile",  "units", "groups", "hand"};
            // The conditions of each subject kind; every other condition key is an error for it.
            static constexpr std::array<std::string_view, 12> kGroupConditions{
                "alive",    "aliveMin",   "aliveMax",       "orderDone",    "onSlots",      "inside",
                "distance", "movedSince", "projectilesMin", "conditionMin", "conditionMax", "foodRequested"};
            static constexpr std::array<std::string_view, 12> kUnitConditions{
                "alive",        "onTile",       "inside",   "insideHouse", "fishCount", "condition",
                "conditionMin", "conditionMax", "eatingIn", "carrying",    "thought",   "hasHome"};
            // `owner` and `in` narrow the count, `min` and `max` bound it.
            static constexpr std::array<std::string_view, 7> kCountConditions{
                "owner", "in", "min", "max", "conditionMin", "conditionMax", "thought"};
            static constexpr std::array<std::string_view, 22> kHouseConditions{
                "destroyed", "exhausted", "damageAtLeast", "damageAtMost",  "outputMin",   "outputMax",
                "inputMin",  "inputMax",  "beastAges",     "schoolQueue",   "training",    "recruits",
                "eaters",    "marketIn",  "marketOut",     "deliveryMode",  "pendingMode", "closedForWorker",
                "hasWorker", "workState", "noTakeOut",     "woodcutterMode"};
            static constexpr std::array<std::string_view, 4> kAreaConditions{"treesMin", "treesMax",
                                                                             "saplingsMin", "saplingsMax"};
            static constexpr std::array<std::string_view, 14> kTileConditions{
                "deposit", "kind",       "overlay",     "lock",        "field",     "fieldStage", "fieldAge",
                "object",  "houseState", "progressMin", "progressMax", "healthMin", "healthMax",  "plan"};
            static constexpr std::array<std::string_view, 2> kHandConditions{"statsHouses", "statsUnits"};
            static constexpr std::array<std::string_view, 66> kAllConditions{"condition",
                                                                             "conditionMin",
                                                                             "conditionMax",
                                                                             "owner",
                                                                             "in",
                                                                             "min",
                                                                             "max",
                                                                             "deposit",
                                                                             "kind",
                                                                             "alive",
                                                                             "aliveMin",
                                                                             "aliveMax",
                                                                             "orderDone",
                                                                             "onSlots",
                                                                             "inside",
                                                                             "distance",
                                                                             "movedSince",
                                                                             "projectilesMin",
                                                                             "onTile",
                                                                             "insideHouse",
                                                                             "destroyed",
                                                                             "exhausted",
                                                                             "damageAtLeast",
                                                                             "damageAtMost",
                                                                             "outputMin",
                                                                             "outputMax",
                                                                             "inputMin",
                                                                             "inputMax",
                                                                             "treesMin",
                                                                             "treesMax",
                                                                             "saplingsMin",
                                                                             "saplingsMax",
                                                                             "overlay",
                                                                             "lock",
                                                                             "field",
                                                                             "fieldStage",
                                                                             "fieldAge",
                                                                             "object",
                                                                             "houseState",
                                                                             "progressMin",
                                                                             "progressMax",
                                                                             "healthMin",
                                                                             "healthMax",
                                                                             "plan",
                                                                             "fishCount",
                                                                             "beastAges",
                                                                             "schoolQueue",
                                                                             "training",
                                                                             "recruits",
                                                                             "eaters",
                                                                             "eatingIn",
                                                                             "foodRequested",
                                                                             "carrying",
                                                                             "thought",
                                                                             "marketIn",
                                                                             "marketOut",
                                                                             "deliveryMode",
                                                                             "pendingMode",
                                                                             "statsHouses",
                                                                             "statsUnits",
                                                                             "hasHome",
                                                                             "closedForWorker",
                                                                             "hasWorker",
                                                                             "workState",
                                                                             "noTakeOut",
                                                                             "woodcutterMode"};
            // The names of the tile values, indexed by the enum value.
            static constexpr std::array<std::string_view, 7> kOverlayNames{"none", "dig1", "dig2",    "dig3",
                                                                           "dig4", "road", "wineSoil"};
            static constexpr std::array<std::string_view, 6> kLockNames{"none",   "house",    "fenced",
                                                                        "digged", "roadWork", "fieldWork"};
            static constexpr std::array<std::string_view, 3> kFieldNames{"none", "corn", "wine"};
            static constexpr std::array<std::string_view, 5> kHouseStateNames{"none", "fenced", "wood",
                                                                              "stone", "done"};
            static constexpr std::array<std::string_view, 5> kPlanNames{"none", "house", "road", "corn",
                                                                        "wine"};
            static constexpr std::array<std::string_view, 8> kExhaustionNames{
                "none", "noTrees", "stone", "coal", "iron", "gold", "fishTooFar", "cannotCatch"};
            static constexpr std::array<std::string_view, 3> kDeliveryModeNames{"delivery", "closed",
                                                                                "takeOut"};
            static constexpr std::array<std::string_view, 3> kWoodcutterModeNames{"plantAndFell", "fellOnly",
                                                                                  "plantOnly"};
            static constexpr std::array<std::string_view, 3> kWorkStateNames{"empty", "idle", "work"};
            static constexpr std::array<std::string_view, 8> kThoughtNames{"none",  "quest", "home", "build",
                                                                           "stone", "wood",  "eat",  "death"};

            if (!isObject(value, path) || !keys(value, path,
                                                {"at",
                                                 "by",
                                                 "during",
                                                 "group",
                                                 "unit",
                                                 "house",
                                                 "area",
                                                 "alive",
                                                 "aliveMin",
                                                 "aliveMax",
                                                 "orderDone",
                                                 "onSlots",
                                                 "inside",
                                                 "distance",
                                                 "movedSince",
                                                 "projectilesMin",
                                                 "onTile",
                                                 "insideHouse",
                                                 "fishCount",
                                                 "destroyed",
                                                 "exhausted",
                                                 "damageAtLeast",
                                                 "damageAtMost",
                                                 "outputMin",
                                                 "outputMax",
                                                 "inputMin",
                                                 "inputMax",
                                                 "treesMin",
                                                 "treesMax",
                                                 "saplingsMin",
                                                 "saplingsMax",
                                                 "tile",
                                                 "deposit",
                                                 "kind",
                                                 "overlay",
                                                 "lock",
                                                 "field",
                                                 "fieldStage",
                                                 "fieldAge",
                                                 "object",
                                                 "houseState",
                                                 "progressMin",
                                                 "progressMax",
                                                 "healthMin",
                                                 "healthMax",
                                                 "plan",
                                                 "beastAges",
                                                 "units",
                                                 "groups",
                                                 "condition",
                                                 "conditionMin",
                                                 "conditionMax",
                                                 "owner",
                                                 "in",
                                                 "min",
                                                 "max",
                                                 "schoolQueue",
                                                 "training",
                                                 "recruits",
                                                 "eaters",
                                                 "eatingIn",
                                                 "foodRequested",
                                                 "carrying",
                                                 "thought",
                                                 "marketIn",
                                                 "marketOut",
                                                 "deliveryMode",
                                                 "pendingMode",
                                                 "hand",
                                                 "statsHouses",
                                                 "statsUnits",
                                                 "hasHome",
                                                 "closedForWorker",
                                                 "hasWorker",
                                                 "workState",
                                                 "noTakeOut",
                                                 "woodcutterMode"})) {
                return false;
            }
            ScenarioExpect entry;
            std::size_t subject = 0;
            if (!readTime(value, path, entry) || !oneOf(value, path, kSubjectKeys, subject)) {
                return false;
            }
            entry.subject = static_cast<ScenarioSubjectKind>(subject);
            const std::string_view subjectKey = kSubjectKeys[subject];
            const JsonValue idValue = value.find(subjectKey);
            const std::string idPath = memberPath(path, subjectKey);
            if (entry.subject == ScenarioSubjectKind::Area) {
                // An area is named by its rectangle, not by an id.
                if (!rect(idValue, idPath, entry.area.rect)) {
                    return false;
                }
            } else if (entry.subject == ScenarioSubjectKind::Tile) {
                // A tile is named by its position; whether it lies on the map is checked with the entry.
                if (!point(idValue, idPath, entry.tile.tile)) {
                    return false;
                }
            } else if (entry.subject == ScenarioSubjectKind::Hand) {
                // A hand is named by its number; one beyond the world's players fails in the evaluator.
                if (!integer(idValue, idPath, entry.hand.hand, std::uint8_t{0}, std::uint8_t{255})) {
                    return false;
                }
            } else if (entry.subject == ScenarioSubjectKind::Units ||
                       entry.subject == ScenarioSubjectKind::Groups) {
                // A count is named by the unit type key; whether the type exists is checked in `game`.
                std::string_view type;
                if (!readString(idValue, idPath, type, m_error)) {
                    return false;
                }
                entry.count.type = std::string(type);
            } else {
                std::string_view id;
                if (!readString(idValue, idPath, id, m_error)) {
                    return false;
                }
                entry.id = std::string(id);
                if (!checkId(idValue, idPath, entry.id,
                             {subject == 0   ? IdKind::Group
                              : subject == 1 ? IdKind::Unit
                                             : IdKind::House})) {
                    return false;
                }
            }

            // Indexed like kSubjectKeys.
            const std::array<std::span<const std::string_view>, 8> conditionsOf{
                kGroupConditions, kUnitConditions,  kHouseConditions, kAreaConditions,
                kTileConditions,  kCountConditions, kCountConditions, kHandConditions};
            const std::span<const std::string_view> allowed = conditionsOf[subject];
            std::size_t conditions = 0;
            for (const std::string_view key : kAllConditions) {
                const JsonValue condition = value.find(key);
                if (!condition.valid()) {
                    continue;
                }
                if (std::ranges::find(allowed, key) == allowed.end()) {
                    return fail(condition, memberPath(path, key),
                                std::string("is not a condition of ") +
                                    (entry.subject == ScenarioSubjectKind::Area ? "an " : "a ") +
                                    std::string(subjectKey));
                }
                ++conditions;
            }
            if (conditions == 0) {
                return fail(value, path, "needs at least one condition");
            }

            constexpr std::uint16_t kMax = 65535;
            bool ok = true;
            switch (entry.subject) {
            case ScenarioSubjectKind::Group: {
                ScenarioGroupExpect& g = entry.group;
                ok = optionalInteger(value, "alive", path, g.alive, std::uint16_t{0}, kMax) &&
                     optionalInteger(value, "aliveMin", path, g.aliveMin, std::uint16_t{0}, kMax) &&
                     optionalInteger(value, "aliveMax", path, g.aliveMax, std::uint16_t{0}, kMax) &&
                     optionalBool(value, "orderDone", path, g.orderDone) &&
                     optionalBool(value, "onSlots", path, g.onSlots) &&
                     optionalInteger(value, "movedSince", path, g.movedSince, std::uint32_t{0},
                                     std::numeric_limits<std::uint32_t>::max()) &&
                     optionalInteger(value, "projectilesMin", path, g.projectilesMin, std::uint16_t{1},
                                     kMax) &&
                     optionalBool(value, "foodRequested", path, g.foodRequested) &&
                     optionalInteger(value, "conditionMin", path, g.conditionMin, std::int32_t{0},
                                     std::numeric_limits<std::int32_t>::max()) &&
                     optionalInteger(value, "conditionMax", path, g.conditionMax, std::int32_t{0},
                                     std::numeric_limits<std::int32_t>::max());
                if (ok && g.conditionMin && g.conditionMax && *g.conditionMin > *g.conditionMax) {
                    return fail(value.find("conditionMin"), memberPath(path, "conditionMin"),
                                "must not exceed conditionMax");
                }
                if (ok && g.movedSince && *g.movedSince > entry.lastTick) {
                    return fail(value.find("movedSince"), memberPath(path, "movedSince"),
                                "must not be after the last tick of the entry");
                }
                if (ok && g.alive && (g.aliveMin || g.aliveMax)) {
                    return fail(value.find("alive"), memberPath(path, "alive"),
                                "is the exact count; aliveMin and aliveMax cannot go with it");
                }
                if (ok && g.aliveMin && g.aliveMax && *g.aliveMin > *g.aliveMax) {
                    return fail(value.find("aliveMin"), memberPath(path, "aliveMin"),
                                "must not exceed aliveMax");
                }
                if (ok) {
                    if (const JsonValue inside = value.find("inside"); inside.valid()) {
                        ok = rect(inside, memberPath(path, "inside"), g.inside.emplace());
                    }
                }
                if (ok) {
                    if (const JsonValue dist = value.find("distance"); dist.valid()) {
                        ok = distance(dist, memberPath(path, "distance"), g.distance.emplace());
                    }
                }
                break;
            }
            case ScenarioSubjectKind::Unit: {
                ScenarioUnitExpect& u = entry.unit;
                ok = optionalBool(value, "alive", path, u.alive) &&
                     optionalBool(value, "insideHouse", path, u.insideHouse) &&
                     optionalBool(value, "hasHome", path, u.hasHome) &&
                     optionalName(value, "thought", path, kThoughtNames, u.thought) &&
                     optionalString(value, "eatingIn", path, u.eatingIn) &&
                     optionalString(value, "carrying", path, u.carrying) &&
                     optionalInteger(value, "fishCount", path, u.fishCount, std::uint8_t{1},
                                     std::uint8_t{255}) &&
                     optionalInteger(value, "condition", path, u.condition, std::int32_t{0},
                                     std::numeric_limits<std::int32_t>::max()) &&
                     optionalInteger(value, "conditionMin", path, u.conditionMin, std::int32_t{0},
                                     std::numeric_limits<std::int32_t>::max()) &&
                     optionalInteger(value, "conditionMax", path, u.conditionMax, std::int32_t{0},
                                     std::numeric_limits<std::int32_t>::max());
                if (ok && u.eatingIn &&
                    !checkId(value.find("eatingIn"), memberPath(path, "eatingIn"), *u.eatingIn,
                             {IdKind::House})) {
                    return false;
                }
                if (ok && u.condition && (u.conditionMin || u.conditionMax)) {
                    return fail(value.find("condition"), memberPath(path, "condition"),
                                "is the exact value; conditionMin and conditionMax cannot go with it");
                }
                if (ok && u.conditionMin && u.conditionMax && *u.conditionMin > *u.conditionMax) {
                    return fail(value.find("conditionMin"), memberPath(path, "conditionMin"),
                                "must not exceed conditionMax");
                }
                if (ok) {
                    if (const JsonValue tile = value.find("onTile"); tile.valid()) {
                        ok = point(tile, memberPath(path, "onTile"), u.onTile.emplace());
                    }
                }
                if (ok) {
                    if (const JsonValue inside = value.find("inside"); inside.valid()) {
                        ok = rect(inside, memberPath(path, "inside"), u.inside.emplace());
                    }
                }
                break;
            }
            case ScenarioSubjectKind::House: {
                ScenarioHouseExpect& h = entry.house;
                ok = optionalBool(value, "destroyed", path, h.destroyed) &&
                     optionalBool(value, "closedForWorker", path, h.closedForWorker) &&
                     optionalBool(value, "hasWorker", path, h.hasWorker) &&
                     optionalName(value, "workState", path, kWorkStateNames, h.workState) &&
                     optionalName(value, "exhausted", path, kExhaustionNames, h.exhausted) &&
                     optionalInteger(value, "damageAtLeast", path, h.damageAtLeast, std::int32_t{0},
                                     std::numeric_limits<std::int32_t>::max()) &&
                     optionalInteger(value, "damageAtMost", path, h.damageAtMost, std::int32_t{0},
                                     std::numeric_limits<std::int32_t>::max()) &&
                     optionalWareCounts(value, "outputMin", path, 0, h.outputMin) &&
                     optionalWareCounts(value, "outputMax", path, 0, h.outputMax) &&
                     optionalWareCounts(value, "inputMin", path, 0, h.inputMin) &&
                     optionalWareCounts(value, "inputMax", path, 0, h.inputMax) &&
                     optionalBeastAges(value, path, h.beastAges);
                if (ok) {
                    if (const JsonValue queue = value.find("schoolQueue"); queue.valid()) {
                        const std::string where = memberPath(path, "schoolQueue");
                        std::vector<JsonValue> parts;
                        ok = readArray(queue, where, parts, m_error);
                        if (ok && parts.size() > 5) {
                            return fail(queue, where, "has at most 5 waiting slots");
                        }
                        h.schoolQueue.emplace();
                        for (std::size_t i = 0; ok && i < parts.size(); ++i) {
                            std::string_view type;
                            ok = readString(parts[i], indexPath(where, i), type, m_error);
                            h.schoolQueue->emplace_back(type);
                        }
                    }
                }
                if (ok) {
                    if (const JsonValue list = value.find("noTakeOut"); list.valid()) {
                        const std::string where = memberPath(path, "noTakeOut");
                        std::vector<JsonValue> parts;
                        ok = readArray(list, where, parts, m_error);
                        h.noTakeOut.emplace();
                        for (std::size_t i = 0; ok && i < parts.size(); ++i) {
                            std::string_view ware;
                            ok = readString(parts[i], indexPath(where, i), ware, m_error);
                            h.noTakeOut->emplace_back(ware);
                        }
                    }
                }
                if (ok) {
                    if (const JsonValue training = value.find("training"); training.valid()) {
                        std::string_view type;
                        ok = readString(training, memberPath(path, "training"), type, m_error);
                        h.training = type == "none" ? std::string() : std::string(type);
                    }
                }
                ok = ok &&
                     optionalInteger(value, "recruits", path, h.recruits, std::uint16_t{0},
                                     std::uint16_t{65535}) &&
                     optionalInteger(value, "eaters", path, h.eaters, std::uint8_t{0}, std::uint8_t{255}) &&
                     optionalWareCounts(value, "marketIn", path, 0, h.marketIn) &&
                     optionalWareCounts(value, "marketOut", path, 0, h.marketOut) &&
                     optionalName(value, "deliveryMode", path, kDeliveryModeNames, h.deliveryMode) &&
                     optionalName(value, "pendingMode", path, kDeliveryModeNames, h.pendingMode) &&
                     optionalName(value, "woodcutterMode", path, kWoodcutterModeNames, h.woodcutterMode);
                if (ok && h.damageAtLeast && h.damageAtMost && *h.damageAtLeast > *h.damageAtMost) {
                    return fail(value.find("damageAtLeast"), memberPath(path, "damageAtLeast"),
                                "must not exceed damageAtMost");
                }
                break;
            }
            case ScenarioSubjectKind::Area: {
                ScenarioAreaExpect& a = entry.area;
                constexpr std::uint32_t kMaxCount = std::numeric_limits<std::uint32_t>::max();
                ok =
                    optionalInteger(value, "treesMin", path, a.treesMin, std::uint32_t{0}, kMaxCount) &&
                    optionalInteger(value, "treesMax", path, a.treesMax, std::uint32_t{0}, kMaxCount) &&
                    optionalInteger(value, "saplingsMin", path, a.saplingsMin, std::uint32_t{0}, kMaxCount) &&
                    optionalInteger(value, "saplingsMax", path, a.saplingsMax, std::uint32_t{0}, kMaxCount);
                if (ok && a.treesMin && a.treesMax && *a.treesMin > *a.treesMax) {
                    return fail(value.find("treesMin"), memberPath(path, "treesMin"),
                                "must not exceed treesMax");
                }
                if (ok && a.saplingsMin && a.saplingsMax && *a.saplingsMin > *a.saplingsMax) {
                    return fail(value.find("saplingsMin"), memberPath(path, "saplingsMin"),
                                "must not exceed saplingsMax");
                }
                break;
            }
            case ScenarioSubjectKind::Units:
            case ScenarioSubjectKind::Groups: {
                ScenarioCountExpect& c = entry.count;
                constexpr std::uint32_t kMaxCount = std::numeric_limits<std::uint32_t>::max();
                ok = optionalInteger(value, "owner", path, c.owner, std::uint8_t{0}, std::uint8_t{255}) &&
                     optionalInteger(value, "min", path, c.min, std::uint32_t{0}, kMaxCount) &&
                     optionalInteger(value, "max", path, c.max, std::uint32_t{0}, kMaxCount) &&
                     optionalInteger(value, "conditionMin", path, c.conditionMin, std::int32_t{0},
                                     std::numeric_limits<std::int32_t>::max()) &&
                     optionalInteger(value, "conditionMax", path, c.conditionMax, std::int32_t{0},
                                     std::numeric_limits<std::int32_t>::max()) &&
                     optionalName(value, "thought", path, kThoughtNames, c.thought);
                if (ok && c.conditionMin && c.conditionMax && *c.conditionMin > *c.conditionMax) {
                    return fail(value.find("conditionMin"), memberPath(path, "conditionMin"),
                                "must not exceed conditionMax");
                }
                if (ok) {
                    if (const JsonValue in = value.find("in"); in.valid()) {
                        ok = rect(in, memberPath(path, "in"), c.in.emplace());
                    }
                }
                if (ok && !c.min && !c.max) {
                    return fail(value, path, "needs min or max");
                }
                if (ok && c.min && c.max && *c.min > *c.max) {
                    return fail(value.find("min"), memberPath(path, "min"), "must not exceed max");
                }
                break;
            }
            case ScenarioSubjectKind::Hand: {
                if (const JsonValue houses = value.find("statsHouses"); houses.valid()) {
                    ok = statCounts(houses, memberPath(path, "statsHouses"), true, entry.hand.houses);
                }
                if (const JsonValue units = value.find("statsUnits"); ok && units.valid()) {
                    ok = statCounts(units, memberPath(path, "statsUnits"), false, entry.hand.units);
                }
                break;
            }
            case ScenarioSubjectKind::Tile: {
                ScenarioTileExpect& t = entry.tile;
                constexpr std::int32_t kMaxInt = std::numeric_limits<std::int32_t>::max();
                ok = optionalDeposit(value, path, t.deposit) && optionalString(value, "kind", path, t.kind) &&
                     optionalName(value, "overlay", path, kOverlayNames, t.overlay) &&
                     optionalName(value, "lock", path, kLockNames, t.lock) &&
                     optionalName(value, "field", path, kFieldNames, t.field) &&
                     optionalInteger(value, "fieldStage", path, t.fieldStage, std::uint8_t{0},
                                     std::uint8_t{255}) &&
                     optionalInteger(value, "fieldAge", path, t.fieldAge, std::uint8_t{0},
                                     std::uint8_t{255}) &&
                     optionalInteger(value, "object", path, t.object, std::uint8_t{0}, std::uint8_t{255}) &&
                     optionalName(value, "houseState", path, kHouseStateNames, t.houseState) &&
                     optionalInteger(value, "progressMin", path, t.progressMin, std::int32_t{0}, kMaxInt) &&
                     optionalInteger(value, "progressMax", path, t.progressMax, std::int32_t{0}, kMaxInt) &&
                     optionalInteger(value, "healthMin", path, t.healthMin, std::int32_t{0}, kMaxInt) &&
                     optionalInteger(value, "healthMax", path, t.healthMax, std::int32_t{0}, kMaxInt) &&
                     optionalName(value, "plan", path, kPlanNames, t.plan);
                if (ok && t.progressMin && t.progressMax && *t.progressMin > *t.progressMax) {
                    return fail(value.find("progressMin"), memberPath(path, "progressMin"),
                                "must not exceed progressMax");
                }
                if (ok && t.healthMin && t.healthMax && *t.healthMin > *t.healthMax) {
                    return fail(value.find("healthMin"), memberPath(path, "healthMin"),
                                "must not exceed healthMax");
                }
                break;
            }
            }
            if (!ok) {
                return false;
            }
            m_file.expect.push_back(std::move(entry));
            return true;
        }

        bool Parser::readChecks(const JsonValue& value) {
            const std::string path = "checks";
            ScenarioChecks& checks = m_file.checks;
            std::optional<bool> stall;
            if (!isObject(value, path) || !keys(value, path, {"stallTicks", "stall"}) ||
                !optionalInteger(value, "stallTicks", path, checks.stallTicks, std::uint32_t{1},
                                 std::numeric_limits<std::uint32_t>::max()) ||
                !optionalBool(value, "stall", path, stall)) {
                return false;
            }
            checks.stall = stall.value_or(true);
            if (!checks.stall && checks.stallTicks) {
                return fail(value.find("stallTicks"), memberPath(path, "stallTicks"),
                            "has no effect with stall false");
            }
            return true;
        }

        bool Parser::readPlacementEntry(const JsonValue& value, const std::string& path, IdKind kind) {
            if (!isObject(value, path)) {
                return false;
            }
            if (kind == IdKind::House) {
                static constexpr std::array<std::string_view, 3> kDeliveryModeNames{"delivery", "closed",
                                                                                    "takeOut"};
                ScenarioHouse house;
                if (!unsupported(value, path, {"construction"}) ||
                    !keys(value, path,
                          {"id", "type", "owner", "at", "wares", "beastAges", "recruits", "market",
                           "marketIn", "marketOut", "deliveryMode", "refuse", "refuseRecruits"}) ||
                    !placement(value, path, kind, house) ||
                    !optionalWareCounts(value, "wares", path, 1, house.wares) ||
                    !optionalBeastAges(value, path, house.beastAges) ||
                    !optionalInteger(value, "recruits", path, house.recruits, std::uint8_t{1},
                                     std::uint8_t{255}) ||
                    !optionalWareCounts(value, "marketIn", path, 1, house.marketIn) ||
                    !optionalWareCounts(value, "marketOut", path, 1, house.marketOut) ||
                    !optionalName(value, "deliveryMode", path, kDeliveryModeNames, house.deliveryMode)) {
                    return false;
                }
                if (const JsonValue refuse = value.find("refuse"); refuse.valid()) {
                    const std::string where = memberPath(path, "refuse");
                    std::vector<JsonValue> parts;
                    if (!readArray(refuse, where, parts, m_error)) {
                        return false;
                    }
                    if (parts.empty()) {
                        return fail(refuse, where, "must not be empty");
                    }
                    for (std::size_t i = 0; i < parts.size(); ++i) {
                        std::string_view ware;
                        if (!readString(parts[i], indexPath(where, i), ware, m_error)) {
                            return false;
                        }
                        house.refuse.emplace_back(ware);
                    }
                }
                std::optional<bool> refuseRecruits;
                if (!optionalBool(value, "refuseRecruits", path, refuseRecruits)) {
                    return false;
                }
                house.refuseRecruits = refuseRecruits.value_or(false);
                if (const JsonValue market = value.find("market"); market.valid()) {
                    const std::string where = memberPath(path, "market");
                    std::optional<std::string> from;
                    std::optional<std::string> to;
                    ScenarioMarket& trade = house.market.emplace();
                    if (!isObject(market, where) || !keys(market, where, {"from", "to", "amount"}) ||
                        !optionalString(market, "from", where, from) ||
                        !optionalString(market, "to", where, to)) {
                        return false;
                    }
                    std::optional<std::uint16_t> amount;
                    if (!optionalInteger(market, "amount", where, amount, std::uint16_t{0},
                                         std::uint16_t{999})) {
                        return false;
                    }
                    trade.from = from.value_or("");
                    trade.to = to.value_or("");
                    trade.amount = amount.value_or(0);
                }
                m_file.houses.push_back(std::move(house));
                return true;
            }
            ScenarioUnit item;
            if (!keys(value, path, {"id", "type", "owner", "at", "fishCount", "condition"}) ||
                !placement(value, path, kind, item) ||
                !optionalInteger(value, "fishCount", path, item.fishCount, std::uint8_t{1},
                                 std::uint8_t{255}) ||
                !optionalInteger(value, "condition", path, item.condition, std::int32_t{0},
                                 std::numeric_limits<std::int32_t>::max())) {
                return false;
            }
            m_file.units.push_back(std::move(item));
            return true;
        }

        bool Parser::readFieldSetup(const JsonValue& value, const std::string& path) {
            static constexpr std::array<std::string_view, 3> kFieldKinds{"none", "corn", "wine"};
            ScenarioFieldSetup field;
            JsonValue member;
            std::optional<bool> stubble;
            if (!isObject(value, path) || !keys(value, path, {"at", "kind", "age", "stubble"}) ||
                !required(value, "at", path, member) || !point(member, memberPath(path, "at"), field.at) ||
                !required(value, "kind", path, member) ||
                !readName(member, memberPath(path, "kind"), kFieldKinds, field.kind, m_error)) {
                return false;
            }
            if (field.kind == ScenarioField::None) {
                return fail(member, memberPath(path, "kind"), "must be \"corn\" or \"wine\"");
            }
            if (!integerMember(value, "age", path, field.age, std::uint8_t{0}, std::uint8_t{255}) ||
                !optionalBool(value, "stubble", path, stubble)) {
                return false;
            }
            field.stubble = stubble.value_or(false);
            m_file.fields.push_back(field);
            return true;
        }

        bool Parser::run(const JsonValue& root) {
            JsonValue terrainValue;
            int format = 0;
            if (!isObject(root, "the file") ||
                !keys(root, "",
                      {"format", "description", "seed", "localHand", "terrain", "roads", "fields", "players",
                       "houses", "units", "groups", "orders", "expect", "checks", "slow", "knownBug"}) ||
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
            if (const JsonValue checks = root.find("checks"); checks.valid() && !readChecks(checks)) {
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
