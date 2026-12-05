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
        const ScriptProcedure* tick = script.procedure("ontick");
        if (tick == nullptr) {
            return {std::move(events), {}};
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
            event.when = {data::TimeOp::AtLeast, *time};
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
