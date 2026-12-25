#include "map_path.hpp"

#include <array>
#include <cctype>
#include <string_view>
#include <system_error>
#include <utility>

namespace kr::game {

    namespace {

        constexpr std::string_view kMapsPrefix = "maps:";
        constexpr std::string_view kMapsMpPrefix = "mapsmp:";
        constexpr std::string_view kCampaignsPrefix = "campaigns:";
        constexpr std::string_view kMapsDlPrefix = "mapsdl:";

        std::array<std::pair<std::string_view, const std::filesystem::path*>, 4>
        prefixed(const MapRoots& roots) {
            return {{{kMapsPrefix, &roots.maps},
                     {kMapsMpPrefix, &roots.mapsMp},
                     {kCampaignsPrefix, &roots.campaigns},
                     {kMapsDlPrefix, &roots.mapsDl}}};
        }

        bool sameComponent(const std::filesystem::path& a, const std::filesystem::path& b) {
#ifdef _WIN32
            // Windows file names are case-insensitive; the game folder may be written as "maps" or "Maps".
            const std::string left = a.generic_string();
            const std::string right = b.generic_string();
            if (left.size() != right.size()) {
                return false;
            }
            for (std::size_t i = 0; i < left.size(); ++i) {
                if (std::tolower(static_cast<unsigned char>(left[i])) !=
                    std::tolower(static_cast<unsigned char>(right[i]))) {
                    return false;
                }
            }
            return true;
#else
            return a == b;
#endif
        }

        // `file` below `base` as the components after `base`; nullopt when it is not strictly below.
        std::optional<std::string> below(const std::filesystem::path& file,
                                         const std::filesystem::path& base) {
            auto fileIt = file.begin();
            for (auto baseIt = base.begin(); baseIt != base.end(); ++baseIt, ++fileIt) {
                if (fileIt == file.end() || !sameComponent(*fileIt, *baseIt)) {
                    return std::nullopt;
                }
            }
            std::filesystem::path rest;
            for (; fileIt != file.end(); ++fileIt) {
                rest /= *fileIt;
            }
            if (rest.empty()) {
                return std::nullopt;
            }
            return rest.generic_string();
        }

    }

    std::string storeMapPath(const std::string& mapPath, const MapRoots& roots) {
        if (mapPath.empty()) {
            return mapPath;
        }
        std::error_code error;
        const std::filesystem::path file = std::filesystem::absolute(mapPath, error).lexically_normal();
        if (error) {
            return mapPath;
        }
        for (const auto& [prefix, root] : prefixed(roots)) {
            const std::filesystem::path base = std::filesystem::absolute(*root, error).lexically_normal();
            if (error) {
                continue;
            }
            if (const std::optional<std::string> rest = below(file, base)) {
                return std::string(prefix) + *rest;
            }
        }
        return mapPath;
    }

    std::optional<std::string> resolveMapPath(const std::string& stored, const MapRoots& roots) {
        for (const auto& [prefix, root] : prefixed(roots)) {
            if (!stored.starts_with(prefix)) {
                continue;
            }
            const std::filesystem::path rest(stored.substr(prefix.size()));
            if (rest.empty() || rest.is_absolute() || rest.has_root_name() || rest.has_root_directory()) {
                return std::nullopt;
            }
            // Normalised, a path that stays inside its folder never starts with "..".
            const std::filesystem::path normal = rest.lexically_normal();
            if (normal.empty() || normal == "." || *normal.begin() == "..") {
                return std::nullopt;
            }
            return (*root / normal).string();
        }
        return stored;
    }

}
