#include "speech_locale.hpp"

#include <system_error>

namespace kr::game {

    std::filesystem::path speechFolder(const std::filesystem::path& speechRoot,
                                       std::span<const std::string> languageChain) {
        for (const std::string& code : languageChain) {
            std::error_code error;
            if (std::filesystem::is_directory(speechRoot / code, error)) {
                return speechRoot / code;
            }
        }
        return {};
    }

}
