#include <kr/asset_import/unlock_script.hpp>

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace kr::asset_import {

    namespace {

        using data::UnlockMode;

        constexpr std::size_t kNotFound = static_cast<std::size_t>(-1);
        constexpr std::uint8_t kStoreScriptId = 11;
        constexpr std::string_view kAllowCall = "Actions.HouseAllow";
        constexpr std::string_view kUnlockCall = "Actions.HouseUnlock";

        // One source line without its // comment and without any white space, so the frame is matched
        // whatever the script's layout is.
        std::string compact(std::string_view line) {
            if (const std::size_t comment = line.find("//"); comment != std::string_view::npos) {
                line = line.substr(0, comment);
            }
            std::string result;
            for (const char c : line) {
                if (c != ' ' && c != '\t' && c != '\r') {
                    result.push_back(c);
                }
            }
            return result;
        }

        std::vector<std::string> compactLines(std::string_view text) {
            std::vector<std::string> lines;
            std::size_t begin = 0;
            while (begin <= text.size()) {
                std::size_t end = text.find('\n', begin);
                if (end == std::string_view::npos) {
                    end = text.size();
                }
                if (std::string line = compact(text.substr(begin, end - begin)); !line.empty()) {
                    lines.push_back(std::move(line));
                }
                begin = end + 1;
            }
            return lines;
        }

        std::size_t countOf(std::string_view haystack, std::string_view needle) {
            std::size_t count = 0;
            for (std::size_t at = haystack.find(needle); at != std::string_view::npos;
                 at = haystack.find(needle, at + needle.size())) {
                ++count;
            }
            return count;
        }

        std::size_t findLine(const std::vector<std::string>& lines, std::string_view wanted,
                             std::size_t from = 0) {
            for (std::size_t i = from; i < lines.size(); ++i) {
                if (lines[i] == wanted) {
                    return i;
                }
            }
            return kNotFound;
        }

        // The whole of `text` as a non-negative number, else -1.
        int parseNumber(std::string_view text) {
            int value = -1;
            const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
            return error == std::errc{} && end == text.data() + text.size() && value >= 0 ? value : -1;
        }

        bool validHouseId(int id) noexcept {
            return id >= 0 && id < data::kHouseScriptIdCount && id != data::kHouseScriptIdUnused;
        }

        // `Actions.HouseUnlock(P,N);` or `Actions.HouseAllow(P,N,true);` with `player` as P (`iPlayer` in a
        // rule, `0` in a start call), the type N in `rule.type`.
        bool parseRuleCall(std::string_view line, std::string_view player, data::UnlockRule& rule) {
            std::string_view arguments;
            if (line.starts_with(kUnlockCall) && line.ends_with(");")) {
                rule.mode = UnlockMode::Granted;
                arguments = line.substr(kUnlockCall.size(), line.size() - kUnlockCall.size() - 2);
            } else if (line.starts_with(kAllowCall) && line.ends_with(",true);")) {
                rule.mode = UnlockMode::Default;
                arguments = line.substr(kAllowCall.size(), line.size() - kAllowCall.size() - 7);
            } else {
                return false;
            }
            const std::string prefix = "(" + std::string(player) + ",";
            if (!arguments.starts_with(prefix)) {
                return false;
            }
            const int id = parseNumber(arguments.substr(prefix.size()));
            if (!validHouseId(id)) {
                return false;
            }
            rule.type = static_cast<std::uint8_t>(id);
            return true;
        }

        std::string failure(std::string message) {
            return "script is off the house-lock frame: " + std::move(message);
        }

        struct LockBuildings {
            std::string error;
            UnlockMode store = UnlockMode::Default; // HouseAllow(.., true) gives Default, HouseUnlock Granted
            std::vector<std::uint8_t> kept;         // types the loop skips, besides the unused 26
        };

        // The ids of `ifnotU.ArrayHasElementI(i,[17,26])then`, or empty when the line is not that.
        std::vector<int> parseSkipList(std::string_view line) {
            constexpr std::string_view kHead = "ifnotU.ArrayHasElementI(i,[";
            constexpr std::string_view kTail = "])then";
            std::vector<int> ids;
            if (!line.starts_with(kHead) || !line.ends_with(kTail)) {
                return ids;
            }
            std::string_view list = line.substr(kHead.size(), line.size() - kHead.size() - kTail.size());
            while (!list.empty()) {
                const std::size_t comma = list.find(',');
                const int id = parseNumber(list.substr(0, comma));
                if (!validHouseId(id) && id != data::kHouseScriptIdUnused) {
                    return {};
                }
                ids.push_back(id);
                list = comma == std::string_view::npos ? std::string_view{} : list.substr(comma + 1);
            }
            return ids;
        }

        // LockBuildings: every id 0..29 but the skipped ones (26 and, in some missions, 17) blocked, then the
        // Store allowed or granted.
        LockBuildings readLockBuildings(const std::vector<std::string>& lines) {
            LockBuildings result;
            const std::size_t head = findLine(lines, "procedureLockBuildings(iPlayer:Byte);");
            if (head == kNotFound) {
                result.error = failure("no procedure LockBuildings(iPlayer: Byte)");
                return result;
            }
            auto at = [&](std::size_t offset) -> std::string_view {
                return head + offset < lines.size() ? std::string_view(lines[head + offset])
                                                    : std::string_view{};
            };
            const std::vector<int> skipped =
                at(4) == "ifi<>26then" ? std::vector<int>{26} : parseSkipList(at(4));
            const bool skipsUnused = std::find(skipped.begin(), skipped.end(), 26) != skipped.end();
            const bool storeGranted = at(6) == "Actions.HouseUnlock(iPlayer,11);";
            if (at(1) != "vari:Byte;" || at(2) != "begin" || at(3) != "fori:=0to29do" || !skipsUnused ||
                at(5) != "Actions.HouseAllow(iPlayer,i,false);" ||
                (!storeGranted && at(6) != "Actions.HouseAllow(iPlayer,11,true);") || at(7) != "end;") {
                result.error = failure("LockBuildings is not the shared block-all-but-Store loop");
                return result;
            }
            result.store = storeGranted ? UnlockMode::Granted : UnlockMode::Default;
            for (const int id : skipped) {
                if (id != data::kHouseScriptIdUnused) {
                    result.kept.push_back(static_cast<std::uint8_t>(id));
                }
            }
            return result;
        }

        // The state the mission `.dat` gives hand 0 to a type the script leaves alone.
        UnlockMode datMode(const data::MissionScript& mission, std::uint8_t type) {
            UnlockMode mode = UnlockMode::Default;
            std::int32_t current = 0;
            for (const data::MissionCommand& command : mission.commands) {
                if (command.name == "SET_CURR_PLAYER") {
                    current = command.param(0).value_or(-1);
                } else if (current != 0) {
                    continue;
                } else if (command.name == "RELEASE_ALL_HOUSES") {
                    mode = UnlockMode::Granted;
                } else if (command.param(0) == static_cast<std::int32_t>(type)) {
                    if (command.name == "BLOCK_HOUSE") {
                        mode = UnlockMode::Blocked;
                    } else if (command.name == "RELEASE_HOUSE") {
                        mode = UnlockMode::Granted;
                    }
                }
            }
            return mode;
        }

        struct TraditionalRules {
            std::vector<data::UnlockRule> rules;
            std::string error;
        };

        // TraditionalUnlock: `case States.HouseType(iHouseID) of`, then per house type `N: exit;`, `N: call;`
        // or `N: begin calls end;`.
        TraditionalRules readTraditionalUnlock(const std::vector<std::string>& lines) {
            TraditionalRules result;
            const std::size_t head =
                findLine(lines, "procedureTraditionalUnlock(iPlayer:Byte;iHouseID:Integer);");
            if (head == kNotFound || head + 2 >= lines.size() || lines[head + 1] != "begin" ||
                lines[head + 2] != "caseStates.HouseType(iHouseID)of") {
                result.error = failure("no procedure TraditionalUnlock with a case over States.HouseType");
                return result;
            }
            bool inBlock = false;
            int when = -1; // the label of the entry being read
            std::size_t i = head + 3;
            for (; i < lines.size(); ++i) {
                std::string_view line = lines[i];
                if (inBlock) {
                    if (line == "end;") {
                        inBlock = false;
                        continue;
                    }
                } else {
                    if (line == "end;") {
                        break; // the end of the case
                    }
                    const std::size_t colon = line.find(':');
                    when = colon == std::string_view::npos ? -1 : parseNumber(line.substr(0, colon));
                    if (!validHouseId(when) && when != data::kHouseScriptIdUnused) {
                        result.error =
                            failure("TraditionalUnlock line '" + lines[i] + "' is not a case entry");
                        return result;
                    }
                    line = line.substr(colon + 1);
                    if (line == "exit;") {
                        continue;
                    }
                    if (line == "begin") {
                        inBlock = true;
                        continue;
                    }
                }
                data::UnlockRule rule;
                if (when == data::kHouseScriptIdUnused || !parseRuleCall(line, "iPlayer", rule)) {
                    result.error = failure("TraditionalUnlock line '" + lines[i] +
                                           "' is not a HouseUnlock or HouseAllow(.., true) call");
                    return result;
                }
                rule.when = static_cast<std::uint8_t>(when);
                result.rules.push_back(rule);
            }
            if (i >= lines.size() || inBlock) {
                result.error = failure("the case of TraditionalUnlock is not closed");
            }
            return result;
        }

        // The one-letter variable of a `forX:=...` line, else "".
        std::string loopVariable(const std::string& line) {
            return line.starts_with("for") && line.size() > 3 ? line.substr(3, 1) : std::string{};
        }

        // LockBuildings(0) opens OnMissionStart, TraditionalUnlock(0, ..) runs over hand 0's houses there and
        // from OnHouseBuilt for hand 0 only. Returns an error or "".
        std::string checkCallSites(const std::vector<std::string>& lines,
                                   std::vector<data::UnlockRule>& extras) {
            std::size_t start = findLine(lines, "procedureOnMissionStart();");
            if (start == kNotFound) {
                start = findLine(lines, "procedureOnMissionStart;");
            }
            const std::size_t built = findLine(lines, "procedureOnHouseBuilt(aHouseID:Integer);");
            if (start == kNotFound || built == kNotFound) {
                return failure("no OnMissionStart or OnHouseBuilt");
            }
            const std::size_t lock = findLine(lines, "LockBuildings(0);", start);
            const std::size_t houses = findLine(lines, "aHouses:=States.PlayerGetAllHouses(0);", start);
            // The loop variable is h or j; its body is the call alone or a begin..end block with other calls.
            const std::size_t startLoop =
                houses == kNotFound || houses + 3 >= lines.size()
                    ? kNotFound
                    : findLine(lines,
                               "TraditionalUnlock(0,aHouses[" + loopVariable(lines[houses + 1]) + "]);",
                               houses);
            const bool blockBody = startLoop != kNotFound && lines[houses + 2] == "begin" &&
                                   startLoop > houses + 2 && findLine(lines, "end;", houses + 2) > startLoop;
            if (lock == kNotFound || houses == kNotFound || startLoop == kNotFound || lock <= start ||
                lock >= built || houses >= built || startLoop >= built ||
                (startLoop != houses + 2 && !blockBody) ||
                lines[houses + 1] != "for" + loopVariable(lines[houses + 1]) + ":=0toLength(aHouses)-1do") {
                return failure(
                    "OnMissionStart does not call LockBuildings(0) and TraditionalUnlock over hand 0's "
                    "houses");
            }
            const std::size_t guard = findLine(lines, "ifiOwner=0then", built);
            if (guard == kNotFound || guard + 1 >= lines.size() ||
                lines[guard + 1] != "TraditionalUnlock(iOwner,aHouseID);" ||
                findLine(lines, "iOwner:=States.HouseOwner(aHouseID);", built) == kNotFound) {
                return failure("OnHouseBuilt does not call TraditionalUnlock for hand 0 only");
            }
            // Calls for hand 0 right after the start loop (TSK08: Watch tower and Quarry), applied in order.
            for (std::size_t i = startLoop + 1; i < built; ++i) {
                data::UnlockRule extra;
                if (!parseRuleCall(lines[i], "0", extra)) {
                    break;
                }
                extras.push_back(extra);
            }
            return {};
        }

    }

    UnlockImportResult importMissionUnlocks(std::string_view scriptText, const data::MissionScript& mission) {
        const std::vector<std::string> lines = compactLines(scriptText);
        std::string joined;
        for (const std::string& line : lines) {
            joined += line;
            joined.push_back('\n');
        }
        auto fail = [](std::string error) { return UnlockImportResult{std::nullopt, std::move(error)}; };

        const LockBuildings lockBuildings = readLockBuildings(lines);
        if (!lockBuildings.error.empty()) {
            return fail(lockBuildings.error);
        }
        TraditionalRules traditional = readTraditionalUnlock(lines);
        if (!traditional.error.empty()) {
            return fail(std::move(traditional.error));
        }
        std::vector<data::UnlockRule> startCalls;
        if (std::string error = checkCallSites(lines, startCalls); !error.empty()) {
            return fail(std::move(error));
        }
        // Every House call of the script is one of those read above; a further one (a timer, a goal, a
        // second player) would be a lock the file does not hold.
        const std::size_t calls = countOf(joined, kAllowCall) + countOf(joined, kUnlockCall);
        const std::size_t accounted = 2 + traditional.rules.size() + startCalls.size();
        if (calls != accounted) {
            return fail(failure("the script has " + std::to_string(calls) +
                                " HouseAllow / HouseUnlock calls, the frame accounts for " +
                                std::to_string(accounted)));
        }
        if (countOf(joined, "LockBuildings(") != 2 || countOf(joined, "TraditionalUnlock(") != 3) {
            return fail(failure("LockBuildings or TraditionalUnlock is called from somewhere else"));
        }

        data::HandUnlocks hand;
        hand.hand = 0;
        hand.start.fill(UnlockMode::Blocked);
        hand.start[data::kHouseScriptIdUnused] = UnlockMode::Default;
        hand.start[kStoreScriptId] = lockBuildings.store;
        for (const std::uint8_t type : lockBuildings.kept) {
            hand.start[type] = datMode(mission, type);
        }
        hand.rules = std::move(traditional.rules);

        // The start loop: every house hand 0 owns when the mission starts fires its rules once. A rule never
        // lowers a lock, and Default only lifts a Blocked type.
        std::int32_t current = 0;
        for (const data::MissionCommand& command : mission.commands) {
            std::optional<std::int32_t> type;
            if (command.name == "SET_CURR_PLAYER") {
                current = command.param(0).value_or(-1);
            } else if (command.name == "SET_HOUSE") {
                type = command.param(0);
            } else if (command.name == "SET_STOCK") {
                type = kStoreScriptId;
            }
            if (!type || current != 0) {
                continue;
            }
            for (const data::UnlockRule& rule : hand.rules) {
                if (rule.when != *type) {
                    continue;
                }
                UnlockMode& mode = hand.start[rule.type];
                if (rule.mode == UnlockMode::Granted || mode == UnlockMode::Blocked) {
                    mode = rule.mode;
                }
            }
        }
        for (const data::UnlockRule& call : startCalls) {
            UnlockMode& mode = hand.start[call.type];
            if (call.mode == UnlockMode::Granted || mode == UnlockMode::Blocked) {
                mode = call.mode;
            }
        }
        data::MissionUnlocks unlocks;
        unlocks.hands.push_back(std::move(hand));
        return {std::move(unlocks), {}};
    }

}
