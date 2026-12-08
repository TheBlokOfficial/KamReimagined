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
    // string literal, so it is safe to read from the crash handler.
    [[nodiscard]] const char* versionLabel() noexcept;

}
