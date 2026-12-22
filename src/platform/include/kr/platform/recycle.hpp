#pragma once

#include <filesystem>

namespace kr::platform {

    // Moves one file to the operating system's recycle bin, so the player can restore it. False when the
    // system could not (error, missing file, or a platform without a bin); the file is then kept, never
    // deleted for good.
    [[nodiscard]] bool moveToRecycleBin(const std::filesystem::path& path);

    // Whether `path` itself leads elsewhere: a symbolic link, or on Windows a junction, which
    // std::filesystem does not tell from a folder. False for a missing path.
    [[nodiscard]] bool isLink(const std::filesystem::path& path);

}
