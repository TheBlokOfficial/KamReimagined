#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace kr::asset_import {

    // What one statement of a campaign script is for (ADR-0031 "File and import"). The reader gives every
    // line exactly one role and fails on a line no role claims, so the importers cannot drift apart.
    enum class LineRole : std::uint8_t {
        Frame,      // begin / end, declarations, loops, the {$I difficulty.script} include
        Unlock,     // house locks: LockBuildings, TraditionalUnlock, OnHouseBuilt and their calls
        Difficulty, // the `case States.MissionDifficulty() of` block; its Normal branch is empty by rule
        Time,       // `if States.GameTime = N then`
        Message,    // Actions.ShowMsg(hand, '<$k>');
        Deferred    // a pattern a later slice imports (P2-P5, P7-P11); recognised, not yet written out
    };

    struct ScriptProcedure {
        std::string name; // lower case
        std::size_t first = 0;
        std::size_t last = 0; // the closing `end;`
    };

    // A script without comments and white space, one entry per non-empty line.
    struct CampaignScript {
        std::vector<std::string> lines;
        std::vector<int> numbers; // 1-based line of the source file
        std::vector<LineRole> roles;
        std::vector<ScriptProcedure> procedures;
        std::string error; // empty on success: the source line and the reason

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
        [[nodiscard]] const ScriptProcedure* procedure(std::string_view lowerName) const noexcept;
    };

    // Reads the shared frame of the TSK and TPR scripts (docs/research/kam-remake/campaign-scripts-difficulty.md)
    // without running them. Only the Normal difficulty is read: every difficulty `case` must have no Normal
    // branch and is dropped whole.
    [[nodiscard]] CampaignScript readCampaignScript(std::string_view text);

}
