#include <kr/asset_import/unlock_script.hpp>

#include <array>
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

        // `Actions.HouseUnlock(iPlayer,N);` or `Actions.HouseAllow(iPlayer,N,true);` as a rule target.
        bool parseRuleCall(std::string_view line, data::UnlockRule& rule) {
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
            constexpr std::string_view kPlayer = "(iPlayer,";
            if (!arguments.starts_with(kPlayer)) {
                return false;
            }
            const int id = parseNumber(arguments.substr(kPlayer.size()));
            if (!validHouseId(id)) {
                return false;
            }
            rule.type = static_cast<std::uint8_t>(id);
            return true;
        }

        std::string failure(std::string message) {
            return "script is off the house-lock frame: " + std::move(message);
        }

        // LockBuildings: ids 0..29 but 26 blocked, then the Store granted. Returns an error or "".
        std::string checkLockBuildings(const std::vector<std::string>& lines) {
            const std::size_t head = findLine(lines, "procedureLockBuildings(iPlayer:Byte);");
            if (head == kNotFound) {
                return failure("no procedure LockBuildings(iPlayer: Byte)");
            }
            constexpr std::array<std::string_view, 7> kBody{"vari:Byte;",
                                                            "begin",
                                                            "fori:=0to29do",
                                                            "ifi<>26then",
                                                            "Actions.HouseAllow(iPlayer,i,false);",
                                                            "Actions.HouseUnlock(iPlayer,11);",
                                                            "end;"};
            for (std::size_t i = 0; i < kBody.size(); ++i) {
                if (head + 1 + i >= lines.size() || lines[head + 1 + i] != kBody[i]) {
                    return failure("LockBuildings is not the shared block-all-but-Store loop (expected '" +
                                   std::string(kBody[i]) + "')");
                }
            }
            return {};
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
                if (when == data::kHouseScriptIdUnused || !parseRuleCall(line, rule)) {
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

        // LockBuildings(0) opens OnMissionStart, TraditionalUnlock(0, ..) runs over hand 0's houses there and
        // from OnHouseBuilt for hand 0 only. Returns an error or "".
        std::string checkCallSites(const std::vector<std::string>& lines) {
            const std::size_t start = findLine(lines, "procedureOnMissionStart();");
            const std::size_t built = findLine(lines, "procedureOnHouseBuilt(aHouseID:Integer);");
            if (start == kNotFound || built == kNotFound) {
                return failure("no OnMissionStart or OnHouseBuilt");
            }
            const std::size_t lock = findLine(lines, "LockBuildings(0);", start);
            const std::size_t houses = findLine(lines, "aHouses:=States.PlayerGetAllHouses(0);", start);
            const std::size_t startLoop = findLine(lines, "TraditionalUnlock(0,aHouses[h]);", start);
            if (lock == kNotFound || houses == kNotFound || startLoop == kNotFound || lock <= start ||
                lock >= built || houses >= built || startLoop >= built || startLoop != houses + 2 ||
                lines[houses + 1] != "forh:=0toLength(aHouses)-1do") {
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

        if (std::string error = checkLockBuildings(lines); !error.empty()) {
            return fail(std::move(error));
        }
        TraditionalRules traditional = readTraditionalUnlock(lines);
        if (!traditional.error.empty()) {
            return fail(std::move(traditional.error));
        }
        if (std::string error = checkCallSites(lines); !error.empty()) {
            return fail(std::move(error));
        }
        // Every House call of the script is one of those read above; a further one (a timer, a goal, a
        // second player) would be a lock the file does not hold.
        const std::size_t calls = countOf(joined, kAllowCall) + countOf(joined, kUnlockCall);
        if (calls != 2 + traditional.rules.size()) {
            return fail(failure("the script has " + std::to_string(calls) +
                                " HouseAllow / HouseUnlock calls, the frame accounts for " +
                                std::to_string(2 + traditional.rules.size())));
        }
        if (countOf(joined, "LockBuildings(") != 2 || countOf(joined, "TraditionalUnlock(") != 3) {
            return fail(failure("LockBuildings or TraditionalUnlock is called from somewhere else"));
        }

        data::HandUnlocks hand;
        hand.hand = 0;
        hand.start.fill(UnlockMode::Blocked);
        hand.start[data::kHouseScriptIdUnused] = UnlockMode::Default;
        hand.start[kStoreScriptId] = UnlockMode::Granted;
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
        data::MissionUnlocks unlocks;
        unlocks.hands.push_back(std::move(hand));
        return {std::move(unlocks), {}};
    }

}
