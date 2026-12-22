#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <span>
#include <string>
#include <string_view>

// Names of saves and maps, and renaming and deleting a map of the project's own format on disk. Names are
// UTF-8 plain file names; a map of name N in a maps folder F is F/N/N.krmap with its layer file.
namespace kr::content {

    // The longest name the player may type, in characters.
    inline constexpr std::size_t kMaxSaveNameLength = 40;

    // Whether a name may be given to a hand-made save or map: not empty, no leading or trailing space, none
    // of the characters Windows refuses in a file name (and no control character or char 176), no trailing
    // dot, not a reserved device name (CON, PRN, AUX, NUL, COM1-9, LPT1-9) and not an autosave stem
    // (`autosave`, `autosaveNN`), because the autosave rotation renames and deletes those files.
    [[nodiscard]] bool isValidSaveName(std::string_view name) noexcept;

    // Whether any of `mapDirs` already has a file or folder `name`, by the file system's idea of equal names.
    [[nodiscard]] bool isMapNameTaken(std::string_view name, std::span<const std::filesystem::path> mapDirs);

    // What renaming and deleting need from the system, which this module cannot reach.
    struct MapDisk {
        // Whether the path leads elsewhere (a symbolic link or a junction).
        std::function<bool(const std::filesystem::path&)> isLink;
        // Removes one file, to the recycle bin where there is one; false when it is still there.
        std::function<bool(const std::filesystem::path&)> discard;
    };

    // Whether the map of `mapPath` may be renamed and deleted: a .krmap named after its folder, which is a
    // real folder (no link) directly in one of `mapDirs` and holds no Remake map (.map or .dat) of that
    // name, as such a folder came with the game installation.
    [[nodiscard]] bool isOwnMap(const std::filesystem::path& mapPath,
                                std::span<const std::filesystem::path> mapDirs, const MapDisk& disk);

    struct MapFileResult {
        enum class Status : std::uint8_t {
            Done,
            NotOwnMap, // nothing changed: isOwnMap does not hold
            BadName,   // nothing changed: isValidSaveName refuses the name
            NameTaken, // nothing changed: one of the maps folders has the name
            Failed     // `reason` says why
        };
        Status status = Status::Done;
        std::string reason = {}; // of Failed, in English
    };

    // Renames the map's folder, the files named after it and the title stored in the .krmap if it has one.
    // The new folder is complete before the old map is removed, so a failure or an interruption leaves the
    // map under one of the two names or both. A Failed rename leaves the old map as it was.
    [[nodiscard]] MapFileResult renameMap(const std::filesystem::path& mapPath, std::string_view newName,
                                          std::span<const std::filesystem::path> mapDirs,
                                          const MapDisk& disk);

    // Discards the files named after the map, the .krmap first so that the map leaves the lists at once, and
    // then removes the folder if nothing else is in it. After Failed some of the files may be gone.
    [[nodiscard]] MapFileResult deleteMap(const std::filesystem::path& mapPath,
                                          std::span<const std::filesystem::path> mapDirs,
                                          const MapDisk& disk);

}
