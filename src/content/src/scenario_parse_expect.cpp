#include "scenario_expect_table.hpp"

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
        // The keys the entry accepts: time, subject and every condition of the table.
        static const std::vector<std::string_view> kKeys = [] {
            std::vector<std::string_view> all{"at", "by", "during", "forHand"};
            all.insert(all.end(), kSubjectKeys.begin(), kSubjectKeys.end());
            for (const ExpectCondition& row : expectTable()) {
                all.push_back(row.key);
            }
            return all;
        }();

        if (!isObject(value, path) || !keys(value, path, kKeys)) {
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

        const unsigned subjectBit = 1U << subject;
        const std::span<const ExpectCondition> table = expectTable();
        std::size_t conditions = 0;
        for (const ExpectCondition& row : table) {
            const JsonValue condition = value.find(row.key);
            if (!condition.valid()) {
                continue;
            }
            if ((row.subjects & subjectBit) != 0) {
                ++conditions;
            } else if (std::ranges::none_of(table, [&](const ExpectCondition& other) {
                           return other.key == row.key && (other.subjects & subjectBit) != 0;
                       })) {
                return fail(condition, memberPath(path, row.key),
                            std::string("is not a condition of ") +
                                (entry.subject == ScenarioSubjectKind::Area ? "an " : "a ") +
                                std::string(subjectKey));
            }
        }
        if (conditions == 0) {
            return fail(value, path, "needs at least one condition");
        }
        // The hand whose fog a tile entry reads (explored, visible); `hand` is taken by the hand subject.
        if (const JsonValue forHand = value.find("forHand"); forHand.valid()) {
            if (entry.subject != ScenarioSubjectKind::Tile) {
                return fail(forHand, memberPath(path, "forHand"), "is only a key of a tile entry");
            }
            if (!integer(forHand, memberPath(path, "forHand"), entry.tile.forHand, std::uint8_t{0},
                         static_cast<std::uint8_t>(sim::kMaxPlayers - 1))) {
                return false;
            }
        }
        for (const ExpectCondition& row : table) {
            if ((row.subjects & subjectBit) != 0 && value.find(row.key).valid() &&
                !row.parse(*this, value, row, path, entry)) {
                return false;
            }
        }

        const ScenarioGroupExpect& g = entry.group;
        const ScenarioUnitExpect& u = entry.unit;
        const ScenarioCountExpect& c = entry.count;
        if (entry.subject == ScenarioSubjectKind::Group && g.alive && (g.aliveMin || g.aliveMax)) {
            return fail(value.find("alive"), memberPath(path, "alive"),
                        "is the exact count; aliveMin and aliveMax cannot go with it");
        }
        if (entry.subject == ScenarioSubjectKind::Unit && u.condition && (u.conditionMin || u.conditionMax)) {
            return fail(value.find("condition"), memberPath(path, "condition"),
                        "is the exact value; conditionMin and conditionMax cannot go with it");
        }
        if ((entry.subject == ScenarioSubjectKind::Units || entry.subject == ScenarioSubjectKind::Groups) &&
            !c.min && !c.max) {
            return fail(value, path, "needs min or max");
        }
        m_file.expect.push_back(std::move(entry));
        return true;
    }

}
