#pragma once

#include <filesystem>

namespace kr::platform {

    // For the windowed (GUI subsystem) build, which has no stderr of its own: when the process has no
    // console, points stderr at `path` (truncated each run) so warnings, load timings and the crash handler's
    // stderr section survive. Does nothing when a console is attached or off Windows. Call before
    // installCrashHandler.
    void redirectStderrWithoutConsole(const std::filesystem::path& path);

}
