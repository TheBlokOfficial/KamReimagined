#pragma once

#include <kr/content/save_file.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace kr::menu {

    struct SaveEntry {
        std::filesystem::path path;
        std::string name; // the file stem
        content::SaveStatus status = content::SaveStatus::Unreadable;
        std::optional<content::SaveHeader> header; // with Ok, and with Incompatible when the container reads
    };

    // The saves of a folder with their loadability, shared by the main Load page and the in-game one.
    struct SaveCatalog {
        // Every `.krsave` of `dir` by file name, headers only. `fingerprint` is the running game's
        // content::rulesFingerprint(); without it (a silent run) no save is loadable.
        [[nodiscard]] static std::vector<SaveEntry> scan(const std::filesystem::path& dir,
                                                         std::optional<std::uint64_t> fingerprint);

        // The game time of a save as H:MM:SS.
        [[nodiscard]] static std::string gameTime(std::uint32_t ticks);

        // `text` in Remake's red for a save the running game cannot load.
        [[nodiscard]] static std::string markInvalid(const std::string& text);
    };

}
