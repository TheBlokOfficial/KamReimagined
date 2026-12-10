#include <kr/content/match_assembly.hpp>
#include <kr/data/map_info_file.hpp>
#include <kr/data/mission_script.hpp>
#include <kr/sim/terrain_generator.hpp>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <utility>

namespace kr::content {

    std::array<data::Rgb8, kMaxPlayers> defaultPlayerColors(const ImportData& importData) {
        std::array<data::Rgb8, kMaxPlayers> colors{};
        const std::vector<data::Rgb8>& defaults = importData.playerColors;
        std::copy_n(defaults.begin(), std::min(defaults.size(), kMaxPlayers), colors.begin());
        return colors;
    }

    std::uint8_t chooseLocalHand(const sim::World& world, std::optional<std::uint8_t> requested,
                                 std::vector<std::string>& notes) {
        const auto isHuman = [&world](std::size_t hand) {
            return world.handController(static_cast<std::uint8_t>(hand)) == sim::HandController::Human;
        };
        std::uint8_t first = 0;
        for (std::size_t hand = 0; hand < kMaxPlayers; ++hand) {
            if (isHuman(hand)) {
                first = static_cast<std::uint8_t>(hand);
                break;
            }
        }
        if (requested && *requested < kMaxPlayers && isHuman(*requested)) {
            return *requested;
        }
        if (requested) {
            notes.push_back("warning: --hand " + std::to_string(*requested) +
                            " is not controlled by a human; using hand " + std::to_string(first));
        }
        return first;
    }

    AssembleResult assembleMatch(const MatchRequest& request, const SimData& sim,
                                 const ImportData& importData, core::Logger& log) {
        std::vector<std::string> notes;
        std::optional<OriginalMap> map;
        if (request.mapPath.empty()) {
            map = OriginalMap{sim::generateTerrain(
                                  {request.generatedWidth, request.generatedHeight, request.generatedSeed}),
                              {},
                              {},
                              defaultPlayerColors(importData),
                              {},
                              {},
                              {},
                              {},
                              {},
                              {}};
            map->fightMode = request.fightMode;
        } else {
            const MissionTerrainRules rules = makeMissionRules(sim, importData);
            std::string missionNote;
            OriginalMapResult loaded =
                loadMapFile(request.mapPath, importData.transitions, &rules, missionNote);
            if (!loaded.ok()) {
                return {.setup = std::nullopt,
                        .error = "cannot load map '" + request.mapPath.string() + "': " + loaded.error};
            }
            if (!missionNote.empty()) {
                notes.push_back("warning: " + missionNote + "; the map starts without its mission");
                loaded.map->playerColors = defaultPlayerColors(importData);
            } else {
                for (const std::string& warning : loaded.mission.warnings) {
                    notes.push_back("mission warning: " + warning);
                }
                const MissionTerrainStats& stats = loaded.mission;
                notes.push_back("mission: " + std::to_string(stats.roads) + " road tiles, " +
                                std::to_string(stats.fields) + " fields, " + std::to_string(stats.houses) +
                                " houses (" + std::to_string(stats.housesRejected) + " rejected, " +
                                std::to_string(stats.housesRejectedByUnits) + " of them by units), " +
                                std::to_string(stats.units) + " units (" + std::to_string(stats.animals) +
                                " animals, " + std::to_string(stats.unitsRejected) + " left out), " +
                                std::to_string(stats.groups) + " groups");
            }
            map = std::move(loaded.map);
            // One fight flag for the goals, the chart period and the setup's mode, so they never disagree.
            std::filesystem::path sibling = request.mapPath;
            const data::MissionReadResult mission = data::readMission(sibling.replace_extension(".dat"));
            map->fightMode = request.fightMode ||
                             std::ranges::any_of(mission.script.commands, [](const data::MissionCommand& c) {
                                 return c.name == "SET_TACTIC";
                             });
            // Remake's CanAddDefaultGoals: a map flagged playable as single player, not special, not coop.
            const std::optional<data::MapInfoFile> info =
                data::readMapInfo(sibling.replace_extension(".txt"));
            if (info && info->playableAsSp && !info->special && !info->coop) {
                map->defaultGoals = map->fightMode ? DefaultGoals::Fight : DefaultGoals::Build;
            }
        }
        // Only the local hand is human (ADR-0030 S1a): asked for by --hand, it plays even a computer hand.
        if (request.hand && *request.hand < kMaxPlayers && map->aiSetups[*request.hand]) {
            notes.push_back("warning: --hand " + std::to_string(*request.hand) +
                            " is a computer player in the mission; a human plays it instead");
            map->aiSetups[*request.hand].reset();
        }
        sim::World world = buildWorld(*map, sim, request.seed, log, nullptr,
                                      request.dynamicFog ? sim::FogMode::Dynamic : sim::FogMode::Classic);
        const std::uint8_t localHand = chooseLocalHand(world, request.hand, notes);
        if (request.color) {
            map->playerColors[localHand] = *request.color; // presentation only: the world is built already
        }
        return {.setup = MatchSetup{.world = std::move(world),
                                    .look = std::move(map->look),
                                    .playerColors = map->playerColors,
                                    .localHand = localHand,
                                    .startTile = localHand < kMaxPlayers ? map->centerScreens[localHand]
                                                                         : std::nullopt,
                                    .mapName = request.mapPath.stem().string(),
                                    .mapPath = request.mapPath.string(),
                                    .mode = map->fightMode ? MissionMode::Fight : MissionMode::Build,
                                    .aiSetups = std::move(map->aiSetups),
                                    .notes = std::move(notes)},
                .error = {}};
    }

}
