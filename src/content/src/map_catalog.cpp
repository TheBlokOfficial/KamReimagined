#include <kr/content/map_catalog.hpp>

#include <algorithm>
#include <system_error>

namespace kr::content {

    namespace {

        char lowerAscii(char c) {
            return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
        }

        std::string lowered(std::string text) {
            std::transform(text.begin(), text.end(), text.begin(), lowerAscii);
            return text;
        }

        bool nameLess(const MapEntry& a, const MapEntry& b) {
            const std::string left = lowered(a.name);
            const std::string right = lowered(b.name);
            return left != right ? left < right : a.name < b.name;
        }

    }

    MapCatalog MapCatalog::scan(const std::filesystem::path& mapsDir) {
        MapCatalog catalog;
        std::error_code error;
        std::filesystem::directory_iterator it(mapsDir, error);
        if (error) {
            return catalog;
        }
        for (const std::filesystem::directory_iterator end; it != end; it.increment(error)) {
            if (error) {
                break;
            }
            std::error_code entryError;
            if (!it->is_directory(entryError)) {
                continue;
            }
            const std::string name = it->path().filename().string();
            const std::filesystem::path mapPath = it->path() / (name + ".map");
            const std::filesystem::path datPath = it->path() / (name + ".dat");
            if (std::filesystem::is_regular_file(mapPath, entryError) &&
                std::filesystem::is_regular_file(datPath, entryError)) {
                catalog.m_maps.push_back({name, mapPath});
            }
        }
        std::sort(catalog.m_maps.begin(), catalog.m_maps.end(), nameLess);
        return catalog;
    }

}
