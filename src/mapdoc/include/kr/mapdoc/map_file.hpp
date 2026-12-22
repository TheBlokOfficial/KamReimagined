#pragma once

#include <kr/content/kr_map.hpp>
#include <kr/content/match_assembly.hpp>
#include <kr/mapdoc/edit_rules.hpp>

#include <cstdint>
#include <filesystem>
#include <span>
#include <string_view>
#include <vector>

// How the edited map gets to disk. Names are UTF-8 plain file names; a map of name N in a folder F is
// F/N/N.krmap with its layer file. Every write returns the issues, empty on success, and drops the
// mission's scripted events, which the format does not store; the document itself is not changed.
namespace kr::mapdoc {

    // Fills in what a document read from the Remake map at `mapPath` lacks to be written: the locations and
    // who may take them from the .dat next to it, the flags from the .dat and the .txt. The title is the
    // map's file name, the author and description come from the .txt (a text given in several languages in
    // English; the short description only when there is no long one), cut to what a map may hold. Players
    // past the locations lose their colour, camera and computer settings, which belong to nobody. Without a
    // readable .dat the document is left as it is.
    void completeRemakeMap(content::MapDocument& document, const std::filesystem::path& mapPath,
                           const content::ImportData& importData);

    // Whether saving may write over the file the map was opened from: only a map of the project's own format,
    // so that a Remake map and a shipped one stay as they are.
    [[nodiscard]] bool savesInPlace(const std::filesystem::path& mapPath);

    // Writes over `krmapPath`, for which savesInPlace holds.
    [[nodiscard]] std::vector<content::MapIssue> saveMap(const content::MapDocument& document,
                                                         const std::filesystem::path& krmapPath,
                                                         const EditRules& rules);

    // Whether any of `mapDirs` already has a file or folder `name`, by the file system's idea of equal names.
    [[nodiscard]] bool isMapNameTaken(std::string_view name, std::span<const std::filesystem::path> mapDirs);

    // Writes a new map mapsDir/name/name.krmap. Refuses a taken name; a failed write leaves no folder.
    [[nodiscard]] std::vector<content::MapIssue> saveNewMap(const content::MapDocument& document,
                                                            const std::filesystem::path& mapsDir,
                                                            std::string_view name, const EditRules& rules);

    struct SaveResult {
        enum class Status : std::uint8_t {
            Written,   // `path` is where the map now lives
            NeedsName, // nothing written: the map may not be written over and no name was given
            NameTaken, // nothing written: another map has the name
            Failed     // `issues` says why
        };
        Status status = Status::Written;
        std::filesystem::path path = {};
        std::vector<content::MapIssue> issues = {};
    };

    // Saves the map opened from `mapPath`, empty for a new one. Without a `name`, or with the name of the
    // file at `mapPath`, writes over that file if savesInPlace holds. Any other name becomes a new map in the
    // first of `mapDirs` unless one of them has it already. `mapDirs` must not be empty.
    [[nodiscard]] SaveResult saveUnder(const content::MapDocument& document,
                                       const std::filesystem::path& mapPath, std::string_view name,
                                       std::span<const std::filesystem::path> mapDirs,
                                       const EditRules& rules);

    // The player a test match is played as: `active` if a human may take it or the map names no locations,
    // else the map's default human.
    [[nodiscard]] std::uint8_t tryPlayer(const content::MapDocument& document, std::uint8_t active) noexcept;

    // Writes the copy a test match plays to tryDir/name/name.krmap, in place of an earlier one. A `player`
    // with no house or unit starts with the whole map explored in the copy, or the fog would hide all of it.
    [[nodiscard]] std::vector<content::MapIssue> writeTryCopy(const content::MapDocument& document,
                                                              const std::filesystem::path& tryDir,
                                                              std::string_view name, std::uint8_t player,
                                                              const EditRules& rules);
    // The path writeTryCopy writes the .krmap to.
    [[nodiscard]] std::filesystem::path tryCopyPath(const std::filesystem::path& tryDir,
                                                    std::string_view name);
    // Deletes the copy at `krmapPath` (as tryCopyPath gave it) with its folder, and the folder above once
    // empty. Failures are ignored.
    void removeTryCopy(const std::filesystem::path& krmapPath);

}
