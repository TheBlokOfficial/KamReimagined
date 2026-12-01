#include <kr/menu/save_name.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <string>

namespace kr::menu {

    namespace {

        constexpr std::string_view kForbiddenChars = "\\/:*?\"<>|";
        constexpr unsigned char kDegreeSign = 176;
        constexpr std::string_view kAutosaveStem = "autosave";
        constexpr std::array<std::string_view, 4> kDeviceNames = {"con", "prn", "aux", "nul"};

        [[nodiscard]] std::string lower(std::string_view text) {
            std::string result(text);
            std::ranges::transform(result, result.begin(),
                                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return result;
        }

        [[nodiscard]] bool isDeviceName(const std::string& stem) {
            if (std::ranges::find(kDeviceNames, stem) != kDeviceNames.end()) {
                return true;
            }
            return stem.size() == 4 && (stem.starts_with("com") || stem.starts_with("lpt")) &&
                   stem[3] >= '1' && stem[3] <= '9';
        }

        [[nodiscard]] bool isAutosaveStem(const std::string& stem) {
            if (!stem.starts_with(kAutosaveStem)) {
                return false;
            }
            const std::string_view rest = std::string_view(stem).substr(kAutosaveStem.size());
            return rest.empty() || (rest.size() == 2 && std::isdigit(static_cast<unsigned char>(rest[0])) &&
                                    std::isdigit(static_cast<unsigned char>(rest[1])));
        }

    }

    bool isValidSaveName(std::string_view name) noexcept {
        if (name.empty() || name.front() == ' ' || name.back() == ' ' || name.back() == '.') {
            return false;
        }
        const bool badChar = std::ranges::any_of(name, [](char c) {
            const auto byte = static_cast<unsigned char>(c);
            return byte < 0x20 || byte == 0x7F || byte == kDegreeSign ||
                   kForbiddenChars.find(c) != std::string_view::npos;
        });
        if (badChar) {
            return false;
        }
        // Windows reserves the device name before the first dot too ("con.krsave" is the console).
        const std::string stem = lower(name.substr(0, name.find('.')));
        return !isDeviceName(stem) && !isAutosaveStem(lower(name));
    }

}
