#include "scenario_parse_internal.hpp"

#include <algorithm>
#include <limits>
#include <span>

namespace kr::content::scenario_parse {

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
        return fail(object, path, "needs exactly one of " + list + " (found " + std::to_string(count) + ")");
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
            parsed.deposit.stage = exhausted ? std::uint8_t{0} : static_cast<std::uint8_t>(stage[0] - '0');
        }
        out = parsed;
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
                optionalInteger(member.value, "training", memberText, entry.training, std::uint16_t{0}, kMax);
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
        static constexpr std::array<std::string_view, 5> kHouseStateNames{"none", "fenced", "wood", "stone",
                                                                          "done"};
        static constexpr std::array<std::string_view, 5> kPlanNames{"none", "house", "road", "corn", "wine"};
        static constexpr std::array<std::string_view, 8> kExhaustionNames{
            "none", "noTrees", "stone", "coal", "iron", "gold", "fishTooFar", "cannotCatch"};
        static constexpr std::array<std::string_view, 3> kDeliveryModeNames{"delivery", "closed", "takeOut"};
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
                 optionalInteger(value, "projectilesMin", path, g.projectilesMin, std::uint16_t{1}, kMax) &&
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
                return fail(value.find("aliveMin"), memberPath(path, "aliveMin"), "must not exceed aliveMax");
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
                 optionalInteger(value, "fishCount", path, u.fishCount, std::uint8_t{1}, std::uint8_t{255}) &&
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
            ok = optionalInteger(value, "treesMin", path, a.treesMin, std::uint32_t{0}, kMaxCount) &&
                 optionalInteger(value, "treesMax", path, a.treesMax, std::uint32_t{0}, kMaxCount) &&
                 optionalInteger(value, "saplingsMin", path, a.saplingsMin, std::uint32_t{0}, kMaxCount) &&
                 optionalInteger(value, "saplingsMax", path, a.saplingsMax, std::uint32_t{0}, kMaxCount);
            if (ok && a.treesMin && a.treesMax && *a.treesMin > *a.treesMax) {
                return fail(value.find("treesMin"), memberPath(path, "treesMin"), "must not exceed treesMax");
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
                 optionalInteger(value, "fieldAge", path, t.fieldAge, std::uint8_t{0}, std::uint8_t{255}) &&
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

}
