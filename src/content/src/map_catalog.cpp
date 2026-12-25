#include <kr/content/kr_map.hpp>
#include <kr/content/map_catalog.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/data/json.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/data/map_file.hpp>
#include <kr/data/map_info_file.hpp>
#include <kr/data/mission_script.hpp>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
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

    MapTextInfo readMapTextInfo(const std::filesystem::path& folder, const std::string& name,
                                std::span<const std::string> languageChain) {
        MapTextInfo texts;
        const std::optional<data::MapInfoFile> info = data::readMapInfo(folder / (name + ".txt"));
        if (!info) {
            return texts;
        }
        // Only the chain's files that exist; a text missing in the first language falls to the next.
        const data::LocalizedTexts localized = info->smallDescLibx >= 0 || info->bigDescLibx >= 0
                                                   ? data::loadMapTexts(folder, name, languageChain)
                                                   : data::LocalizedTexts();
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
        texts.coop = info->coop;
        texts.blockTeamSelection = info->blockTeamSelection;
        texts.blockFullMapPreview = info->blockFullMapPreview;
        return texts;
    }

    namespace {

        std::optional<MapEntry> readOwnEntry(const std::filesystem::path& krmapPath, const std::string& name,
                                             std::span<const data::Rgb8> playerColors) {
            std::error_code error;
            if (!std::filesystem::is_regular_file(krMapLayerPath(krmapPath), error)) {
                return std::nullopt;
            }
            std::optional<KrMapSummary> summary = readKrMapSummary(krmapPath, playerColors);
            if (!summary) {
                return std::nullopt;
            }
            const MapMeta& meta = summary->meta;
            const std::size_t count = meta.locations.size();
            MapEntry entry;
            entry.name = name;
            entry.mapPath = krmapPath;
            entry.locCount = static_cast<int>(count);
            entry.fightMode = summary->fightMode;
            entry.sizeX = summary->width + 1;
            entry.sizeY = summary->height + 1;
            // Under its title the list shows one line, the description box the whole text.
            entry.texts = {.smallDesc = meta.description.substr(0, meta.description.find_first_of("\r\n")),
                           .bigDesc = meta.description,
                           .author = meta.author,
                           .version = {},
                           .playableAsSp = meta.playableAsSp,
                           .special = meta.special,
                           .blockColorSelection = meta.blockColors,
                           .coop = meta.coop,
                           .blockTeamSelection = meta.blockTeams,
                           .blockFullMapPreview = meta.blockFullMapPreview,
                           .fog = meta.fog};
            MapLocations& locations = entry.locations;
            locations.defaultHuman = meta.defaultHuman;
            locations.allied.assign(count, std::vector<bool>(count, false));
            for (std::size_t i = 0; i < count; ++i) {
                locations.locations.push_back(
                    {.canBeHuman = meta.locations[i].human,
                     .canBeClassicAI = meta.locations[i].classicAi,
                     .canBeAdvancedAI = meta.locations[i].advancedAi,
                     .color = {.kind = LocationColor::Kind::Rgb, .rgb = summary->playerColors[i]}});
            }
            for (const MissionAlliance& alliance : summary->alliances) {
                if (alliance.hand < count && alliance.other < count && alliance.hand != alliance.other) {
                    locations.allied[alliance.hand][alliance.other] =
                        alliance.alliance == sim::Alliance::Ally;
                }
            }
            return entry;
        }

    }

    std::string mapSubText(const std::string& smallDesc) {
        return smallDesc.substr(0, smallDesc.find('|'));
    }

    std::optional<std::uint32_t> mapContentHash(const MapEntry& map) {
        using File = std::pair<std::filesystem::path, bool>; // path, required
        const std::filesystem::path folder = map.mapPath.parent_path();
        const auto sibling = [&](const char* extension) { return folder / (map.name + extension); };
        // The folder of a map of the project's own format may hold Remake files too, which are not what
        // the entry plays.
        const std::vector<File> files =
            isKrMapPath(map.mapPath)
                ? std::vector<File>{{sibling(".krmap"), true}, {krMapLayerPath(sibling(".krmap")), true}}
                : std::vector<File>{
                      {sibling(".map"), true}, {sibling(".dat"), true}, {sibling(".txt"), false}};
        core::StateHasher hasher;
        for (const auto& [path, required] : files) {
            const auto bytes = data::readTextFile(path);
            if (!bytes && required) {
                return std::nullopt;
            }
            // The size prefix keeps a byte moved from one file to the next from hashing the same.
            const std::string_view content = bytes ? std::string_view{*bytes} : std::string_view{};
            hasher.add(static_cast<std::uint64_t>(content.size()));
            hasher.addBytes(std::as_bytes(std::span{content}));
        }
        const std::uint64_t value = hasher.value();
        return static_cast<std::uint32_t>(value) ^ static_cast<std::uint32_t>(value >> 32U);
    }

    void putMapEntry(std::vector<MapEntry>& maps, MapEntry map) {
        const auto found = std::ranges::find(maps, map.name, &MapEntry::name);
        if (found != maps.end()) {
            *found = std::move(map);
        } else {
            maps.push_back(std::move(map));
        }
    }

    MapCatalog MapCatalog::scan(const std::filesystem::path& mapsDir,
                                std::span<const std::string> languageChain,
                                std::optional<std::span<const data::Rgb8>> ownMapColors) {
        MapCatalog catalog;
        catalog.m_directory = mapsDir;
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
            std::string name;
            try {
                name = it->path().filename().string();
            } catch (const std::filesystem::filesystem_error&) {
                continue; // a name with half a UTF-16 surrogate pair has no UTF-8 form to list it under
            }
            const std::filesystem::path krmapPath = it->path() / (name + ".krmap");
            if (ownMapColors && std::filesystem::is_regular_file(krmapPath, entryError)) {
                if (std::optional<MapEntry> own = readOwnEntry(krmapPath, name, *ownMapColors)) {
                    catalog.m_maps.push_back(std::move(*own));
                }
                continue;
            }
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
            entry.texts = readMapTextInfo(it->path(), name, languageChain);
            entry.locCount = declaredPlayerCount(mission.script.commands);
            for (const data::MissionCommand& command : mission.script.commands) {
                if (command.name == "SET_TACTIC") {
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
