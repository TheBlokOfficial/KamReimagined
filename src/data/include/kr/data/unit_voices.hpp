#pragma once

#include <kr/data/json.hpp>

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>

namespace kr::data {

    // Unit voices (assets_src/sound/voices.json, ADR-0028): which speech folder a unit type speaks from.
    //
    // File format:
    //   {"folders":  {"militia": "militia", "scout": "cavalry", ...},     // unit key -> speech folder
    //    "backups":  {"rebel": "bowman", ...},                            // unit key -> folder used when the
    //                                                                     // key's own folder is missing
    //    "citizens": {"serf": {"voice": "militia", "select": 3, "death": 1}, ...}}
    // A citizen borrows the voice of the warrior key `voice` (a key of `folders`) with a fixed 0-based
    // variant for each of its speeches. Other members (e.g. "comment") are ignored at the top level.
    struct CitizenVoice {
        std::string voice;       // a key of `folders`
        std::uint8_t select = 0; // variant of the select speech
        std::uint8_t death = 0;  // variant of the death speech (kept for the death sound)
    };

    struct UnitVoiceTable {
        std::map<std::string, std::string, std::less<>> folders;
        std::map<std::string, std::string, std::less<>> backups;
        std::map<std::string, CitizenVoice, std::less<>> citizens;
    };

    struct UnitVoicesResult {
        UnitVoiceTable table; // meaningful only when ok()
        JsonError error;
        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    [[nodiscard]] UnitVoicesResult parseUnitVoices(std::string_view json);

    // Reads `path` from disk and parses it; the error's `file` is set to the path.
    [[nodiscard]] UnitVoicesResult readUnitVoices(const std::filesystem::path& path);

}
