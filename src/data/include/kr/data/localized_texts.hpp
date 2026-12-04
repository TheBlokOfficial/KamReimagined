#pragma once

#include <kr/data/libx_file.hpp>

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace kr::data {

    // Language lookup order of KaM Remake: the chosen language, its fallback from locales.txt (only
    // cze <-> svk have one), then English. Codes are not repeated, and a fallback or English missing from
    // locales.txt is left out. Empty when `languageCode` is not listed.
    [[nodiscard]] std::vector<std::string> languageChain(const LocaleList& locales,
                                                         std::string_view languageCode);

    // Texts of one chosen language with the fallbacks applied, looked up by Remake id.
    class LocalizedTexts {
    public:
        LocalizedTexts() = default;
        // `chain` in lookup order, first the chosen language.
        explicit LocalizedTexts(std::vector<TextLibrary> chain) : m_chain(std::move(chain)) {}

        // Adds a source after those already there (the game's own texts go behind Remake's).
        void append(TextLibrary library) { m_chain.push_back(std::move(library)); }

        // The first non-empty text along the chain; otherwise the visible error text
        // `~~~String <id> out of range!~~~` that Remake shows.
        [[nodiscard]] std::string text(std::uint32_t id) const;

        // text(id) with its first %s replaced by rg (Remake's Format); unchanged when it has none.
        [[nodiscard]] std::string text(std::uint32_t id, std::string_view arg) const;

        // nullptr when no language has the text.
        [[nodiscard]] const std::string* find(std::uint32_t id) const noexcept;

    private:
        std::vector<TextLibrary> m_chain;
    };

    // The texts of one map or mission: `<folder>/<stem>.<code>.libx` for every code of `languageChain` that
    // exists and reads, in chain order. Empty when none does.
    [[nodiscard]] LocalizedTexts loadMapTexts(const std::filesystem::path& folder, const std::string& stem,
                                              std::span<const std::string> languageChain);

    enum class LocalizedTextsError : std::uint8_t {
        None,
        CannotReadLocales, // <dataDir>/locales.txt missing or unreadable
        UnknownLanguage,   // the code is not listed in locales.txt
        CannotReadLibrary, // text.<code>.libx of the chosen language is missing or unreadable
    };

    [[nodiscard]] std::string_view toString(LocalizedTextsError error) noexcept;

    struct LocalizedTextsResult {
        LocalizedTextsError error = LocalizedTextsError::None;
        std::string detail;   // file or language code the error is about
        LocalizedTexts texts; // meaningful only when ok()

        [[nodiscard]] bool ok() const noexcept { return error == LocalizedTextsError::None; }
    };

    // Loads the texts of `languageCode` from a KaM Remake `data` directory: locales.txt and, for every
    // language of its chain, text/text.<code>.libx. Only the chosen language's file is required; missing
    // files of the fallback languages are skipped, as in Remake.
    [[nodiscard]] LocalizedTextsResult loadLocalizedTexts(const std::filesystem::path& dataDir,
                                                          std::string_view languageCode);

}
