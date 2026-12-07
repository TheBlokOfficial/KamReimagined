#pragma once

#include <filesystem>

namespace kr::platform {

    // Makes a crash (access violation and other SEH faults, abort including a failed assert, std::terminate)
    // append a report to `logPath`: the reason, the build, and the call stack as module+offset per frame,
    // with an address that `addr2line -e <exe>` resolves offline. Stderr is teed, so the last of it (the
    // assert text) lands in the report while still reaching the console. Call once, first thing in main. Only
    // Windows x64 has an implementation; elsewhere this does nothing.
    void installCrashHandler(const std::filesystem::path& logPath);

}
