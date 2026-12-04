#include <kr/data/localized_texts.hpp>

#include <algorithm>
#include <utility>

namespace kr::data {

    namespace {

        constexpr std::string_view kDefaultLanguage = "eng";

        void appendOnce(std::vector<std::string>& chain, std::string_view code) {
            if (!code.empty() && std::ranges::find(chain, code) == chain.end()) {
                chain.emplace_back(code);
            }
        }

    }

    std::vector<std::string> languageChain(const LocaleList& locales, std::string_view languageCode) {
        const LocaleInfo* chosen = locales.find(languageCode);
        if (chosen == nullptr) {
            return {};
        }
        std::vector<std::string> chain;
        appendOnce(chain, chosen->code);
        // Like Remake, only locales listed in locales.txt join the chain; the code ends up in a file path.
        if (locales.find(chosen->fallbackCode) != nullptr) {
            appendOnce(chain, chosen->fallbackCode);
        }
        if (locales.find(kDefaultLanguage) != nullptr) {
            appendOnce(chain, kDefaultLanguage);
        }
        return chain;
    }

    LocalizedTexts loadMapTexts(const std::filesystem::path& folder, const std::string& stem,
                                std::span<const std::string> languageChain) {
        std::vector<TextLibrary> libraries;
        for (const std::string& code : languageChain) {
            LibxReadResult libx = readLibx(folder / (stem + "." + code + ".libx"));
            if (libx.ok()) {
                libraries.push_back(std::move(libx.library));
            }
        }
        return LocalizedTexts(std::move(libraries));
    }

    const std::string* LocalizedTexts::find(std::uint32_t id) const noexcept {
        for (const TextLibrary& library : m_chain) {
            if (const std::string* text = library.find(id)) {
                return text;
            }
        }
        return nullptr;
    }

    std::string LocalizedTexts::text(std::uint32_t id) const {
        if (const std::string* found = find(id)) {
            return *found;
        }
        return "~~~String " + std::to_string(id) + " out of range!~~~";
    }

    std::string LocalizedTexts::text(std::uint32_t id, std::string_view arg) const {
        std::string result = text(id);
        const std::size_t at = result.find("%s");
        if (at != std::string::npos) {
            result.replace(at, 2, arg);
        }
        return result;
    }

    std::string_view toString(LocalizedTextsError error) noexcept {
        switch (error) {
        case LocalizedTextsError::None:
            return "no error";
        case LocalizedTextsError::CannotReadLocales:
            return "cannot read locales.txt";
        case LocalizedTextsError::UnknownLanguage:
            return "language not listed in locales.txt";
        case LocalizedTextsError::CannotReadLibrary:
            return "cannot read text library";
        }
        return "unknown error";
    }

    LocalizedTextsResult loadLocalizedTexts(const std::filesystem::path& dataDir,
                                            std::string_view languageCode) {
        LocalizedTextsResult result;

        const std::filesystem::path localesPath = dataDir / "locales.txt";
        const LocalesReadResult locales = readLocales(localesPath);
        if (!locales.ok()) {
            result.error = LocalizedTextsError::CannotReadLocales;
            result.detail = localesPath.string();
            return result;
        }
        const std::vector<std::string> chain = languageChain(locales.list, languageCode);
        if (chain.empty()) {
            result.error = LocalizedTextsError::UnknownLanguage;
            result.detail = std::string(languageCode);
            return result;
        }

        std::vector<TextLibrary> libraries;
        for (const std::string& code : chain) {
            const std::filesystem::path path = dataDir / "text" / ("text." + code + ".libx");
            LibxReadResult library = readLibx(path);
            if (!library.ok()) {
                // Only the chosen language is required; Remake skips missing files of the later languages.
                if (!libraries.empty()) {
                    continue;
                }
                result.error = LocalizedTextsError::CannotReadLibrary;
                result.detail = path.string();
                return result;
            }
            libraries.push_back(std::move(library.library));
        }
        result.texts = LocalizedTexts(std::move(libraries));
        return result;
    }

}
