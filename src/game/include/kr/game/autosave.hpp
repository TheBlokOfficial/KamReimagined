#pragma once

#include <kr/content/save_file.hpp>

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace kr::game {

    // Remake's defaults (autosave every 600 ticks, also at tick 0 for solo, the newest 5 kept); its options
    // allow 300..6000 and 1..50, which have no settings rows yet.
    inline constexpr std::uint32_t kAutosaveInterval = 600;
    inline constexpr int kAutosaveCount = 5;

    // Whether opening the match at this world tick triggers an autosave. Loaded and network matches
    // skip the startup write.
    [[nodiscard]] constexpr bool autosaveOnOpen(std::uint64_t tick, bool networkMatch) noexcept {
        return tick == 0 && !networkMatch;
    }

    // The stem of the save a passed return vote writes in the multiplayer saves directory.
    inline constexpr std::string_view kPausedSaveName = "paused";

    // "autosave01" for 1: the stem of the autosave file kept in place `index` (1 = newest).
    [[nodiscard]] std::string autosaveName(int index);

    // One file step of the rotation, by stem; an empty `to` deletes `from`.
    struct AutosaveStep {
        std::string from;
        std::string to;

        friend bool operator==(const AutosaveStep&, const AutosaveStep&) = default;
    };

    // What turns a fresh "autosave" into "autosave01" while keeping `count` autosaves: drop the oldest, move
    // each one place older, newest last. A step whose `from` is missing is skipped.
    [[nodiscard]] std::vector<AutosaveStep> autosaveRotation(int count);

    // Writes `save` as `<savesDir>/<name>.krsave`, creating the directory; false when it could not be
    // written.
    [[nodiscard]] bool writeNamedSave(const std::filesystem::path& savesDir, const std::string& name,
                                      const content::SaveFile& save);

    // Writes `save` as `<savesDir>/autosave.krsave` (through a temp file), creating the directory, then
    // applies autosaveRotation(count). False when the save could not be written; the older autosaves then
    // stay as they were.
    [[nodiscard]] bool writeAutosave(const std::filesystem::path& savesDir, const content::SaveFile& save,
                                     int count = kAutosaveCount);

    // "desync_<tick>_<saveTime>": the stem of the diagnostic save a desync found at `tick` writes, with
    // `saveTime` in seconds since the Unix epoch. No autosave stem has this shape, so the rotation never
    // removes one; a match freezes at its first desync, so two of them never share a name.
    [[nodiscard]] std::string diagnosticSaveName(std::uint64_t tick, std::int64_t saveTime);

    // What writeDiagnosticSave() did.
    struct DiagnosticSaveResult {
        std::filesystem::path path; // the file meant, also when it could not be written
        std::string error;          // why it could not be written; empty when it was
    };

    // Writes `save` as `<savesDir>/<diagnosticSaveName(tick, save.header.saveTime)>.krsave`, creating the
    // directory. A failure is reported in the result, never thrown.
    [[nodiscard]] DiagnosticSaveResult writeDiagnosticSave(const std::filesystem::path& savesDir,
                                                           std::uint64_t tick, const content::SaveFile& save);

}
