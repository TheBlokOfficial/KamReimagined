#include <kr/asset_import/campaign_script.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <initializer_list>
#include <optional>
#include <string>
#include <utility>

namespace kr::asset_import {

    namespace {

        constexpr std::size_t kNotFound = static_cast<std::size_t>(-1);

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

        std::string lower(std::string_view text) {
            std::string result(text);
            std::ranges::transform(result, result.begin(),
                                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return result;
        }

        bool startsWithAny(std::string_view line, std::initializer_list<std::string_view> prefixes) {
            return std::ranges::any_of(prefixes,
                                       [&](std::string_view prefix) { return line.starts_with(prefix); });
        }

        // `a,b:Integer;`, `g:Byte;`, `p:array[0..3]ofInteger;`, optionally after a `var`.
        bool isDeclaration(std::string_view line) {
            if (line.starts_with("var")) {
                line.remove_prefix(3);
                if (line.empty()) {
                    return true;
                }
            }
            const std::size_t colon = line.find(':');
            if (colon == 0 || colon == std::string_view::npos || !line.ends_with(';') ||
                line[colon + 1] == '=') {
                return false;
            }
            const std::string_view names = line.substr(0, colon);
            return std::ranges::all_of(names,
                                       [](char c) {
                                           return std::isalnum(static_cast<unsigned char>(c)) || c == '_' ||
                                                  c == ',';
                                       }) &&
                   startsWithAny(line.substr(colon + 1), {"boolean", "integer", "byte", "smallint", "array"});
        }

        // Role of one statement of an event procedure, by its lower-case text; nullopt when no role claims
        // it. The Deferred lines are the patterns of docs/design/mission-events.md that later slices import:
        // P2 ware distribution, P3 hunger, P4 fog sharing, P5 fog cover and reveal, P7 walks, P8 house
        // attacks, P9 and P10 TSK01's attack response and armies-dead message, P11 unit blocks.
        std::optional<LineRole> classify(const std::string& line) {
            if (line.starts_with("begin") || line.starts_with("end") || line.starts_with("{$i") ||
                (line.starts_with("for") && line.ends_with("do")) || isDeclaration(line) ||
                line.find(":=states.playergetall") != std::string::npos) {
                return LineRole::Frame;
            }
            if (startsWithAny(line, {"lockbuildings(", "traditionalunlock(", "actions.houseallow(",
                                     "actions.houseunlock("})) {
                return LineRole::Unlock;
            }
            if (line.starts_with("ifstates.gametime")) {
                return LineRole::Time;
            }
            if (line.starts_with("actions.showmsg(")) {
                return LineRole::Message;
            }
            if (startsWithAny(line, {"setupai(", "unitsrandomhungerset(", "actions.playersharefog(",
                                     "actions.fogcoverall(", "actions.fogrevealcircle(", "actions.grouporder",
                                     "actions.unitblock(", "ifnotbunitsattacked", "ifnotbmessageshowed",
                                     "if((states.", "bunitsattacked:=", "bmessageshowed:="}) ||
                line.find(":=states.groupat(") != std::string::npos) {
                return LineRole::Deferred;
            }
            return std::nullopt;
        }

        // Procedures the whole of which one consumer owns: the unlock importer checks its three, later
        // slices read the others (P2, P3, P5 helpers).
        std::optional<LineRole> wholeProcedureRole(std::string_view name) {
            if (name == "lockbuildings" || name == "traditionalunlock" || name == "onhousebuilt") {
                return LineRole::Unlock;
            }
            if (name == "setupai" || name == "unitsrandomhungerset" || name == "housesightrange" ||
                name == "unitsightrange") {
                return LineRole::Deferred;
            }
            return std::nullopt;
        }

        // Nesting change of one line: `begin`, `...then begin` and `case ... of` open a block that `end;` or
        // `end else` closes.
        int depthChange(const std::string& line) {
            if (line.starts_with("end")) {
                return -1;
            }
            return line.ends_with("begin") || (line.starts_with("case") && line.ends_with("of")) ? 1 : 0;
        }

        // The line of the `end;` that closes the block opened on or after `from`, or kNotFound.
        std::size_t blockEnd(const std::vector<std::string>& low, std::size_t from) {
            int depth = 0;
            for (std::size_t i = from; i < low.size(); ++i) {
                depth += depthChange(low[i]);
                if (depth == 0 && i > from && low[i].starts_with("end")) {
                    return i;
                }
            }
            return kNotFound;
        }

        std::string procedureName(const std::string& header) {
            const std::size_t start = header.starts_with("procedure") ? 9 : 8;
            return header.substr(start, header.find_first_of("(;:", start) - start);
        }

    }

    const ScriptProcedure* CampaignScript::procedure(std::string_view lowerName) const noexcept {
        for (const ScriptProcedure& candidate : procedures) {
            if (candidate.name == lowerName) {
                return &candidate;
            }
        }
        return nullptr;
    }

    CampaignScript readCampaignScript(std::string_view text) {
        CampaignScript script;
        int number = 0;
        for (std::size_t begin = 0; begin <= text.size();) {
            std::size_t end = text.find('\n', begin);
            end = end == std::string_view::npos ? text.size() : end;
            ++number;
            if (std::string line = compact(text.substr(begin, end - begin)); !line.empty()) {
                script.lines.push_back(std::move(line));
                script.numbers.push_back(number);
            }
            begin = end + 1;
        }
        std::vector<std::string> low;
        for (const std::string& line : script.lines) {
            low.push_back(lower(line));
        }
        script.roles.assign(low.size(), LineRole::Frame);

        auto fail = [&](std::size_t at, std::string reason) {
            script.error = "script line " + std::to_string(script.numbers[at]) + ": " + std::move(reason) +
                           " '" + script.lines[at] + "'";
            return script;
        };
        for (std::size_t i = 0; i < low.size(); ++i) {
            if (low[i].starts_with("procedure") || low[i].starts_with("function")) {
                ScriptProcedure procedure{.name = procedureName(low[i]), .first = i};
                procedure.last = blockEnd(low, i);
                if (procedure.last == kNotFound) {
                    return fail(i, "procedure is not closed:");
                }
                if (const auto role = wholeProcedureRole(procedure.name)) {
                    std::fill(script.roles.begin() + static_cast<std::ptrdiff_t>(i),
                              script.roles.begin() + static_cast<std::ptrdiff_t>(procedure.last) + 1, *role);
                    i = procedure.last;
                }
                script.procedures.push_back(std::move(procedure));
            } else if (low[i].starts_with("casestates.missiondifficulty")) {
                // Only the Normal branch is read, and it is empty: a block with no such label or `else`.
                const std::size_t last = blockEnd(low, i);
                if (last == kNotFound ||
                    std::any_of(low.begin() + static_cast<std::ptrdiff_t>(i),
                                low.begin() + static_cast<std::ptrdiff_t>(last), [](const std::string& line) {
                                    return line.starts_with("mdnormal") || line.starts_with("else");
                                })) {
                    return fail(i, "difficulty case has a Normal branch or is not closed:");
                }
                std::fill(script.roles.begin() + static_cast<std::ptrdiff_t>(i),
                          script.roles.begin() + static_cast<std::ptrdiff_t>(last) + 1, LineRole::Difficulty);
                i = last;
            } else if (const auto role = classify(low[i])) {
                script.roles[i] = *role;
            } else {
                return fail(i, "statement is off the shared frame:");
            }
        }
        return script;
    }

}
