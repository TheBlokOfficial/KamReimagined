#include <kr/data/libx_file.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <fstream>
#include <iterator>
#include <system_error>

namespace kr::data {

    namespace {

        constexpr std::string_view kBom = "\xEF\xBB\xBF";
        constexpr std::size_t kLocaleFieldCount = 7;

        std::string_view trim(std::string_view text) noexcept {
            constexpr std::string_view kSpace = " \t\r\n";
            const std::size_t first = text.find_first_not_of(kSpace);
            if (first == std::string_view::npos) {
                return {};
            }
            return text.substr(first, text.find_last_not_of(kSpace) - first + 1);
        }

        bool isLocaleCode(std::string_view text) noexcept {
            return text.size() == 3 && std::ranges::all_of(text, [](char c) { return c >= 'a' && c <= 'z'; });
        }

        // Calls `visit` for every non-empty line; CR, LF and CRLF all end a line.
        template <typename Visit> void forEachLine(std::string_view text, Visit&& visit) {
            std::size_t start = 0;
            while (start <= text.size()) {
                std::size_t end = text.find_first_of("\r\n", start);
                if (end == std::string_view::npos) {
                    end = text.size();
                }
                if (end > start) {
                    visit(text.substr(start, end - start));
                }
                start = end + 1;
            }
        }

        // Remake replaces `\n` first and `\\` afterwards, so `\\n` ends up as a backslash and a newline.
        std::string unescape(std::string_view text) {
            std::string newlines;
            newlines.reserve(text.size());
            for (std::size_t i = 0; i < text.size(); ++i) {
                if (text[i] == '\\' && i + 1 < text.size() && (text[i + 1] == 'n' || text[i + 1] == 'N')) {
                    newlines.push_back('\n');
                    ++i;
                } else {
                    newlines.push_back(text[i]);
                }
            }
            std::string result;
            result.reserve(newlines.size());
            for (std::size_t i = 0; i < newlines.size(); ++i) {
                result.push_back(newlines[i]);
                if (newlines[i] == '\\' && i + 1 < newlines.size() && newlines[i + 1] == '\\') {
                    ++i;
                }
            }
            return result;
        }

        template <typename Number> Number parseNumber(std::string_view text) noexcept {
            Number value{};
            const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
            return ec == std::errc{} && end == text.data() + text.size() ? value : Number{};
        }

        bool readWholeFile(const std::filesystem::path& path, std::string& out) {
            std::ifstream stream(path, std::ios::binary);
            if (!stream) {
                return false;
            }
            out.assign(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
            return !stream.bad();
        }

    }

    const std::string* TextLibrary::find(std::uint32_t id) const noexcept {
        if (id >= m_texts.size() || m_texts[id].empty()) {
            return nullptr;
        }
        return &m_texts[id];
    }

    void TextLibrary::set(std::uint32_t id, std::string text) {
        if (id > kMaxId) {
            return;
        }
        if (id >= m_texts.size()) {
            m_texts.resize(std::size_t{id} + 1);
        }
        m_texts[id] = std::move(text);
    }

    TextLibrary parseLibx(std::string_view utf8) {
        if (utf8.starts_with(kBom)) {
            utf8.remove_prefix(kBom.size());
        }
        TextLibrary library;
        forEachLine(utf8, [&library](std::string_view line) {
            const std::size_t colon = line.find(':');
            if (colon == std::string_view::npos) {
                return;
            }
            const std::string_view digits = trim(line.substr(0, colon));
            const bool numeric =
                !digits.empty() && std::ranges::all_of(digits, [](char c) { return c >= '0' && c <= '9'; });
            // Longer digit strings cannot be a valid id anyway; the limit keeps from_chars from overflowing.
            if (!numeric || digits.size() > 9) {
                return;
            }
            library.set(parseNumber<std::uint32_t>(digits), unescape(line.substr(colon + 1)));
        });
        return library;
    }

    std::string_view toString(TextFileError error) noexcept {
        switch (error) {
        case TextFileError::None:
            return "no error";
        case TextFileError::CannotReadFile:
            return "cannot read file";
        }
        return "unknown error";
    }

    LibxReadResult readLibx(const std::filesystem::path& path) {
        LibxReadResult result;
        std::string bytes;
        if (!readWholeFile(path, bytes)) {
            result.error = TextFileError::CannotReadFile;
            return result;
        }
        result.library = parseLibx(bytes);
        return result;
    }

    const LocaleInfo* LocaleList::find(std::string_view code) const noexcept {
        const auto it = std::ranges::find(locales, code, &LocaleInfo::code);
        return it != locales.end() ? &*it : nullptr;
    }

    LocaleList parseLocales(std::string_view text) {
        if (text.starts_with(kBom)) {
            text.remove_prefix(kBom.size());
        }
        LocaleList list;
        forEachLine(text, [&list](std::string_view line) {
            if (line.size() < 3 || line.starts_with("//")) {
                return;
            }
            std::array<std::string_view, kLocaleFieldCount> fields;
            std::size_t count = 0;
            while (count + 1 < kLocaleFieldCount) {
                const std::size_t comma = line.find(',');
                if (comma == std::string_view::npos) {
                    return;
                }
                fields[count++] = trim(line.substr(0, comma));
                line.remove_prefix(comma + 1);
            }
            fields[count] = trim(line);

            // The code is used to build file names, so anything but three lower-case letters is junk.
            // An empty fallback means none.
            if (!isLocaleCode(fields[0]) || (!fields[5].empty() && !isLocaleCode(fields[5]))) {
                return;
            }

            LocaleInfo info;
            info.code = fields[0];
            info.title = fields[1];
            info.codepage = parseNumber<int>(fields[2]);
            info.needsFullFonts = parseNumber<int>(fields[3]) != 0;
            info.flagSpriteId = parseNumber<int>(fields[4]);
            info.fallbackCode = fields[5];
            info.translatorCredit = fields[6];
            list.locales.push_back(std::move(info));
        });
        return list;
    }

    LocalesReadResult readLocales(const std::filesystem::path& path) {
        LocalesReadResult result;
        std::string bytes;
        if (!readWholeFile(path, bytes)) {
            result.error = TextFileError::CannotReadFile;
            return result;
        }
        result.list = parseLocales(bytes);
        return result;
    }

}
