#pragma once

#include <kr/data/json.hpp>
#include <kr/data/libx_file.hpp>

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace kr::data {

    // The game's own UI strings (assets_src/texts/ui_texts.json), which Remake's libx files do not have.
    // Ids start at kOwnTextBase, above the highest id of every shipped libx (1604).
    //
    // File format: {"<id>": {"eng": "...", "pol": "..."}, ...}. The id is a decimal number at or above
    // kOwnTextBase; the language codes are those of locales.txt. A language may omit a text.
    inline constexpr std::uint32_t kOwnTextBase = 10000;

    inline constexpr std::uint32_t kTextFullscreenBorderless = kOwnTextBase + 1;
    inline constexpr std::uint32_t kTextReimagined = kOwnTextBase + 2;
    inline constexpr std::uint32_t kTextSaveIncompatible = kOwnTextBase + 3;
    inline constexpr std::uint32_t kTextSaveUnreadable = kOwnTextBase + 4;
    inline constexpr std::uint32_t kTextUiScale = kOwnTextBase + 5;
    inline constexpr std::uint32_t kTextAuto = kOwnTextBase + 6;
    inline constexpr std::uint32_t kTextDynamicFog = kOwnTextBase + 7;
    inline constexpr std::uint32_t kTextDeveloperMode = kOwnTextBase + 9;
    inline constexpr std::uint32_t kTextMasterServerOffline = kOwnTextBase + 10;
    inline constexpr std::uint32_t kTextNetworkUnavailable = kOwnTextBase + 11;
    inline constexpr std::uint32_t kTextNoNetwork = kOwnTextBase + 12;
    // "Desync detected at tick %d." the first sentence of the desync overlay; %d is the tick.
    inline constexpr std::uint32_t kTextDesync = kOwnTextBase + 13;
    // "Diagnostic save: %s" the desync overlay's line under it; %s is the file's path.
    inline constexpr std::uint32_t kTextDiagnosticSave = kOwnTextBase + 14;
    // The same line when that file could not be written.
    inline constexpr std::uint32_t kTextDiagnosticSaveFailed = kOwnTextBase + 15;
    // The map editor: the button of the view layers, the problem count and the note on an empty page.
    inline constexpr std::uint32_t kTextEditorLayers = kOwnTextBase + 16;
    inline constexpr std::uint32_t kTextEditorProblems = kOwnTextBase + 17;
    inline constexpr std::uint32_t kTextEditorNotReady = kOwnTextBase + 18;
    // The word before the height of the pointer's tile, over the map.
    inline constexpr std::uint32_t kTextEditorHeight = kOwnTextBase + 19;
    // The button that plays the edited map.
    inline constexpr std::uint32_t kTextEditorTry = kOwnTextBase + 20;

    struct OwnTextsResult {
        // One library per code of the requested chain, in that order; meaningful only when ok().
        std::vector<TextLibrary> libraries;
        JsonError error;

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    // `minId` is the lowest id accepted: kOwnTextBase for our own file, 0 for the game texts the importer
    // converts from the libx files (texts/game_texts.<code>.json, one language per file).
    [[nodiscard]] OwnTextsResult parseOwnTexts(std::string_view json, const std::vector<std::string>& chain,
                                               std::uint32_t minId = kOwnTextBase);

    // Reads `path` from disk and parses it; the error's `file` is set to the path.
    [[nodiscard]] OwnTextsResult readOwnTexts(const std::filesystem::path& path,
                                              const std::vector<std::string>& chain,
                                              std::uint32_t minId = kOwnTextBase);

    // The file text for one language in the shape above: ids ascending, absent texts left out.
    [[nodiscard]] std::string writeOwnTexts(std::string_view code, const TextLibrary& library);

}
