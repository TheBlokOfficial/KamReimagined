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

}
