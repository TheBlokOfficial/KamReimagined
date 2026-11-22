#include <kr/content/map_catalog.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/data/map_file.hpp>
#include <kr/data/map_info_file.hpp>
#include <kr/data/mission_script.hpp>

#include <algorithm>
#include <optional>
#include <system_error>
#include <utility>
#include <vector>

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

    namespace {

        MapTextInfo readTexts(const std::filesystem::path& folder, const std::string& name,
                              std::span<const std::string> languageChain) {
            MapTextInfo texts;
            const std::optional<data::MapInfoFile> info = data::readMapInfo(folder / (name + ".txt"));
            if (!info) {
                return texts;
            }
            // Only the chain's files that exist; a text missing in the first language falls to the next.
            std::vector<data::TextLibrary> libraries;
            if (info->smallDescLibx >= 0 || info->bigDescLibx >= 0) {
                for (const std::string& code : languageChain) {
                    data::LibxReadResult libx = data::readLibx(folder / (name + "." + code + ".libx"));
                    if (libx.ok()) {
                        libraries.push_back(std::move(libx.library));
                    }
                }
            }
            const data::LocalizedTexts localized(std::move(libraries));
            const auto resolve = [&localized](const std::string& literal, int id) {
                const std::string* text = id >= 0 ? localized.find(static_cast<std::uint32_t>(id)) : nullptr;
                return text != nullptr ? *text : literal;
            };
            texts.smallDesc = resolve(info->smallDesc, info->smallDescLibx);
            texts.bigDesc = resolve(info->bigDesc, info->bigDescLibx);
            texts.author = info->author;
            texts.version = info->version;
            texts.playableAsSp = info->playableAsSp;
            texts.special = info->special;
            texts.blockColorSelection = info->blockColorSelection;
            return texts;
        }

    }

    std::string mapSubText(const std::string& smallDesc) {
        return smallDesc.substr(0, smallDesc.find('|'));
    }

    MapCatalog MapCatalog::scan(const std::filesystem::path& mapsDir,
                                std::span<const std::string> languageChain) {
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
            MapEntry entry;
            entry.name = name;
            entry.mapPath = mapPath;
            entry.sizeX = header.file.verticesX;
            entry.sizeY = header.file.verticesY;
            entry.texts = readTexts(it->path(), name, languageChain);
            bool hasLocCount = false;
            for (const data::MissionCommand& command : mission.script.commands) {
                if (command.name == "SET_MAX_PLAYER" && !hasLocCount) {
                    entry.locCount = command.param(0).value_or(0);
                    hasLocCount = true;
                } else if (command.name == "SET_TACTIC") {
                    entry.fightMode = true;
                }
            }
            entry.locations = readMapLocations(mission.script.commands, entry.locCount);
            catalog.m_maps.push_back(std::move(entry));
        }
        std::sort(catalog.m_maps.begin(), catalog.m_maps.end(), nameLess);
        return catalog;
    }

}
