#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace kr::data {

    // Reader for KaM / KaM Remake mission scripts (.dat), docs/research/kam-remake/data-formats.md.
    //
    // A script is text "!COMMAND p1 p2 ..." with up to kMissionMaxParams parameters per command. Original
    // files are XOR-ed with 0xEF; KaM Remake detects that by statistics instead of a header: when fewer than
    // 20% of the bytes are tab, CR, LF, '0'..'9', space or '!', every byte is XOR-ed. Tabs and line ends then
    // become spaces, and runs of spaces or of '!' collapse to one character.
    //
    // The result is a neutral list of commands in file order: names and numbers only, no game semantics
    // (coordinates stay 0-based as in the file, unknown commands are kept).

    inline constexpr std::size_t kMissionMaxParams = 6; // KaM Remake TokenizeScript(..., 6, ...)
    inline constexpr std::size_t kMissionMaxFileBytes = std::size_t{16} << 20;

    struct MissionCommand {
        std::string name; // without the leading '!', e.g. "SET_STREET"
        // Parameters in file order, at most kMissionMaxParams; nullopt where the token is not a decimal
        // integer that fits int32. Tokens after the last one read are not part of any command.
        std::vector<std::optional<std::int32_t>> params;
        std::string text; // the first parameter when it is not an integer (SET_MAP file name), else empty

        // nullopt when the parameter is missing or not an integer.
        [[nodiscard]] std::optional<std::int32_t> param(std::size_t index) const noexcept {
            return index < params.size() ? params[index] : std::nullopt;
        }
    };

    struct MissionScript {
        bool encoded = false; // the file was XOR-ed with 0xEF
        std::vector<MissionCommand> commands;
    };

    enum class MissionError : std::uint8_t {
        None,
        CannotReadFile, // file missing, unreadable or larger than kMissionMaxFileBytes
        EmptyFile,      // KaM Remake refuses empty mission files
    };

    [[nodiscard]] std::string_view toString(MissionError error) noexcept;

    struct MissionReadResult {
        MissionError error = MissionError::None;
        std::string message;  // empty on success
        MissionScript script; // meaningful only when ok()

        [[nodiscard]] bool ok() const noexcept { return error == MissionError::None; }
    };

    // The decoding step alone: XOR detection and whitespace normalisation of the raw file bytes.
    [[nodiscard]] std::string decodeMissionText(std::span<const std::byte> fileBytes, bool& encoded);

    // Splits normalised text into commands.
    [[nodiscard]] std::vector<MissionCommand> tokenizeMission(std::string_view text);

    // Decodes and tokenizes a whole .dat file held in memory.
    [[nodiscard]] MissionReadResult parseMission(std::span<const std::byte> fileBytes);

    // Reads `path` from disk and parses it.
    [[nodiscard]] MissionReadResult readMission(const std::filesystem::path& path);

}
