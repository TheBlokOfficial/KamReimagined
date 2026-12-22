#include <kr/content/kr_map.hpp>
#include <kr/content/map_locations.hpp>
#include <kr/content/match_assembly.hpp>
#include <kr/data/map_info_file.hpp>
#include <kr/data/mission_script.hpp>
#include <kr/sim/terrain_generator.hpp>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace kr::content {

    namespace {

        // The hands of a lobby start, read from the slots and the map's locations.
        struct LobbyHands {
            std::array<bool, kMaxPlayers> enabled{};
            std::array<bool, kMaxPlayers>
                fixedAi{}; // AI-capable, not human-capable: played whatever the lobby
            std::uint8_t localHand = 0;
            std::string error; // empty when the slots fit the map
        };

        // A Human slot's location plays; so does every location only a computer can take, as Remake keeps
        // those in every lobby start (coop maps). Open and Closed locations play no hand. A slot naming a
        // location the map does not have, one a human cannot take, or a location twice is an error.
        LobbyHands readLobbyHands(const MatchRequest& request, std::span<const LocationInfo> locations) {
            LobbyHands hands;
            const int locCount = static_cast<int>(std::min(locations.size(), kMaxPlayers));
            std::array<bool, kMaxPlayers> taken{};
            std::optional<std::uint8_t> firstHuman;
            bool requestedIsHuman = false;
            for (const MatchSlot& slot : request.slots) {
                const std::string where = "location " + std::to_string(slot.location);
                if (slot.location >= locCount) {
                    hands.error = where + " is not on the map (" + std::to_string(locCount) + " locations)";
                    return hands;
                }
                if (!locations[slot.location].canBeHuman) {
                    hands.error = where + " cannot be taken by a player";
                    return hands;
                }
                if (taken[slot.location]) {
                    hands.error = where + " is in two slots";
                    return hands;
                }
                taken[slot.location] = true;
                if (slot.kind == SlotKind::Human) {
                    hands.enabled[slot.location] = true;
                    firstHuman = firstHuman.value_or(slot.location);
                    requestedIsHuman = requestedIsHuman || request.hand == slot.location;
                }
            }
            if (!firstHuman) {
                hands.error = "no slot holds a human player";
                return hands;
            }
            hands.localHand = requestedIsHuman ? *request.hand : *firstHuman;
            for (std::size_t hand = 0; hand < static_cast<std::size_t>(locCount); ++hand) {
                const LocationInfo& location = locations[hand];
                hands.fixedAi[hand] =
                    (location.canBeClassicAI || location.canBeAdvancedAI) && !location.canBeHuman;
                hands.enabled[hand] = hands.enabled[hand] || hands.fixedAi[hand];
            }
            return hands;
        }

        std::vector<LocationInfo> scriptLocations(std::span<const data::MissionCommand> commands) {
            int locCount = 0;
            const auto maxPlayer = std::ranges::find_if(commands, [](const data::MissionCommand& command) {
                return command.name == "SET_MAX_PLAYER";
            });
            if (maxPlayer != commands.end()) {
                locCount = std::clamp(maxPlayer->param(0).value_or(0), 0, static_cast<int>(kMaxPlayers));
            }
            return readMapLocations(commands, locCount).locations;
        }

        std::vector<LocationInfo> metaLocations(const MapMeta& meta) {
            std::vector<LocationInfo> locations;
            for (const MapLocationSetup& setup : meta.locations) {
                locations.push_back({.canBeHuman = setup.human,
                                     .canBeClassicAI = setup.classicAi,
                                     .canBeAdvancedAI = setup.advancedAi,
                                     .color = {}}); // the hands do not depend on it
            }
            return locations;
        }

        // Takes out of a stored map everything it holds for a player who does not play, so that the player
        // leaves no trace in the match: houses, units, groups with their march orders, alliances and goals
        // from or about them, house locks and unlock rules, map reveals and the camera tile. Their roads stay
        // without an owner, fields are stored without one; the computer player settings go with applyLobby.
        void dropDisabledHands(const std::array<bool, kMaxPlayers>& enabled, OriginalMap& map) {
            const auto disabled = [&enabled](std::uint8_t hand) {
                return hand < kMaxPlayers && !enabled[hand]; // nature is no player: its animals stay
            };
            for (std::int32_t y = 0; y < map.terrain.height(); ++y) {
                for (std::int32_t x = 0; x < map.terrain.width(); ++x) {
                    if (disabled(map.terrain.roadOwnerAt(x, y))) {
                        map.terrain.setRoadOwner(x, y, sim::kRoadOwnerNone);
                    }
                }
            }
            std::erase_if(map.houses, [&](const MissionHouse& house) { return disabled(house.owner); });
            std::erase_if(map.units, [&](const MissionUnit& unit) { return disabled(unit.owner); });
            std::erase_if(map.alliances, [&](const MissionAlliance& alliance) {
                return disabled(alliance.hand) || disabled(alliance.other);
            });
            std::erase_if(map.goals, [&](const MissionGoal& goal) {
                return disabled(goal.hand) || disabled(goal.target);
            });
            std::erase_if(map.houseLocks, [&](const MissionHouseLock& lock) { return disabled(lock.hand); });
            std::erase_if(map.unitLocks, [&](const MissionUnitLock& lock) { return disabled(lock.hand); });
            std::erase_if(map.tradeLocks, [&](const MissionTradeLock& lock) { return disabled(lock.hand); });
            std::erase_if(map.unlockRules,
                          [&](const MissionUnlockRule& rule) { return disabled(rule.hand); });
            std::erase_if(map.clearUps,
                          [&](const MissionClearUp& clearUp) { return disabled(clearUp.hand); });
            for (std::size_t hand = 0; hand < kMaxPlayers; ++hand) {
                if (!enabled[hand]) {
                    map.centerScreens[hand].reset();
                }
            }

            // Orders name their group by index, so the indices follow the groups that stay.
            std::vector<std::optional<std::size_t>> newIndex(map.groups.size());
            std::size_t kept = 0;
            for (std::size_t i = 0; i < map.groups.size(); ++i) {
                if (!disabled(map.groups[i].owner)) {
                    newIndex[i] = kept++;
                }
            }
            std::erase_if(map.groupOrders,
                          [&](const MissionGroupOrder& order) { return !newIndex[order.group]; });
            for (MissionGroupOrder& order : map.groupOrders) {
                order.group = *newIndex[order.group];
            }
            std::erase_if(map.groups, [&](const MissionGroup& group) { return disabled(group.owner); });
        }

        // The map's flags a lobby start reads; a map without a .txt has none set.
        struct LobbyFlags {
            bool blockTeams = false;
            bool special = false;
            bool coop = false;
        };

        // KaM Remake's MultiplayerRig on a loaded lobby map, in its order: the slot hands are human, only the
        // fixed computer hands keep their AI; the lobby teams overwrite the script's alliances between slot
        // hands (both ways; never towards a fixed computer hand, never on a map that blocks team choice);
        // then the default goals, which buildWorld lays after the alliances.
        void applyLobby(const LobbyHands& hands, std::span<const MatchSlot> slots, const LobbyFlags& flags,
                        OriginalMap& map) {
            for (std::size_t hand = 0; hand < kMaxPlayers; ++hand) {
                if (!hands.fixedAi[hand]) {
                    map.aiSetups[hand].reset();
                }
            }
            if (!flags.blockTeams) {
                for (const MatchSlot& slot : slots) {
                    for (const MatchSlot& other : slots) {
                        if (slot.kind != SlotKind::Human || other.kind != SlotKind::Human ||
                            slot.location == other.location) {
                            continue;
                        }
                        // Team 0 is free for all: two players on it are enemies whatever the script says.
                        const bool allied = slot.team != 0 && slot.team == other.team;
                        map.alliances.push_back(
                            {.hand = slot.location,
                             .other = other.location,
                             .alliance = allied ? sim::Alliance::Ally : sim::Alliance::Enemy});
                    }
                }
            }
            // Remake's multiplayer CanAddDefaultGoals: neither special nor coop; a lobby map needs no
            // PlayableAsSP flag, and a fight map gets them too, on troops instead of houses.
            if (!flags.special && !flags.coop) {
                map.defaultGoals = map.fightMode ? DefaultGoals::Fight : DefaultGoals::Build;
            }
        }

    }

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
        const bool lobby = !request.slots.empty();
        LobbyHands lobbyHands;
        int defaultHuman = 0; // the map's default player
        if (lobby && request.mapPath.empty()) {
            return {.setup = std::nullopt, .error = "a lobby start needs a map"};
        }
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
            // A map of the project's own format carries its mission and flags itself; a .dat or .txt next to
            // it belongs to another map.
            const bool own = isKrMapPath(request.mapPath);
            data::MissionReadResult mission;
            std::optional<data::MapInfoFile> info;
            if (!own) {
                std::filesystem::path sibling = request.mapPath;
                mission = data::readMission(sibling.replace_extension(".dat"));
                info = data::readMapInfo(sibling.replace_extension(".txt"));
            }
            MissionTerrainRules rules = makeMissionRules(sim, importData);
            const auto refused = [&request](const std::string& why) {
                return AssembleResult{.setup = std::nullopt,
                                      .error = "cannot start map '" + request.mapPath.string() + "': " + why};
            };
            // A script is filtered while it is applied, so its hands are known before the load; a map of
            // the project's own format names its locations only once loaded.
            if (lobby && !own) {
                lobbyHands = readLobbyHands(request, scriptLocations(mission.script.commands));
                if (!lobbyHands.error.empty()) {
                    return refused(lobbyHands.error);
                }
                rules.enabledHands = lobbyHands.enabled;
            }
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
            } else if (!own) {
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
            defaultHuman =
                loaded.meta
                    ? loaded.meta->defaultHuman
                    : readMapLocations(mission.script.commands, static_cast<int>(kMaxPlayers)).defaultHuman;
            LobbyFlags flags;
            if (lobby && own) {
                lobbyHands = readLobbyHands(request, metaLocations(*loaded.meta));
                if (!lobbyHands.error.empty()) {
                    return refused(lobbyHands.error);
                }
                dropDisabledHands(lobbyHands.enabled, *map);
                flags = {.blockTeams = loaded.meta->blockTeams,
                         .special = loaded.meta->special,
                         .coop = loaded.meta->coop};
            } else if (info) {
                flags = {
                    .blockTeams = info->blockTeamSelection, .special = info->special, .coop = info->coop};
            }
            // One fight flag for the goals, the chart period and the setup's mode, so they never disagree.
            // A map of the project's own format stores the flag; a Remake map says it in its script.
            map->fightMode = request.fightMode || map->fightMode ||
                             std::ranges::any_of(mission.script.commands, [](const data::MissionCommand& c) {
                                 return c.name == "SET_TACTIC";
                             });
            if (lobby) {
                applyLobby(lobbyHands, request.slots, flags, *map);
            } else {
                // A single-player map gets the goals of its mode when flagged playable as single player, not
                // special, not coop.
                const bool defaultGoals =
                    loaded.meta ? loaded.meta->playableAsSp && !loaded.meta->special && !loaded.meta->coop
                                : info && info->playableAsSp && !info->special && !info->coop;
                if (defaultGoals) {
                    map->defaultGoals = map->fightMode ? DefaultGoals::Fight : DefaultGoals::Build;
                }
            }
        }
        std::optional<std::uint8_t> wanted = request.hand;
        if (lobby) {
            wanted = lobbyHands.localHand;
            if (request.hand && *request.hand != lobbyHands.localHand) {
                notes.push_back("warning: --hand " + std::to_string(*request.hand) +
                                " is not a human slot of the lobby; using hand " +
                                std::to_string(lobbyHands.localHand));
            }
        } else if (request.hand && *request.hand < kMaxPlayers && map->aiSetups[*request.hand]) {
            // Only the local hand is human (ADR-0030 S1a): asked for by --hand, it plays even a computer
            // hand.
            notes.push_back("warning: --hand " + std::to_string(*request.hand) +
                            " is a computer player in the mission; a human plays it instead");
            map->aiSetups[*request.hand].reset();
        } else if (!request.hand && map->aiSetups[static_cast<std::size_t>(defaultHuman)]) {
            // A multiplayer map scripts a computer for every player. Started without a lobby it would leave
            // the human a hand with nothing, under fog all over, so they take the default player.
            bool allComputers = true;
            for (std::size_t hand = 0; hand < kMaxPlayers; ++hand) {
                allComputers = allComputers && (!map->centerScreens[hand] || map->aiSetups[hand]);
            }
            if (allComputers) {
                wanted = static_cast<std::uint8_t>(defaultHuman);
                map->aiSetups[*wanted].reset();
            }
        }
        sim::World world = buildWorld(*map, sim, request.seed, log, nullptr,
                                      request.dynamicFog ? sim::FogMode::Dynamic : sim::FogMode::Classic);
        const std::uint8_t localHand = chooseLocalHand(world, wanted, notes);
        for (const MatchSlot& slot : request.slots) {
            if (slot.kind == SlotKind::Human && slot.color && slot.location < kMaxPlayers) {
                map->playerColors[slot.location] = *slot.color; // presentation only, like the local colour
            }
        }
        if (request.color) {
            map->playerColors[localHand] = *request.color; // presentation only: the world is built already
        }
        return {.setup = MatchSetup{.world = std::move(world),
                                    .look = std::move(map->look),
                                    .playerColors = map->playerColors,
                                    .localHand = localHand,
                                    .startTile = localHand < kMaxPlayers ? map->centerScreens[localHand]
                                                                         : std::nullopt,
                                    .startTiles = map->centerScreens,
                                    .mapName = request.mapPath.stem().string(),
                                    .mapPath = request.mapPath.string(),
                                    .mode = map->fightMode ? MissionMode::Fight : MissionMode::Build,
                                    .aiSetups = std::move(map->aiSetups),
                                    .notes = std::move(notes)},
                .error = {}};
    }

}
