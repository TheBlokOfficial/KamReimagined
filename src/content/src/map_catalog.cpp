#include <kr/content/map_catalog.hpp>
#include <kr/data/map_file.hpp>
#include <kr/data/mission_script.hpp>

#include <algorithm>
#include <system_error>
#include <utility>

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

    std::string mapSizeText(int sizeX, int sizeY) {
        struct SizeClass {
            long long side;
            const char* text;
        };
        constexpr SizeClass kClasses[] = {{48, "XS"}, {80, "S"},   {128, "M"},
                                          {176, "L"}, {224, "XL"}, {320, "XXL"}};
        const long long area = static_cast<long long>(sizeX) * sizeY;
        if (area > 0) {
            for (const SizeClass& sizeClass : kClasses) {
                if (area <= sizeClass.side * sizeClass.side) {
                    return sizeClass.text;
                }
            }
        }
        return "???";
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
            if (!std::filesystem::is_regular_file(mapPath, entryError) ||
                !std::filesystem::is_regular_file(datPath, entryError)) {
                continue;
            }
            const data::MissionReadResult mission = data::readMission(datPath);
            const data::MapReadResult header = data::readMapSize(mapPath);
            if (!mission.ok() || !header.ok()) {
                continue;
            }
            MapEntry entry{name, mapPath};
            entry.sizeX = header.file.verticesX;
            entry.sizeY = header.file.verticesY;
            bool hasLocCount = false;
            for (const data::MissionCommand& command : mission.script.commands) {
                if (command.name == "SET_MAX_PLAYER" && !hasLocCount) {
                    entry.locCount = command.param(0).value_or(0);
                    hasLocCount = true;
                } else if (command.name == "SET_TACTIC") {
                    entry.fightMode = true;
                }
            }
            catalog.m_maps.push_back(std::move(entry));
        }
        std::sort(catalog.m_maps.begin(), catalog.m_maps.end(), nameLess);
        return catalog;
    }

}
