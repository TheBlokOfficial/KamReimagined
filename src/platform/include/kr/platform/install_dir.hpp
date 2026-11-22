#pragma once

#include <filesystem>

namespace kr::platform {

    // Directory of the running executable, where the game's data, maps, settings and saves live. Empty when
    // the operating system cannot tell; callers then fall back to the working directory.
    [[nodiscard]] std::filesystem::path installDir();

}
