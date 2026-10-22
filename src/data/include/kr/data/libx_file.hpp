#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace kr::data {

    // Readers for the KaM Remake text files (docs/research/kam-remake/gui-texts.md): `text.<code>.libx` and
    // `locales.txt`.

    // Texts of one language by Remake id. A text that is missing or empty is "absent" (Remake treats both the
    // same, so lookups can fall through to another language).
    class TextLibrary {
    public:
        // Highest id the reader keeps; Remake's ids are Words and the shipped files stay below 2048.
        static constexpr std::uint32_t kMaxId = 65535;

        // nullptr when absent.
        [[nodiscard]] const std::string* find(std::uint32_t id) const noexcept;

        [[nodiscard]] std::size_t idCount() const noexcept { return m_texts.size(); } // highest id + 1

        void set(std::uint32_t id, std::string text); // ids above kMaxId are ignored

    private:
        std::vector<std::string> m_texts;
    };

    // UTF-8 bytes of a .libx file. Lines are `<id>:<text>` (CR, LF or CRLF); lines without a numeric id
    // before the first ':' are ignored, a later line with the same id wins. A leading BOM is skipped.
    // In the text `\n` (any case) becomes a newline and `\\` a backslash. `|` is left alone: it is a line
    // break only for the text controls.
    [[nodiscard]] TextLibrary parseLibx(std::string_view utf8);

    enum class TextFileError : std::uint8_t {
        None,
        CannotReadFile, // file missing or unreadable
    };

    [[nodiscard]] std::string_view toString(TextFileError error) noexcept;

    struct LibxReadResult {
        TextFileError error = TextFileError::None;
        TextLibrary library; // meaningful only when ok()

        [[nodiscard]] bool ok() const noexcept { return error == TextFileError::None; }
    };

    [[nodiscard]] LibxReadResult readLibx(const std::filesystem::path& path);

    struct LocaleInfo {
        std::string code; // three lower-case letters, the middle part of text.<code>.libx
        std::string title;
        int codepage = 0;
        bool needsFullFonts = false;
        int flagSpriteId = 0;
        std::string fallbackCode; // empty when none
        std::string translatorCredit;
    };

    // `locales.txt`: `Code, Title, Codepage, FullFonts, FlagSpriteID, FallbackLocale, TranslatorCredit` per
    // line (the last field takes the rest of the line). Lines shorter than 3 characters, starting with `//`
    // or with fewer than 7 fields are skipped, and so are lines whose code, or non-empty fallback code, is
    // not three lower-case letters (the code becomes part of a file name).
    struct LocaleList {
        std::vector<LocaleInfo> locales;

        // nullptr when `code` is not listed.
        [[nodiscard]] const LocaleInfo* find(std::string_view code) const noexcept;
    };

    [[nodiscard]] LocaleList parseLocales(std::string_view text);

    struct LocalesReadResult {
        TextFileError error = TextFileError::None;
        LocaleList list; // meaningful only when ok()

        [[nodiscard]] bool ok() const noexcept { return error == TextFileError::None; }
    };

    [[nodiscard]] LocalesReadResult readLocales(const std::filesystem::path& path);

}
