#include <kr/asset_import/event_script.hpp>

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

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
