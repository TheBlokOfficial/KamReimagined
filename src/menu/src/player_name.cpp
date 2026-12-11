#include <kr/menu/player_name.hpp>

namespace kr::menu {

    namespace {

        constexpr std::string_view kBlanks = " \t\r\n";

        std::string_view trimmed(std::string_view text) {
            const std::size_t first = text.find_first_not_of(kBlanks);
            if (first == std::string_view::npos) {
                return {};
            }
            return text.substr(first, text.find_last_not_of(kBlanks) - first + 1);
        }

        bool hasIllegalPart(std::string_view name) {
            for (const char c : name) {
                const auto code = static_cast<unsigned char>(c);
                if (code < 32 || code > 126 || c == '|') {
                    return true;
                }
            }
            // These pairs are markup of the chat and the lobby, which a name must not smuggle in.
            for (const std::string_view pair : {"[$", "[]", "<$"}) {
                if (name.find(pair) != std::string_view::npos) {
                    return true;
                }
            }
            return false;
        }

    }

    NameError validatePlayerName(std::string_view name, std::span<const std::string> reserved) {
        if (name.empty() || name != trimmed(name)) {
            return NameError::Blank;
        }
        for (const std::string& text : reserved) {
            if (name == trimmed(text)) {
                return NameError::Reserved;
            }
        }
        if (name.size() > kPlayerNameMaxLength) {
            return NameError::TooLong;
        }
        return hasIllegalPart(name) ? NameError::Illegal : NameError::None;
    }

}
