#pragma once

#include <kr/data/json.hpp>

#include <cstdint>
#include <filesystem>
#include <string_view>

namespace kr::data {

    // Tuning of the classic AI's tactics shared by every computer hand (assets_src/ai/tactics.json,
    // ADR-0030). Not mission data, so it is not part of a hand's AiSetup.
    //
    // leashBeyondRadius: how far, in tiles beyond a defence position's own radius, a group answering an
    // attack may chase before it is walked back to its position.
    //
    // File format: {"comment": "...", "leashBeyondRadius": 8}
    struct AiTactics {
        std::uint8_t leashBeyondRadius = 0;

        friend bool operator==(const AiTactics&, const AiTactics&) = default;
    };

    struct AiTacticsResult {
        AiTactics tactics; // meaningful only when ok()
        JsonError error;

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    [[nodiscard]] AiTacticsResult parseAiTactics(std::string_view json);

    // Reads `path` from disk and parses it; the error's `file` is set to the path.
    [[nodiscard]] AiTacticsResult readAiTactics(const std::filesystem::path& path);

}
