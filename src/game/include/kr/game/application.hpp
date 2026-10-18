#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace kr::game {

struct ApplicationOptions {
    // --frames N: quit with exit code 0 after N rendered frames (smoke tests, CI).
    std::optional<std::int64_t> maxFrames;
};

struct CommandLineResult {
    ApplicationOptions options;
    std::string error; // empty on success

    [[nodiscard]] bool ok() const noexcept { return error.empty(); }
};

// Parses the arguments after the program name. Unknown arguments are an error, so typos are not ignored.
[[nodiscard]] CommandLineResult parseCommandLine(std::span<const std::string_view> args);

// Opens the game window and runs the main loop: fixed 10 Hz simulation ticks, rendering every frame.
// Returns the process exit code (0 = closed normally or frame limit reached).
[[nodiscard]] int runApplication(const ApplicationOptions& options);

} // namespace kr::game
