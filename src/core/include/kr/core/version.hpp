#pragma once

#include <string_view>

namespace kr::core {

    struct Version {
        int major;
        int minor;
        int patch;
    };

    [[nodiscard]] Version engineVersion() noexcept;
    [[nodiscard]] std::string_view engineName() noexcept;

    // "v0.1.0 (abc1234)", with "-dirty" after the commit for a modified tree and "unknown" without git. A
    // string literal, so it is safe to read from the crash handler. Defined by each executable, not by this
    // library: the shipped programs take the stamped one (kr_stamp_version in CMake), tests a fixed text, so
    // that a new commit relinks only the shipped programs.
    [[nodiscard]] const char* versionLabel() noexcept;

}
