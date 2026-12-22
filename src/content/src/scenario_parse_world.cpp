#include "scenario_parse_internal.hpp"

#include <algorithm>
#include <limits>

namespace kr::content::scenario_parse {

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
            if (!integer(height, memberPath(path, "height"), number, std::uint8_t{0}, std::uint8_t{255})) {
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
                return fail(member.value, entryPath, "a legend symbol must be one visible ASCII character");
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
            !keys(value, path,
                  {"hand", "allyOf", "houseLock", "unitLock", "tradeLock", "unlockRule", "goals", "ai"}) ||
            !integerMember(value, "hand", path, player.hand)) {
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
        if (!readHouseLocks(value, path, player) || !readKeys(value, path, "unitLock", player.unitLock) ||
            !readKeys(value, path, "tradeLock", player.tradeLock) || !readUnlockRules(value, path, player) ||
            !readGoals(value, path, player) || !readAi(value, path, player)) {
            return false;
        }
        m_file.players.push_back(std::move(player));
        return true;
    }

    // "ai": {"startPosition": [x, y], "armyType", "noBuild", "character": {"troups": {"<group>":
    // {"groupSize", "unitsPerRow"}}, "equipRateIron", "equipRateLeather", "maxSoldiers"}, "defence": [{"at",
    // "facing", "group", "radius", "line"}], "attacks": [{"type", "target", "counter", "total", "troops":
    // {"<group>": n}, "takeAll", "position"}]}: the hand's SET_AI_* settings (ADR-0030).
    bool Parser::readAi(const JsonValue& value, const std::string& path, ScenarioPlayer& player) {
        static constexpr std::array<std::string_view, 4> kGroupNames{"melee", "antiHorse", "ranged",
                                                                     "mounted"};
        static constexpr std::array<std::string_view, 2> kLineNames{"front", "back"};
        static constexpr std::array<std::string_view, data::kAiAttackTypeCount> kAttackTypeNames{"once",
                                                                                                 "repeat"};
        static constexpr std::array<std::string_view, data::kAiAttackTargetCount> kAttackTargetNames{
            "unit", "houseFromGroup", "houseFromStart", "position"};
        static constexpr std::array<std::string_view, data::kAiArmyTypeCount> kArmyTypeNames{
            "ironThenLeather", "leather", "iron", "ironAndLeather"};
        const JsonValue ai = value.find("ai");
        if (!ai.valid()) {
            return true;
        }
        const std::string where = memberPath(path, "ai");
        data::AiSetup& setup = player.ai.emplace();
        std::optional<data::AiArmyType> armyType;
        std::optional<bool> noBuild;
        if (!isObject(ai, where) ||
            !keys(ai, where, {"startPosition", "armyType", "noBuild", "character", "defence", "attacks"}) ||
            !optionalName(ai, "armyType", where, kArmyTypeNames, armyType) ||
            !optionalBool(ai, "noBuild", where, noBuild)) {
            return false;
        }
        setup.armyType = armyType.value_or(setup.armyType);
        setup.noBuild = noBuild.value_or(setup.noBuild);
        if (const JsonValue start = ai.find("startPosition"); start.valid()) {
            ScenarioPoint at;
            if (!point(start, memberPath(where, "startPosition"), at)) {
                return false;
            }
            setup.startX = at.x;
            setup.startY = at.y;
        }
        if (const JsonValue character = ai.find("character"); character.valid()) {
            const std::string characterPath = memberPath(where, "character");
            std::optional<std::uint16_t> equipRateIron;
            std::optional<std::uint16_t> equipRateLeather;
            std::optional<std::int32_t> maxSoldiers;
            if (!isObject(character, characterPath) ||
                !keys(character, characterPath,
                      {"troups", "equipRateIron", "equipRateLeather", "maxSoldiers"}) ||
                !optionalInteger(character, "equipRateIron", characterPath, equipRateIron, std::uint16_t{0},
                                 std::numeric_limits<std::uint16_t>::max()) ||
                !optionalInteger(character, "equipRateLeather", characterPath, equipRateLeather,
                                 std::uint16_t{0}, std::numeric_limits<std::uint16_t>::max()) ||
                !optionalInteger(character, "maxSoldiers", characterPath, maxSoldiers, std::int32_t{-1},
                                 std::numeric_limits<std::int32_t>::max())) {
                return false;
            }
            setup.equipRateIron = equipRateIron.value_or(setup.equipRateIron);
            setup.equipRateLeather = equipRateLeather.value_or(setup.equipRateLeather);
            setup.maxSoldiers = maxSoldiers.value_or(setup.maxSoldiers);
            const JsonValue troups = character.find("troups");
            if (troups.valid() && !isObject(troups, memberPath(characterPath, "troups"))) {
                return false;
            }
            for (const JsonMember& member : troups.members()) { // none when "troups" is absent
                const std::string troupPath = memberPath(memberPath(characterPath, "troups"), member.key);
                const auto found = std::ranges::find(kGroupNames, member.key);
                if (found == kGroupNames.end()) {
                    return fail(member.value, troupPath, "unknown group type");
                }
                data::AiTroopParams& troop =
                    setup.troops[static_cast<std::size_t>(found - kGroupNames.begin())];
                if (!isObject(member.value, troupPath) ||
                    !keys(member.value, troupPath, {"groupSize", "unitsPerRow"}) ||
                    !integerMember(member.value, "groupSize", troupPath, troop.groupSize, std::uint16_t{1}) ||
                    !integerMember(member.value, "unitsPerRow", troupPath, troop.unitsPerRow,
                                   std::uint16_t{1}, std::uint16_t{255})) {
                    return false;
                }
            }
        }
        const bool defenceRead = each(ai, "defence", [&](const JsonValue& item, const std::string& itemName) {
            const std::string itemPath = memberPath(where, itemName);
            data::AiDefencePosition position;
            ScenarioPoint at;
            JsonValue member;
            data::UnitGroupType group{};
            std::optional<std::size_t> line;
            if (!isObject(item, itemPath) ||
                !keys(item, itemPath, {"at", "facing", "group", "radius", "line"}) ||
                !required(item, "at", itemPath, member) || !point(member, memberPath(itemPath, "at"), at) ||
                !required(item, "facing", itemPath, member) ||
                !readName(member, memberPath(itemPath, "facing"), kFacingNames, position.direction,
                          m_error) ||
                !required(item, "group", itemPath, member) ||
                !readName(member, memberPath(itemPath, "group"), kGroupNames, group, m_error) ||
                !integerMember(item, "radius", itemPath, position.radius) ||
                !optionalName(item, "line", itemPath, kLineNames, line)) {
                return false;
            }
            position.x = at.x;
            position.y = at.y;
            position.groupType = group;
            position.backLine = line.value_or(0) == 1;
            setup.defence.push_back(position);
            return true;
        });
        return defenceRead && each(ai, "attacks", [&](const JsonValue& item, const std::string& itemName) {
                   const std::string itemPath = memberPath(where, itemName);
                   data::AiAttack attack;
                   JsonValue member;
                   std::optional<std::uint32_t> counter;
                   std::optional<std::uint16_t> total;
                   std::optional<bool> takeAll;
                   if (!isObject(item, itemPath) ||
                       !keys(item, itemPath,
                             {"type", "counter", "total", "troops", "takeAll", "target", "position"}) ||
                       !required(item, "type", itemPath, member) ||
                       !readName(member, memberPath(itemPath, "type"), kAttackTypeNames, attack.type,
                                 m_error) ||
                       !required(item, "target", itemPath, member) ||
                       !readName(member, memberPath(itemPath, "target"), kAttackTargetNames, attack.target,
                                 m_error) ||
                       !optionalInteger(item, "counter", itemPath, counter, std::uint32_t{0},
                                        std::numeric_limits<std::uint32_t>::max()) ||
                       !optionalInteger(item, "total", itemPath, total, std::uint16_t{0},
                                        std::numeric_limits<std::uint16_t>::max()) ||
                       !optionalBool(item, "takeAll", itemPath, takeAll)) {
                       return false;
                   }
                   attack.counter = counter.value_or(0);
                   attack.total = total.value_or(0);
                   attack.takeAll = takeAll.value_or(false);
                   if (const JsonValue troops = item.find("troops"); troops.valid()) {
                       const std::string troopsPath = memberPath(itemPath, "troops");
                       if (!isObject(troops, troopsPath)) {
                           return false;
                       }
                       for (const JsonMember& entry : troops.members()) {
                           const auto found = std::ranges::find(kGroupNames, entry.key);
                           if (found == kGroupNames.end()) {
                               return fail(entry.value, memberPath(troopsPath, entry.key),
                                           "unknown group type");
                           }
                           if (!integer(
                                   entry.value, memberPath(troopsPath, entry.key),
                                   attack.groupAmounts[static_cast<std::size_t>(found - kGroupNames.begin())],
                                   std::uint16_t{0}, std::numeric_limits<std::uint16_t>::max())) {
                               return false;
                           }
                       }
                   }
                   const JsonValue position = item.find("position");
                   if (position.valid()) {
                       ScenarioPoint at;
                       if (!point(position, memberPath(itemPath, "position"), at)) {
                           return false;
                       }
                       attack.x = at.x;
                       attack.y = at.y;
                   }
                   if ((attack.target == data::AiAttackTarget::Position) != position.valid()) {
                       return fail(item, itemPath,
                                   "\"position\" is given exactly when the target is \"position\"");
                   }
                   setup.attacks.push_back(attack);
                   return true;
               });
    }

    // "goals": [{"kind": "victory" | "survive", "condition": n, "target": hand}]; the condition number is
    // checked when built.
    bool Parser::readGoals(const JsonValue& value, const std::string& path, ScenarioPlayer& player) {
        static constexpr std::array<std::string_view, 2> kKindNames{"victory", "survive"};
        const JsonValue goals = value.find("goals");
        if (!goals.valid()) {
            return true;
        }
        const std::string where = memberPath(path, "goals");
        std::vector<JsonValue> items;
        if (!readArray(goals, where, items, m_error)) {
            return false;
        }
        for (std::size_t i = 0; i < items.size(); ++i) {
            const std::string itemPath = indexPath(where, i);
            ScenarioGoal goal;
            JsonValue kind;
            if (!isObject(items[i], itemPath) || !keys(items[i], itemPath, {"kind", "condition", "target"}) ||
                !required(items[i], "kind", itemPath, kind) ||
                !readName(kind, memberPath(itemPath, "kind"), kKindNames, goal.kind, m_error) ||
                !integerMember(items[i], "condition", itemPath, goal.condition) ||
                !integerMember(items[i], "target", itemPath, goal.target)) {
                return false;
            }
            player.goals.push_back(goal);
        }
        return true;
    }

    // "houseLock": {"<house key>": "blocked" | "granted", "all": "granted"}; names are checked when built.
    bool Parser::readHouseLocks(const JsonValue& value, const std::string& path, ScenarioPlayer& player) {
        static constexpr std::array<std::string_view, 2> kModeNames{"blocked", "granted"};
        const JsonValue locks = value.find("houseLock");
        if (!locks.valid()) {
            return true;
        }
        const std::string where = memberPath(path, "houseLock");
        if (!isObject(locks, where)) {
            return false;
        }
        for (const JsonMember& member : locks.members()) {
            ScenarioHouseLock lock;
            lock.type = std::string(member.key);
            if (!readName(member.value, memberPath(where, member.key), kModeNames, lock.mode, m_error)) {
                return false;
            }
            if (lock.type == kAllHouses && lock.mode != ScenarioLockMode::Granted) {
                return fail(member.value, memberPath(where, member.key), "release-all can only be 'granted'");
            }
            player.houseLock.push_back(std::move(lock));
        }
        return true;
    }

    // "unitLock" and "tradeLock": ["<key>", ...]; names are checked when built.
    bool Parser::readKeys(const JsonValue& value, const std::string& path, std::string_view name,
                          std::vector<std::string>& out) {
        const JsonValue list = value.find(name);
        if (!list.valid()) {
            return true;
        }
        const std::string where = memberPath(path, name);
        std::vector<JsonValue> items;
        if (!readArray(list, where, items, m_error)) {
            return false;
        }
        for (std::size_t i = 0; i < items.size(); ++i) {
            const auto key = items[i].asString();
            if (!key) {
                return fail(items[i], indexPath(where, i), "must be a string");
            }
            out.emplace_back(*key);
        }
        return true;
    }

    // "unlockRule": [{"when": house key, "type": house key, "mode": "granted" | "default"}]
    bool Parser::readUnlockRules(const JsonValue& value, const std::string& path, ScenarioPlayer& player) {
        static constexpr std::array<std::string_view, 2> kModeNames{"default", "granted"};
        const JsonValue rules = value.find("unlockRule");
        if (!rules.valid()) {
            return true;
        }
        const std::string where = memberPath(path, "unlockRule");
        std::vector<JsonValue> items;
        if (!readArray(rules, where, items, m_error)) {
            return false;
        }
        for (std::size_t i = 0; i < items.size(); ++i) {
            const std::string itemPath = indexPath(where, i);
            ScenarioUnlockRule rule;
            JsonValue mode;
            if (!isObject(items[i], itemPath) || !keys(items[i], itemPath, {"when", "type", "mode"}) ||
                !stringMember(items[i], "when", itemPath, rule.when) ||
                !stringMember(items[i], "type", itemPath, rule.type) ||
                !required(items[i], "mode", itemPath, mode) ||
                !readName(mode, memberPath(itemPath, "mode"), kModeNames, rule.mode, m_error)) {
                return false;
            }
            player.unlockRule.push_back(std::move(rule));
        }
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
            !keys(value, path,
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
                            "needs one condition per member (count is " + std::to_string(group.count) + ")");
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

    bool Parser::readChecks(const JsonValue& value) {
        const std::string path = "checks";
        ScenarioChecks& checks = m_file.checks;
        std::optional<bool> stall;
        if (!isObject(value, path) || !keys(value, path, {"stallTicks", "stall", "maxStalls"}) ||
            !optionalInteger(value, "stallTicks", path, checks.stallTicks, std::uint32_t{1},
                             std::numeric_limits<std::uint32_t>::max()) ||
            !optionalBool(value, "stall", path, stall)) {
            return false;
        }
        if (const JsonValue limit = value.find("maxStalls"); limit.valid()) {
            const std::string where = memberPath(path, "maxStalls");
            ScenarioMaxStalls& maxStalls = checks.maxStalls.emplace();
            if (!isObject(limit, where) || !keys(limit, where, {"ticks", "count"})) {
                return false;
            }
            for (const char* key : {"ticks", "count"}) {
                if (!limit.find(key).valid()) {
                    return fail(limit, memberPath(where, key), "is required");
                }
            }
            if (!integer(limit.find("ticks"), memberPath(where, "ticks"), maxStalls.ticks, std::uint32_t{1},
                         std::numeric_limits<std::uint32_t>::max()) ||
                !integer(limit.find("count"), memberPath(where, "count"), maxStalls.count, std::uint32_t{0},
                         std::numeric_limits<std::uint32_t>::max())) {
                return false;
            }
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
                      {"id", "type", "owner", "at", "wares", "beastAges", "recruits", "market", "marketIn",
                       "marketOut", "deliveryMode", "refuse", "refuseRecruits"}) ||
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
                if (!optionalInteger(market, "amount", where, amount, std::uint16_t{0}, std::uint16_t{999})) {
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
        std::optional<std::string> inside;
        if (!keys(value, path, {"id", "type", "owner", "at", "fishCount", "condition", "insideHouse"}) ||
            !placement(value, path, kind, item) ||
            !optionalInteger(value, "fishCount", path, item.fishCount, std::uint8_t{1}, std::uint8_t{255}) ||
            !optionalInteger(value, "condition", path, item.condition, std::int32_t{0},
                             std::numeric_limits<std::int32_t>::max()) ||
            !optionalString(value, "insideHouse", path, inside) ||
            (inside && !checkId(value.find("insideHouse"), memberPath(path, "insideHouse"), *inside,
                                {IdKind::House}))) {
            return false;
        }
        item.insideHouse = inside.value_or("");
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

}
