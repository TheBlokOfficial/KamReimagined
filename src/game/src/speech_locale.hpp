#pragma once

#include <filesystem>
#include <span>
#include <string>

namespace kr::game {

    // The unit-voice folder `<speechRoot>/<code>` for the first code of `languageChain` (the text language,
    // its fallback, English) whose folder exists, as KaM Remake picks it; empty when none exists. Reads the
    // file system, no other state.
    [[nodiscard]] std::filesystem::path speechFolder(const std::filesystem::path& speechRoot,
                                                     std::span<const std::string> languageChain);

}
