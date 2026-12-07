#include <kr/asset_import/event_script.hpp>

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace kr::asset_import {

    namespace {

        std::string lower(std::string_view text) {
            std::string result(text);
            std::ranges::transform(result, result.begin(),
                                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return result;
        }

        // The whole of `text` as a non-negative number, else nullopt.
        std::optional<std::uint32_t> parseNumber(std::string_view text) {
            std::uint32_t value = 0;
            const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
            if (error != std::errc{} || end != text.data() + text.size()) {
                return std::nullopt;
            }
            return value;
        }

        // `ifstates.gametime=Nthen` or `ifstates.gametime()=Nthen` (compacted, lower case): N, else nullopt.
        std::optional<std::uint32_t> parseTime(std::string_view line) {
            constexpr std::string_view kHead = "ifstates.gametime";
            constexpr std::string_view kTail = "then";
            if (!line.starts_with(kHead) || !line.ends_with(kTail)) {
                return std::nullopt;
            }
            line.remove_prefix(kHead.size());
            line.remove_suffix(kTail.size());
            if (line.starts_with("()")) {
                line.remove_prefix(2);
            }
            if (!line.starts_with('=')) {
                return std::nullopt;
            }
            return parseNumber(line.substr(1));
        }

        // `Actions.ShowMsg(H,'<$K>');` (compacted): the message, else nullopt.
        std::optional<data::MessageAction> parseMessage(std::string_view line) {
            constexpr std::string_view kHead = "actions.showmsg(";
            constexpr std::string_view kTail = ">');";
            if (!line.starts_with(kHead) || !line.ends_with(kTail)) {
                return std::nullopt;
            }
            line.remove_prefix(kHead.size());
            line.remove_suffix(kTail.size());
            const std::size_t comma = line.find(",'<$");
            if (comma == std::string_view::npos) {
                return std::nullopt;
            }
            const auto hand = parseNumber(line.substr(0, comma));
            const auto text = parseNumber(line.substr(comma + 4));
            if (!hand || *hand > 15 || !text || *text > UINT16_MAX) {
                return std::nullopt;
            }
            return data::MessageAction{static_cast<std::uint8_t>(*hand), static_cast<std::uint16_t>(*text)};
        }

        // The script's 1-based tile as the events file's 0-based one, else nullopt.
        std::optional<data::EventTile> parseTile(std::string_view x, std::string_view y) {
            const auto tx = parseNumber(x);
            const auto ty = parseNumber(y);
            if (!tx || !ty || *tx < 1 || *ty < 1 || *tx > UINT16_MAX || *ty > UINT16_MAX) {
                return std::nullopt;
            }
            return data::EventTile{static_cast<std::uint16_t>(*tx - 1), static_cast<std::uint16_t>(*ty - 1)};
        }

        // `states.groupat(X,Y)` and `states.houseat(X,Y)` (compacted, lower case, `head` includes the open
        // parenthesis): the tile, else nullopt.
        std::optional<data::EventTile> parseTileCall(std::string_view text, std::string_view head) {
            if (!text.starts_with(head) || !text.ends_with(')')) {
                return std::nullopt;
            }
            text.remove_prefix(head.size());
            text.remove_suffix(1);
            const std::size_t comma = text.find(',');
            return comma == std::string_view::npos ? std::nullopt
                                                   : parseTile(text.substr(0, comma), text.substr(comma + 1));
        }

        // Splits call arguments at the commas outside parentheses.
        std::vector<std::string_view> splitArguments(std::string_view text) {
            std::vector<std::string_view> parts;
            int depth = 0;
            std::size_t begin = 0;
            for (std::size_t i = 0; i < text.size(); ++i) {
                depth += text[i] == '(' ? 1 : text[i] == ')' ? -1 : 0;
                if (text[i] == ',' && depth == 0) {
                    parts.push_back(text.substr(begin, i - begin));
                    begin = i + 1;
                }
            }
            parts.push_back(text.substr(begin));
            return parts;
        }

        // `states.statarmycount(P)=0` (compacted, lower case): P, else nullopt.
        std::optional<std::uint8_t> parseArmyTerm(std::string_view term) {
            constexpr std::string_view kHead = "states.statarmycount(";
            constexpr std::string_view kTail = ")=0";
            if (!term.starts_with(kHead) || !term.ends_with(kTail)) {
                return std::nullopt;
            }
            const auto hand =
                parseNumber(term.substr(kHead.size(), term.size() - kHead.size() - kTail.size()));
            return hand && *hand <= 15 ? std::optional(static_cast<std::uint8_t>(*hand)) : std::nullopt;
        }

        // `if((term)and(term))then` (compacted, lower case): the hands of the terms, else empty.
        std::vector<std::uint8_t> parseArmyCondition(std::string_view line) {
            constexpr std::string_view kHead = "if((";
            constexpr std::string_view kTail = "))then";
            if (!line.starts_with(kHead) || !line.ends_with(kTail)) {
                return {};
            }
            line.remove_prefix(kHead.size());
            line.remove_suffix(kTail.size());
            std::vector<std::uint8_t> hands;
            for (std::size_t at = 0; at <= line.size();) {
                const std::size_t end = std::min(line.find(")and(", at), line.size());
                const auto hand = parseArmyTerm(line.substr(at, end - at));
                if (!hand) {
                    return {};
                }
                hands.push_back(*hand);
                at = end + 5;
            }
            return hands;
        }

        // P10, TSK01's `OnUnitAfterDied`: a once-only message when every listed hand has no warriors,
        //   begin / ifnotbFLAGthen / if((States.StatArmyCount(P)=0)and(...))then / begin /
        //   Actions.ShowMsg(H,'<$K>'); / FLAG:=true; / end; / end;
        // Adds the event; false with the bad line and the reason for any other body. Evaluated every tick
        // here, not after a death (ADR-0031).
        bool importArmiesDead(const CampaignScript& script, const ScriptProcedure& procedure,
                              data::MissionEvents& events, std::size_t& badLine, std::string& reason) {
            const std::size_t first = procedure.first + 1;
            const auto line = [&](std::size_t k) {
                return k < procedure.last ? lower(script.lines[k]) : std::string();
            };
            const auto frame = [&](std::size_t k, std::string_view expected) {
                if (line(k) == expected) {
                    return true;
                }
                badLine = std::min(k, procedure.last);
                reason = "OnUnitAfterDied is not the armies-dead message (expected `" +
                         std::string(expected) + "`):";
                return false;
            };
            const std::string guard = line(first + 1);
            const std::string flag = guard.size() > 9 && guard.starts_with("ifnot") && guard.ends_with("then")
                                         ? guard.substr(5, guard.size() - 9)
                                         : std::string();
            const auto hands = parseArmyCondition(line(first + 2));
            const auto message = parseMessage(line(first + 4));
            if (!frame(first, "begin") || flag.empty() || hands.empty() || !frame(first + 3, "begin") ||
                !message || !frame(first + 5, flag + ":=true;") || !frame(first + 6, "end;") ||
                procedure.last != first + 7) {
                if (badLine == 0) {
                    badLine = flag.empty()    ? first + 1
                              : hands.empty() ? first + 2
                              : !message      ? first + 4
                                              : first + 7;
                    reason = "OnUnitAfterDied is not the armies-dead message:";
                }
                return false;
            }
            data::MissionEvent event;
            data::EventCondition all;
            all.kind = data::EventConditionKind::All;
            all.size = static_cast<std::uint16_t>(1 + hands.size());
            event.when.push_back(std::move(all));
            for (const std::uint8_t hand : hands) {
                data::EventCondition count;
                count.kind = data::EventConditionKind::Count;
                count.op = data::EventOp::Equal;
                count.hand = hand;
                count.units = {"any_warrior"};
                event.when.push_back(std::move(count));
            }
            event.actions.emplace_back(*message);
            events.events.push_back(std::move(event));
            return true;
        }

        using GroupTiles = std::map<std::string, data::EventTile>;

        // A group expression: `States.GroupAt(X,Y)` or a variable (`aArmyFirst[1]`) the script assigned from
        // one, as the tile of a member of the group.
        std::optional<data::EventTile> parseGroup(std::string_view text, const GroupTiles& variables) {
            if (const auto tile = parseTileCall(text, "states.groupat(")) {
                return tile;
            }
            const auto found = variables.find(std::string(text));
            return found == variables.end() ? std::nullopt : std::optional(found->second);
        }

        // `Actions.GroupOrderWalk(G,X,Y,D);` or `Actions.GroupOrderAttackHouse(G,States.HouseAt(X,Y));`
        // (compacted, lower case). Direction D is the index of UnitDirection (N = 0, clockwise).
        std::optional<data::EventAction> parseGroupOrder(std::string_view line, const GroupTiles& variables) {
            constexpr std::string_view kWalk = "actions.grouporderwalk(";
            constexpr std::string_view kAttack = "actions.grouporderattackhouse(";
            if (!line.ends_with(");")) {
                return std::nullopt;
            }
            const bool walk = line.starts_with(kWalk);
            if (!walk && !line.starts_with(kAttack)) {
                return std::nullopt;
            }
            line.remove_prefix(walk ? kWalk.size() : kAttack.size());
            line.remove_suffix(2);
            const std::vector<std::string_view> args = splitArguments(line);
            const auto group = args.empty() ? std::nullopt : parseGroup(args[0], variables);
            if (!group) {
                return std::nullopt;
            }
            if (!walk) {
                const auto house =
                    args.size() == 2 ? parseTileCall(args[1], "states.houseat(") : std::nullopt;
                return house ? std::optional<data::EventAction>(data::AttackHouseAction{*group, *house})
                             : std::nullopt;
            }
            const auto direction = args.size() == 4 ? parseNumber(args[3]) : std::nullopt;
            const auto to = args.size() == 4 ? parseTile(args[1], args[2]) : std::nullopt;
            if (!to || !direction || *direction > 7) {
                return std::nullopt;
            }
            return data::WalkAction{*group, *to, static_cast<data::UnitDirection>(*direction)};
        }

        // `name[k]:=states.groupat(X,Y);` (compacted, lower case): the variable and its tile.
        std::optional<std::pair<std::string, data::EventTile>> parseGroupAssignment(std::string_view line) {
            const std::size_t at = line.find(":=");
            if (at == std::string_view::npos || line.find('[') == std::string_view::npos ||
                !line.ends_with(");")) {
                return std::nullopt;
            }
            const auto tile = parseTileCall(line.substr(at + 2, line.size() - at - 3), "states.groupat(");
            if (!tile) {
                return std::nullopt;
            }
            return std::pair{std::string(line.substr(0, at)), *tile};
        }

        // P9, TSK01's `OnUnitAttacked`: the first attack of hand BY on a unit of hand HAND halts and sends
        // every start group of an array at the attacker,
        //   [var g: Byte;] begin / ifnotbFLAGthen / if((States.UnitOwner(V)=H)and(States.UnitOwner(A)=B))then
        //   / begin / forg:=0toLength(ARR)-1do / begin / Actions.GroupOrderHalt(ARR[g]); /
        //   Actions.GroupOrderAttackUnit(ARR[g],A); / end; / FLAG:=true; / end; / end;
        // with V and A the procedure's own parameters. The groups are ARR[0..n-1] of `variables`. Adds the
        // event; false with the bad line and the reason for any other body.
        bool importFirstAttack(const CampaignScript& script, const ScriptProcedure& procedure,
                               const GroupTiles& variables, data::MissionEvents& events, std::size_t& badLine,
                               std::string& reason) {
            const auto line = [&](std::size_t k) {
                return k < procedure.last ? lower(script.lines[k]) : std::string();
            };
            // The declaration line `var g:Byte;` may sit between the head and `begin`.
            std::size_t first = procedure.first + 1;
            while (first < procedure.last && line(first) != "begin" && line(first).starts_with("var")) {
                ++first;
            }
            const auto frame = [&](std::size_t k, std::string_view expected) {
                if (line(k) == expected) {
                    return true;
                }
                badLine = std::min(k, procedure.last);
                reason = "OnUnitAttacked is not the first-attack response (expected `" +
                         std::string(expected) + "`):";
                return false;
            };
            const auto fail = [&](std::size_t k) {
                badLine = std::min(k, procedure.last);
                reason = "OnUnitAttacked is not the first-attack response:";
                return false;
            };
            // Parameters: `procedureonunitattacked(a,b:Integer);`.
            const std::string head = lower(script.lines[procedure.first]);
            const std::size_t open = head.find('(');
            const std::size_t colon = head.find(':');
            if (open == std::string::npos || colon == std::string::npos || colon < open) {
                return fail(procedure.first);
            }
            const std::vector<std::string_view> params =
                splitArguments(std::string_view(head).substr(open + 1, colon - open - 1));
            if (params.size() != 2 || params[0].empty() || params[1].empty()) {
                return fail(procedure.first);
            }
            const std::string victim(params[0]);
            const std::string attacker(params[1]);

            const std::string guard = line(first + 1);
            const std::string flag = guard.size() > 9 && guard.starts_with("ifnot") && guard.ends_with("then")
                                         ? guard.substr(5, guard.size() - 9)
                                         : std::string();
            if (!frame(first, "begin")) {
                return false;
            }
            if (flag.empty()) {
                return fail(first + 1);
            }
            // `if((states.unitowner(V)=H)and(states.unitowner(A)=B))then`
            const std::string condition = line(first + 2);
            const std::string headPart = "if((states.unitowner(" + victim + ")=";
            const std::string midPart = ")and(states.unitowner(" + attacker + ")=";
            std::optional<std::uint32_t> hand;
            std::optional<std::uint32_t> by;
            if (condition.starts_with(headPart) && condition.ends_with("))then")) {
                const std::size_t mid = condition.find(midPart);
                if (mid != std::string::npos && mid >= headPart.size()) {
                    const std::string_view text = condition;
                    hand = parseNumber(text.substr(headPart.size(), mid - headPart.size()));
                    const std::size_t from = mid + midPart.size();
                    by = from <= condition.size() - 6
                             ? parseNumber(text.substr(from, condition.size() - 6 - from))
                             : std::nullopt;
                }
            }
            if (!hand || !by || *hand > 15 || *by > 15) {
                return fail(first + 2);
            }
            // `forg:=0tolength(ARR)-1do`
            const std::string loop = line(first + 4);
            const std::size_t assign = loop.find(":=0tolength(");
            std::string array;
            std::string index;
            if (loop.starts_with("for") && loop.ends_with(")-1do") && assign != std::string::npos &&
                assign >= 3 && assign + 12 <= loop.size() - 5) {
                index = loop.substr(3, assign - 3);
                array = loop.substr(assign + 12, loop.size() - 5 - (assign + 12));
            }
            if (index.empty() || array.empty()) {
                return fail(first + 4);
            }
            const std::string element = array + "[" + index + "]";
            if (!frame(first + 3, "begin") || !frame(first + 5, "begin") ||
                !frame(first + 6, "actions.grouporderhalt(" + element + ");") ||
                !frame(first + 7, "actions.grouporderattackunit(" + element + "," + attacker + ");") ||
                !frame(first + 8, "end;") || !frame(first + 9, flag + ":=true;") ||
                !frame(first + 10, "end;")) {
                return false;
            }
            if (procedure.last != first + 11) {
                return fail(first + 11);
            }
            std::vector<data::EventTile> groups;
            for (auto found = variables.find(array + "[0]"); found != variables.end();
                 found = variables.find(array + "[" + std::to_string(groups.size()) + "]")) {
                groups.push_back(found->second);
            }
            const auto named = static_cast<std::size_t>(std::ranges::count_if(
                variables, [&](const auto& entry) { return entry.first.starts_with(array + "["); }));
            if (groups.empty() || groups.size() != named) {
                return fail(first + 4);
            }
            data::MissionEvent event;
            event.on = data::EventAttacked{static_cast<std::uint8_t>(*hand), static_cast<std::uint8_t>(*by)};
            for (const data::EventTile& group : groups) {
                event.actions.emplace_back(data::HaltAction{group});
                event.actions.emplace_back(data::AttackUnitAction{group});
            }
            events.events.push_back(std::move(event));
            return true;
        }
    }

    EventImportResult importMissionEvents(const CampaignScript& script) {
        auto fail = [&](std::size_t at, std::string reason) {
            return EventImportResult{std::nullopt, "script line " + std::to_string(script.numbers[at]) +
                                                       ": " + std::move(reason) + " '" + script.lines[at] +
                                                       "'"};
        };
        if (!script.ok()) {
            return {std::nullopt, script.error};
        }
        data::MissionEvents events;
        if (const ScriptProcedure* died = script.procedure("onunitafterdied"); died != nullptr) {
            std::size_t badLine = 0;
            std::string reason;
            if (!importArmiesDead(script, *died, events, badLine, reason)) {
                return fail(badLine, reason);
            }
        }
        // The groups the script names through array elements, taken from its `a[k] := States.GroupAt(x, y)`.
        GroupTiles variables;
        for (std::size_t i = 0; i < script.lines.size(); ++i) {
            const std::string text = lower(script.lines[i]);
            if (text.find(":=states.groupat(") == std::string::npos) {
                continue;
            }
            const auto assignment = parseGroupAssignment(text);
            if (assignment && !variables.emplace(assignment->first, assignment->second).second) {
                return fail(i, "group variable is assigned twice:");
            }
        }
        if (const ScriptProcedure* attacked = script.procedure("onunitattacked"); attacked != nullptr) {
            std::size_t badLine = 0;
            std::string reason;
            if (!importFirstAttack(script, *attacked, variables, events, badLine, reason)) {
                return fail(badLine, reason);
            }
        }
        const ScriptProcedure* tick = script.procedure("ontick");
        if (tick == nullptr) {
            return {std::move(events), {}};
        }

        for (std::size_t i = tick->first + 1; i < tick->last; ++i) {
            if (script.roles[i] != LineRole::Time) {
                continue;
            }
            const auto time = parseTime(lower(script.lines[i]));
            if (!time) {
                return fail(i, "game time condition is not `States.GameTime = N`:");
            }
            // The body is the next statement, or a begin..end; block (no nesting in the campaign scripts).
            std::size_t first = i + 1;
            std::size_t last = i + 1;
            if (first < tick->last && lower(script.lines[first]) == "begin") {
                ++first;
                last = first;
                while (last < tick->last && lower(script.lines[last]) != "end;") {
                    ++last;
                }
                if (last >= tick->last) {
                    return fail(i, "block is not closed:");
                }
            } else {
                ++last;
            }
            data::MissionEvent event;
            event.when = data::makeTimeCondition(data::EventOp::AtLeast, *time);
            for (std::size_t k = first; k < last && k < tick->last; ++k) {
                const std::string text = lower(script.lines[k]);
                if (text.starts_with("actions.grouporder")) {
                    // A group made on the spot (TSK03's GiveGroup, in OnMissionStart) has no tile: Deferred,
                    // the action set has no spawn.
                    if (text.find("actions.givegroup(") != std::string::npos) {
                        continue;
                    }
                    const auto order = parseGroupOrder(text, variables);
                    if (!order) {
                        return fail(k, "group order is not a walk or attackHouse of a known group:");
                    }
                    event.actions.push_back(*order);
                    continue;
                }
                if (script.roles[k] != LineRole::Message) {
                    continue;
                }
                const auto message = parseMessage(lower(script.lines[k]));
                if (!message) {
                    return fail(k, "message is not `Actions.ShowMsg(hand, '<$K>')`:");
                }
                event.actions.emplace_back(*message);
            }
            if (!event.actions.empty()) {
                events.events.push_back(std::move(event));
            }
        }
        return {std::move(events), {}};
    }

}
