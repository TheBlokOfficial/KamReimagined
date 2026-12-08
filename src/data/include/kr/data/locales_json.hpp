#pragma once

#include <kr/data/json.hpp>
#include <kr/data/libx_file.hpp>

#include <filesystem>
#include <string>
#include <string_view>

namespace kr::data {

    // texts/locales.json of the runtime packs (docs/design/runtime-packs.md): the language list the importer
    // converts from Remake's locales.txt, `{"format": 1, "locales": [{"code", "title", "codepage",
    // "needsFullFonts", "flagSpriteId", "fallbackCode", "translatorCredit"}, ...]}` in file order. An empty
    // `fallbackCode` means none.
    inline constexpr std::uint32_t kLocalesJsonFormat = 1;

    [[nodiscard]] std::string writeLocalesJson(const LocaleList& list);

    struct LocalesJsonResult {
        LocaleList list; // meaningful only when ok()
        JsonError error;

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    // Codes (and a non-empty fallback code) must be three lower-case letters, as parseLocales requires: they
    // become part of a file name.
    [[nodiscard]] LocalesJsonResult parseLocalesJson(std::string_view json);

    // Reads `path` from disk and parses it; the error's `file` is set to the path.
    [[nodiscard]] LocalesJsonResult readLocalesJson(const std::filesystem::path& path);

}
