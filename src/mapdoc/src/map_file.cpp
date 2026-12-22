#include <kr/content/map_catalog.hpp>
#include <kr/content/map_locations.hpp>
#include <kr/data/mission_script.hpp>
#include <kr/mapdoc/map_file.hpp>

#include <algorithm>
#include <string>
#include <system_error>

namespace kr::mapdoc {

    namespace {

        namespace fs = std::filesystem;

        fs::path utf8Path(std::string_view name) {
            return fs::path(std::u8string(name.begin(), name.end()));
        }

        content::KrMapRules mapRules(const EditRules& rules) {
            return {.tiles = rules.import.tileDefinitions,
                    .houses = rules.sim.houseTypes,
                    .units = rules.sim.unitDefinitions.types,
                    .wares = rules.sim.wares,
                    .fieldStages = rules.sim.fieldStages,
                    .playerColors = rules.import.playerColors};
        }

        std::vector<content::MapIssue> write(content::MapDocument document, const fs::path& folder,
                                             std::string_view name, const EditRules& rules) {
            document.map.events = {};
            return content::writeKrMap(folder, name, document, mapRules(rules));
        }

        bool ownsNothing(const content::OriginalMap& map, std::uint8_t player) {
            const auto owned = [player](const auto& entity) { return entity.owner == player; };
            return std::ranges::none_of(map.houses, owned) && std::ranges::none_of(map.units, owned) &&
                   std::ranges::none_of(map.groups, owned);
        }

    }

    void completeRemakeMap(content::MapDocument& document, const fs::path& mapPath,
                           const content::ImportData& importData) {
        fs::path sibling = mapPath;
        const data::MissionReadResult mission = data::readMission(sibling.replace_extension(".dat"));
        if (!mission.ok()) {
            return;
        }
        content::OriginalMap& map = document.map;
        content::MapMeta& meta = document.meta;

        int declared = 0;
        for (const data::MissionCommand& command : mission.script.commands) {
            if (command.name == "SET_MAX_PLAYER") {
                declared = command.param(0).value_or(0);
                break;
            }
        }
        map.fightMode =
            map.fightMode || std::ranges::any_of(mission.script.commands, [](const data::MissionCommand& c) {
                return c.name == "SET_TACTIC";
            });
        const content::MapLocations locations = content::readMapLocations(
            mission.script.commands, std::clamp(declared, 0, static_cast<int>(content::kMaxPlayers)));

        // Whatever the mission gave a player must have a location to belong to.
        std::size_t count = locations.locations.size();
        const auto need = [&count](std::size_t player) {
            if (player < content::kMaxPlayers) { // nature's animals have no location
                count = std::max(count, player + 1);
            }
        };
        for (const content::MissionHouse& house : map.houses) {
            need(house.owner);
        }
        for (const content::MissionUnit& unit : map.units) {
            need(unit.owner);
        }
        for (const content::MissionGroup& group : map.groups) {
            need(group.owner);
        }
        for (std::size_t i = 0; i < content::kMaxPlayers; ++i) {
            if (map.centerScreens[i] || map.aiSetups[i]) {
                need(i);
            }
        }

        meta.locations.assign(count, {});
        for (std::size_t i = 0; i < locations.locations.size() && i < count; ++i) {
            const content::LocationInfo& info = locations.locations[i];
            meta.locations[i] = {.human = info.canBeHuman,
                                 .classicAi = info.canBeClassicAI,
                                 .advancedAi = info.canBeAdvancedAI};
        }
        const auto defaultHuman = static_cast<std::size_t>(std::max(locations.defaultHuman, 0));
        meta.defaultHuman = static_cast<std::uint8_t>(defaultHuman < count ? defaultHuman : 0);
        const auto colors = content::defaultPlayerColors(importData);
        for (std::size_t i = count; i < content::kMaxPlayers; ++i) {
            map.playerColors[i] = colors[i];
        }

        // A map of ours holds one text per field. A text that comes in several languages is taken in
        // English, which every player of the map can be expected to read.
        const std::vector<std::string> english{"eng"};
        const content::MapTextInfo info =
            content::readMapTextInfo(mapPath.parent_path(), mapPath.stem().string(), english);
        const std::u8string title = mapPath.stem().u8string();
        meta.title = content::toMapText(std::string(title.begin(), title.end()), content::kMaxMapTitleBytes);
        meta.author = content::toMapText(info.author, content::kMaxMapTitleBytes);
        // The list's grey line is the first line of the description, so a short text of its own is kept
        // only when there is no long one.
        std::string description = info.bigDesc.empty() ? info.smallDesc : info.bigDesc;
        std::ranges::replace(description, '|', '\n'); // Remake's line break
        meta.description = content::toMapText(description, content::kMaxMapDescriptionBytes);
        meta.playableAsSp = info.playableAsSp;
        meta.special = info.special;
        meta.coop = info.coop;
        meta.blockTeams = info.blockTeamSelection;
        meta.blockColors = info.blockColorSelection;
        meta.blockFullMapPreview = info.blockFullMapPreview;
    }

    bool savesInPlace(const fs::path& mapPath) {
        return content::isKrMapPath(mapPath);
    }

    std::vector<content::MapIssue> saveMap(const content::MapDocument& document, const fs::path& krmapPath,
                                           const EditRules& rules) {
        const std::u8string stem = krmapPath.stem().u8string();
        return write(document, krmapPath.parent_path(), std::string(stem.begin(), stem.end()), rules);
    }

    bool isMapNameTaken(std::string_view name, std::span<const fs::path> mapDirs) {
        return std::ranges::any_of(mapDirs, [name](const fs::path& dir) {
            std::error_code ignored;
            return fs::exists(dir / utf8Path(name), ignored);
        });
    }

    std::vector<content::MapIssue> saveNewMap(const content::MapDocument& document, const fs::path& mapsDir,
                                              std::string_view name, const EditRules& rules) {
        const fs::path folder = mapsDir / utf8Path(name);
        if (isMapNameTaken(name, {&mapsDir, 1})) {
            return {{content::MapError::BadValue, "name", "a map of this name exists"}};
        }
        std::vector<content::MapIssue> issues = write(document, folder, name, rules);
        if (!issues.empty()) {
            // Else the half-written map would take the name it was refused under.
            std::error_code ignored;
            fs::remove_all(folder, ignored);
        }
        return issues;
    }

    SaveResult saveUnder(const content::MapDocument& document, const fs::path& mapPath, std::string_view name,
                         std::span<const fs::path> mapDirs, const EditRules& rules) {
        using Status = SaveResult::Status;
        const std::u8string stem = mapPath.stem().u8string();
        const bool inPlace =
            savesInPlace(mapPath) && (name.empty() || name == std::string(stem.begin(), stem.end()));
        if (!inPlace && name.empty()) {
            return {.status = Status::NeedsName};
        }
        if (!inPlace && isMapNameTaken(name, mapDirs)) {
            return {.status = Status::NameTaken};
        }
        std::vector<content::MapIssue> issues =
            inPlace ? saveMap(document, mapPath, rules) : saveNewMap(document, mapDirs.front(), name, rules);
        if (!issues.empty()) {
            return {.status = Status::Failed, .issues = std::move(issues)};
        }
        // A new map is laid out as a test copy is: a folder and a file of its name.
        return {.path = inPlace ? mapPath : tryCopyPath(mapDirs.front(), name)};
    }

    std::uint8_t tryPlayer(const content::MapDocument& document, std::uint8_t active) noexcept {
        const content::MapMeta& meta = document.meta;
        if (meta.locations.empty() || (active < meta.locations.size() && meta.locations[active].human)) {
            return active;
        }
        return meta.defaultHuman;
    }

    fs::path tryCopyPath(const fs::path& tryDir, std::string_view name) {
        fs::path path = tryDir / utf8Path(name) / utf8Path(name);
        path += ".krmap";
        return path;
    }

    std::vector<content::MapIssue> writeTryCopy(const content::MapDocument& document, const fs::path& tryDir,
                                                std::string_view name, std::uint8_t player,
                                                const EditRules& rules) {
        const fs::path path = tryCopyPath(tryDir, name);
        removeTryCopy(path);
        if (!ownsNothing(document.map, player)) {
            return write(document, path.parent_path(), name, rules);
        }
        content::MapDocument copy = document;
        copy.map.clearUps.push_back({.hand = player, .all = true, .at = {}, .radius = 0});
        return write(std::move(copy), path.parent_path(), name, rules);
    }

    void removeTryCopy(const fs::path& krmapPath) {
        std::error_code ignored;
        fs::remove_all(krmapPath.parent_path(), ignored);
        // Removes it only while empty.
        fs::remove(krmapPath.parent_path().parent_path(), ignored);
    }

}
