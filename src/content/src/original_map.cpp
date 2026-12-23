#include "mission_terrain.hpp"
#include "mission_units.hpp"

#include <kr/content/kr_map.hpp>
#include <kr/content/mission_ai.hpp>
#include <kr/content/original_map.hpp>
#include <kr/data/goal_sets.hpp>
#include <kr/data/house_footprint.hpp>
#include <kr/data/tile_look_conversion.hpp>
#include <kr/sim/ground_derive.hpp>
#include <kr/sim/passability.hpp>
#include <kr/sim/terrain_kind.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace kr::content {

    namespace {

        OriginalMapResult fail(std::string error) {
            return {.map = std::nullopt, .error = std::move(error), .mission = {}};
        }

        OriginalMapResult loadOwnMap(const std::filesystem::path& mapPath, const MissionTerrainRules* rules) {
            if (rules == nullptr || rules->units == nullptr || rules->wares == nullptr) {
                return fail("the game data the map is checked against is missing");
            }
            KrMapReadResult read = readKrMap(mapPath, {.tiles = rules->tiles,
                                                       .houses = rules->houses,
                                                       .units = rules->units->types,
                                                       .wares = *rules->wares,
                                                       .fieldStages = rules->objects.fields,
                                                       .playerColors = rules->playerColors,
                                                       .houseMaxHealth = rules->units->houseMaxHealth});
            if (!read.ok()) {
                const MapIssue& issue = read.issues.front();
                return fail(issue.where + ": " + issue.message);
            }
            return {.map = std::move(read.document->map),
                    .error = {},
                    .mission = {},
                    .meta = std::move(read.document->meta)};
        }

        sim::HouseLock toHouseLock(data::UnlockMode mode) noexcept {
            switch (mode) {
            case data::UnlockMode::Blocked:
                return sim::HouseLock::Blocked;
            case data::UnlockMode::Granted:
                return sim::HouseLock::Granted;
            case data::UnlockMode::Default:
                break;
            }
            return sim::HouseLock::Default;
        }

        // Every plan tile of `house` on the map and unlocked. Not the rule for building (no free tile at the
        // map edge or around the house): only what keeps the world's locks consistent.
        bool fitsUnlocked(const sim::World& world, const MissionHouse& house) {
            const auto& types = world.houseTypes().types;
            if (house.type >= types.size()) {
                return true; // insertBuiltHouse refuses it
            }
            bool fits = true;
            data::forEachFootprintTile(
                types[house.type], house.x, house.y, [&](data::FootprintTile tile, data::HousePlanTile) {
                    fits = fits && world.terrain().containsTile(tile.x, tile.y) &&
                           world.terrain().lockAt(tile.x, tile.y) == sim::TileLock::None;
                });
            return fits;
        }

        // The mission's unlock file, if there is one: <unlocksDir>/<campaign folder>/<map name>.unlock.json,
        // the campaign folder being the map folder's parent. For every hand in it the file's start state
        // replaces what the .dat locked (ADR-0026). A missing file is the common case; an unreadable one is
        // an error. Empty on success, else the reason.
        std::string applyUnlockFile(const std::filesystem::path& mapPath, const MissionTerrainRules& rules,
                                    OriginalMap& map) {
            if (rules.unlocksDir.empty()) {
                return {};
            }
            const std::filesystem::path absolute = std::filesystem::absolute(mapPath);
            const std::filesystem::path file = rules.unlocksDir /
                                               absolute.parent_path().parent_path().filename() /
                                               (mapPath.stem().string() + ".unlock.json");
            std::error_code ignored;
            if (!std::filesystem::is_regular_file(file, ignored)) {
                return {};
            }
            data::MissionUnlocksResult unlocks = data::readMissionUnlocks(file);
            if (!unlocks.ok()) {
                return unlocks.error;
            }
            for (const data::HandUnlocks& hand : unlocks.unlocks->hands) {
                std::erase_if(map.houseLocks,
                              [&](const MissionHouseLock& lock) { return lock.hand == hand.hand; });
                for (std::uint8_t id = 0; id < hand.start.size(); ++id) {
                    if (id == data::kHouseScriptIdUnused) {
                        continue;
                    }
                    if (const auto type = rules.houses.typeOfScriptId(id)) {
                        map.houseLocks.push_back({.hand = hand.hand,
                                                  .type = static_cast<std::uint8_t>(*type),
                                                  .mode = toHouseLock(hand.start[id])});
                    }
                }
                for (const data::UnlockRule& rule : hand.rules) {
                    const auto when = rules.houses.typeOfScriptId(rule.when);
                    const auto type = rules.houses.typeOfScriptId(rule.type);
                    if (when && type) {
                        map.unlockRules.push_back({.hand = hand.hand,
                                                   .when = static_cast<std::uint8_t>(*when),
                                                   .type = static_cast<std::uint8_t>(*type),
                                                   .mode = toHouseLock(rule.mode)});
                    }
                }
            }
            return {};
        }

        // The mission's events file, if there is one: <eventsDir>/<campaign folder>/<map name>.events.json
        // (ADR-0031). Missing = no events; unreadable = an error. Empty on success, else the reason.
        std::string applyEventsFile(const std::filesystem::path& mapPath, const MissionTerrainRules& rules,
                                    OriginalMap& map) {
            if (rules.eventsDir.empty()) {
                return {};
            }
            const std::filesystem::path absolute = std::filesystem::absolute(mapPath);
            const std::filesystem::path file = rules.eventsDir /
                                               absolute.parent_path().parent_path().filename() /
                                               (mapPath.stem().string() + ".events.json");
            std::error_code ignored;
            if (!std::filesystem::is_regular_file(file, ignored)) {
                return {};
            }
            const data::MissionEventsResult events = data::readMissionEvents(file);
            if (!events.ok()) {
                return events.error;
            }
            // Without unit definitions no unit key resolves, so a condition naming one fails the load here
            // instead of the events being dropped later as a whole.
            static const data::UnitTypeTable kNoUnits;
            if (const std::string error = checkEventConditions(
                    *events.events, rules.houses, rules.units == nullptr ? kNoUnits : rules.units->types);
                !error.empty()) {
                return file.string() + ": " + error;
            }
            if (std::string error = checkEventGroups(*events.events, map.groups); !error.empty()) {
                return file.string() + ": " + error;
            }
            map.events = *events.events;
            return {};
        }

        std::string sizeText(std::int32_t x, std::int32_t y) {
            return std::to_string(x) + " x " + std::to_string(y);
        }

        // Empty when the map can become a sim::Terrain, else why not.
        std::string checkSize(const data::MapFile& map) {
            const std::int32_t tilesX = map.verticesX - 1;
            const std::int32_t tilesY = map.verticesY - 1;
            if (tilesX < 1 || tilesY < 1) {
                return "map of " + sizeText(map.verticesX, map.verticesY) + " vertices has no tiles";
            }
            if (tilesX > sim::Terrain::kMaxEdge || tilesY > sim::Terrain::kMaxEdge) {
                return "map of " + sizeText(tilesX, tilesY) + " tiles is larger than the supported " +
                       sizeText(sim::Terrain::kMaxEdge, sim::Terrain::kMaxEdge);
            }
            const std::size_t vertices =
                static_cast<std::size_t>(map.verticesX) * static_cast<std::size_t>(map.verticesY);
            if (map.tiles.size() != vertices) {
                return "map has " + std::to_string(map.tiles.size()) + " vertex records, expected " +
                       std::to_string(vertices);
            }
            if (map.vertexKinds.empty()) {
                return "map has no vertex kinds (ADDN); generating them is not implemented yet";
            }
            if (map.vertexKinds.size() != vertices) {
                return "map has " + std::to_string(map.vertexKinds.size()) + " vertex kinds, expected " +
                       std::to_string(vertices);
            }
            return {};
        }

        // Record (x, y) holds the object of tile (x, y); the last column and row have no tile, so their
        // objects are dropped. KaM Remake stores ids as u16 but only defines 0..255; a larger id has no
        // definition and becomes "no object".
        void copyObjects(const data::MapFile& map, sim::Terrain& terrain) {
            for (std::int32_t y = 0; y < terrain.height(); ++y) {
                for (std::int32_t x = 0; x < terrain.width(); ++x) {
                    const std::uint16_t object = map.tileAt(x, y).object;
                    terrain.setTileObject(x, y,
                                          object <= sim::Terrain::kNoObject
                                              ? static_cast<std::uint8_t>(object)
                                              : sim::Terrain::kNoObject);
                    // The reader rejects other values; this keeps sim safe if it ever does not.
                    const std::uint8_t overlay = map.tileAt(x, y).overlay;
                    terrain.setTileOverlay(x, y,
                                           overlay <= sim::kTileOverlayMax
                                               ? static_cast<sim::TileOverlay>(overlay)
                                               : sim::TileOverlay::None);
                }
            }
        }

        // The kind the picture of a tile shows at its corner (0..3, clockwise from the top left): that of the
        // transition layer covering the corner, else the base tile's. Custom where neither names one.
        std::uint8_t pictureKind(const data::TileLook& look, std::size_t corner,
                                 std::span<const data::TileDefinition> tiles) {
            std::uint8_t kind = look.baseTile < tiles.size()
                                    ? tiles[look.baseTile].cornerKinds[(corner + 4U - look.rotation) % 4U]
                                    : data::kMapTerrainKindCustom;
            for (const data::TileLayerLook& layer : look.layers) {
                if (layer.kind != data::kMapTerrainKindCustom && (layer.corners & (1U << corner)) != 0) {
                    kind = layer.kind;
                }
            }
            return kind;
        }

        // Maps store no kind for vertices under large areas of water, grass, dirt and other ground. Such a
        // vertex would count as open ground, water included, and keep every tile around it on its file
        // picture when a neighbouring vertex is painted. It takes the kind most pictures around it show, the
        // lower number on a tie. One under pictures of no kind only (waterfalls, bridges) stays Custom.
        void nameCustomKinds(std::vector<std::uint8_t>& kinds, std::int32_t width, std::int32_t height,
                             std::span<const data::TileLook> looks,
                             std::span<const data::TileDefinition> tiles) {
            if (tiles.empty()) {
                return;
            }
            for (std::int32_t y = 0; y < height; ++y) {
                for (std::int32_t x = 0; x < width; ++x) {
                    std::uint8_t& kind = kinds[static_cast<std::size_t>(y * width + x)];
                    if (kind != data::kMapTerrainKindCustom) {
                        continue;
                    }
                    std::array<std::uint8_t, 4> shown{};
                    shown.fill(data::kMapTerrainKindCustom);
                    // The vertex is corner c of the tile that lies this far from it.
                    static constexpr std::array<std::array<std::int32_t, 2>, 4> kTileOfCorner{
                        {{0, 0}, {-1, 0}, {-1, -1}, {0, -1}}};
                    for (std::size_t corner = 0; corner < 4; ++corner) {
                        const std::int32_t tx = x + kTileOfCorner[corner][0];
                        const std::int32_t ty = y + kTileOfCorner[corner][1];
                        if (tx >= 0 && ty >= 0 && tx + 1 < width && ty + 1 < height) {
                            shown[corner] = pictureKind(
                                looks[static_cast<std::size_t>(ty * (width - 1) + tx)], corner, tiles);
                        }
                    }
                    std::ranges::sort(shown);
                    std::ptrdiff_t most = 0;
                    for (const std::uint8_t candidate : shown) {
                        const std::ptrdiff_t count = std::ranges::count(shown, candidate);
                        if (candidate != data::kMapTerrainKindCustom && count > most) {
                            most = count;
                            kind = candidate;
                        }
                    }
                }
            }
        }

        // Many maps made with KaM Remake store vertex kinds in an older numbering without SnowOnGrass, so
        // every kind from there on is one too low: an iron mountain reads as a gold one, stone as deep snow.
        // It hides while tiles show their saved picture and breaks as soon as one is computed from its
        // corners. Resaved maps mix both numberings, hence the decision per vertex: the file's kind is kept
        // where a tile around the vertex shows it, and raised by one where the tiles show only the next kind.
        // A vertex no tile speaks for follows the majority of its decided neighbours of the same file kind,
        // spreading ring by ring into painted-over areas; a tie or no decided neighbour keeps the file's.
        std::vector<std::uint8_t> repairedKinds(const data::MapFile& map,
                                                std::span<const data::TileLook> looks,
                                                std::span<const data::TileDefinition> tiles) {
            std::vector<std::uint8_t> kinds = map.vertexKinds;
            // The original game's format numbers its kinds its own way, which the reader already converts.
            if (map.format != data::MapFormat::Remake || tiles.empty()) {
                return kinds;
            }
            constexpr auto kFirstShifted = static_cast<std::uint8_t>(sim::TerrainKind::SnowOnGrass);
            constexpr auto kLast = static_cast<std::uint8_t>(sim::TerrainKind::Lava);
            const auto canShift = [](std::uint8_t kind) { return kind >= kFirstShifted && kind < kLast; };

            constexpr std::uint8_t kShowsStored = 1;
            constexpr std::uint8_t kShowsNext = 2;
            const std::int32_t width = map.verticesX;
            const std::int32_t height = map.verticesY;
            std::vector<std::uint8_t> shown(kinds.size(), 0);
            for (std::int32_t y = 0; y + 1 < height; ++y) {
                for (std::int32_t x = 0; x + 1 < width; ++x) {
                    const data::TileLook& look =
                        looks[static_cast<std::size_t>(y) * static_cast<std::size_t>(width - 1) +
                              static_cast<std::size_t>(x)];
                    // Corners clockwise from the top left.
                    const std::array<std::size_t, 4> vertices{
                        static_cast<std::size_t>(y * width + x), static_cast<std::size_t>(y * width + x + 1),
                        static_cast<std::size_t>((y + 1) * width + x + 1),
                        static_cast<std::size_t>((y + 1) * width + x)};
                    for (std::size_t corner = 0; corner < 4; ++corner) {
                        const std::size_t vertex = vertices[corner];
                        if (!canShift(kinds[vertex])) {
                            continue;
                        }
                        const std::uint8_t kind = pictureKind(look, corner, tiles);
                        if (kind == kinds[vertex]) {
                            shown[vertex] |= kShowsStored;
                        } else if (kind == kinds[vertex] + 1) {
                            shown[vertex] |= kShowsNext;
                        }
                    }
                }
            }

            enum class Decision : std::uint8_t { None, Keep, Raise };
            std::vector<Decision> decisions(kinds.size(), Decision::None);
            std::vector<std::size_t> pending;
            for (std::size_t vertex = 0; vertex < kinds.size(); ++vertex) {
                if (!canShift(kinds[vertex])) {
                    continue;
                }
                if ((shown[vertex] & kShowsStored) != 0) {
                    decisions[vertex] = Decision::Keep;
                } else if ((shown[vertex] & kShowsNext) != 0) {
                    decisions[vertex] = Decision::Raise;
                } else {
                    pending.push_back(vertex);
                }
            }

            // A whole ring is decided before any of it is applied, so the scan order does not matter.
            std::vector<std::pair<std::size_t, Decision>> ring;
            std::vector<std::size_t> rest;
            do {
                ring.clear();
                rest.clear();
                for (const std::size_t vertex : pending) {
                    const auto x = static_cast<std::int32_t>(vertex % static_cast<std::size_t>(width));
                    const auto y = static_cast<std::int32_t>(vertex / static_cast<std::size_t>(width));
                    std::int32_t raise = 0;
                    std::int32_t keep = 0;
                    for (std::int32_t ny = std::max(y - 1, 0); ny <= std::min(y + 1, height - 1); ++ny) {
                        for (std::int32_t nx = std::max(x - 1, 0); nx <= std::min(x + 1, width - 1); ++nx) {
                            const auto other = static_cast<std::size_t>(ny * width + nx);
                            if (kinds[other] == kinds[vertex]) {
                                raise += decisions[other] == Decision::Raise ? 1 : 0;
                                keep += decisions[other] == Decision::Keep ? 1 : 0;
                            }
                        }
                    }
                    if (raise + keep == 0) {
                        rest.push_back(vertex);
                    } else {
                        ring.emplace_back(vertex, raise > keep ? Decision::Raise : Decision::Keep);
                    }
                }
                for (const auto& [vertex, decision] : ring) {
                    decisions[vertex] = decision;
                }
                pending.swap(rest);
            } while (!ring.empty());

            // Last, as the neighbours above are matched by their file kinds.
            for (std::size_t vertex = 0; vertex < kinds.size(); ++vertex) {
                if (decisions[vertex] == Decision::Raise) {
                    ++kinds[vertex];
                }
            }
            return kinds;
        }

        sim::Terrain buildTerrain(const data::MapFile& map, std::span<const std::uint8_t> vertexKinds) {
            sim::Terrain terrain(map.verticesX - 1, map.verticesY - 1);
            for (std::int32_t y = 0; y < map.verticesY; ++y) {
                for (std::int32_t x = 0; x < map.verticesX; ++x) {
                    const std::size_t index =
                        static_cast<std::size_t>(y) * static_cast<std::size_t>(map.verticesX) +
                        static_cast<std::size_t>(x);
                    terrain.setVertexHeight(x, y, scaleMapHeight(map.tiles[index].height));
                    // The reader already maps unknown kinds to Custom; this keeps sim safe if it ever does
                    // not.
                    const std::uint8_t raw = vertexKinds[index];
                    terrain.setVertexKind(x, y,
                                          sim::isValidTerrainKind(raw) ? static_cast<sim::TerrainKind>(raw)
                                                                       : sim::TerrainKind::Custom);
                }
            }
            copyObjects(map, terrain);
            terrain.resetGround();
            return terrain;
        }

        // Original tiles keep KaM Remake's per-tile passability (ADR-0004 point 3): every tile whose id
        // tiles.json defines gets the flags of its base tile, layered when a transition layer lies over it
        // (KaM Remake HasNoLayers, as mission_terrain's isWalkable reads it). Set everywhere, not only where
        // the corners would derive something else, so the result needs no comparison and is plainly
        // deterministic.
        void setTileBases(sim::Terrain& terrain, std::span<const data::TileLook> looks,
                          std::span<const data::TileDefinition> tiles) {
            for (std::int32_t y = 0; y < terrain.height(); ++y) {
                for (std::int32_t x = 0; x < terrain.width(); ++x) {
                    const std::uint8_t base = detail::tileBaseOf(looks[terrain.tileIndex(x, y)], tiles);
                    if (base != sim::kTileBaseNone) {
                        terrain.setTileBase(x, y, base);
                    }
                }
            }
        }

        // The stage is read from the base tile only when no transition layer covers it (KaM Remake reads
        // resources from tiles without layers), so a layered tile keeps no deposit. A table indexed by tile
        // id keeps the per-tile cost constant on 1024 x 1024 maps.
        void setDeposits(sim::Terrain& terrain, std::span<const data::TileLook> looks,
                         const data::DepositTable& deposits) {
            std::vector<std::uint8_t> byTile;
            for (const data::DepositEntry& entry : deposits.entries) {
                const std::uint8_t raw = sim::encodeDeposit(entry.deposit);
                for (const std::uint16_t tile : entry.tiles) {
                    if (tile >= byTile.size()) {
                        byTile.resize(static_cast<std::size_t>(tile) + 1, sim::kDepositNone);
                    }
                    byTile[tile] = raw;
                }
            }
            for (std::int32_t y = 0; y < terrain.height(); ++y) {
                for (std::int32_t x = 0; x < terrain.width(); ++x) {
                    const data::TileLook& look = looks[terrain.tileIndex(x, y)];
                    if (look.layers[0].kind == 0 && look.baseTile < byTile.size()) {
                        terrain.setDeposit(x, y, byTile[look.baseTile]);
                    }
                }
            }
        }

        // The rules the match plays the terrain with, so that the derivation mines as the match would.
        void deriveMapGround(sim::Terrain& terrain, const MissionTerrainRules& rules) {
            sim::PassabilityRules passability;
            // Without the whole object table or the deposit data the map cannot be played, only loaded.
            if (rules.elements.size() == data::kMapElementCount && rules.deposits != nullptr) {
                passability = sim::PassabilityRules(
                    rules.kinds, rules.elements.first<data::kMapElementCount>(), *rules.deposits);
            }
            sim::deriveGround(terrain, passability);
        }

    }

    OriginalMapResult loadOriginalMap(const data::MapFile& map, const data::TerrainTransitions& transitions,
                                      std::span<const data::TileDefinition> tiles) {
        if (std::string sizeError = checkSize(map); !sizeError.empty()) {
            return fail(std::move(sizeError));
        }
        data::TileLooksResult looks = data::tileLooksFromMap(map, transitions);
        if (!looks.ok()) {
            return fail("map tile looks: " + std::string(data::toString(looks.error)) + ": " + looks.message);
        }
        std::vector<std::uint8_t> vertexKinds = repairedKinds(map, looks.looks, tiles);
        nameCustomKinds(vertexKinds, map.verticesX, map.verticesY, looks.looks, tiles);
        sim::Terrain terrain = buildTerrain(map, vertexKinds);
        const auto kinds = terrain.kinds();
        data::SavedTerrainLook look{std::move(looks.looks),
                                    std::vector<std::uint8_t>(kinds.begin(), kinds.end())};
        return {.map = OriginalMap{std::move(terrain), std::move(look), {}, {}, {}, {}, {}, {}, {}, {}},
                .error = {},
                .mission = {}};
    }

    OriginalMapResult loadOriginalMap(const data::MapFile& map, const data::TerrainTransitions& transitions,
                                      const data::MissionScript& mission, const MissionTerrainRules& rules) {
        OriginalMapResult result = loadOriginalMap(map, transitions, rules.tiles);
        if (!result.ok()) {
            return result;
        }
        sim::Terrain& terrain = result.map->terrain;
        // Flattening works in KaM Remake height units so it rounds like KaM Remake; the result is scaled
        // after.
        std::vector<std::uint8_t> remakeHeights;
        remakeHeights.reserve(map.tiles.size());
        for (const data::MapTile& tile : map.tiles) {
            remakeHeights.push_back(tile.height);
        }
        // Fields set the saved look and the crop object here; their registry entries go to populateWorld.
        detail::MissionTerrainResult applied =
            detail::applyMissionTerrain(mission, rules, terrain, result.map->look.looks, remakeHeights);
        result.mission = std::move(applied.stats);
        result.map->houses = std::move(applied.houses);
        result.map->playerColors = applied.playerColors;
        result.map->units = std::move(applied.units);
        result.map->groups = std::move(applied.groups);
        result.map->groupOrders = std::move(applied.groupOrders);
        result.map->alliances = std::move(applied.alliances);
        result.map->houseLocks = std::move(applied.houseLocks);
        result.map->unitLocks = std::move(applied.unitLocks);
        result.map->tradeLocks = std::move(applied.tradeLocks);
        result.map->goals = std::move(applied.goals);
        result.map->clearUps = std::move(applied.clearUps);
        result.map->centerScreens = applied.centerScreens;
        result.map->fields = std::move(applied.fields);
        result.map->aiSetups = readAiSetups(mission.commands, terrain);
        // After the mission: its fields replace base tiles.
        setTileBases(terrain, result.map->look.looks, rules.tiles);
        if (rules.deposits != nullptr) {
            setDeposits(terrain, result.map->look.looks, *rules.deposits);
        }
        for (std::int32_t y = 0; y < terrain.height(); ++y) {
            for (std::int32_t x = 0; x < terrain.width(); ++x) {
                terrain.setMineSite(x, y, applied.mineSites[terrain.tileIndex(x, y)]);
            }
        }
        for (std::int32_t y = 0; y < terrain.vertexHeight(); ++y) {
            for (std::int32_t x = 0; x < terrain.vertexWidth(); ++x) {
                terrain.setVertexHeight(x, y, scaleMapHeight(remakeHeights[terrain.vertexIndex(x, y)]));
            }
        }
        // Last, because it reads the final surface.
        deriveMapGround(terrain, rules);
        return result;
    }

    OriginalMapResult loadMapFile(const std::filesystem::path& mapPath,
                                  const data::TerrainTransitions& transitions,
                                  const MissionTerrainRules* rules, std::string& missionNote) {
        missionNote.clear();
        if (isKrMapPath(mapPath)) {
            return loadOwnMap(mapPath, rules);
        }
        const data::MapReadResult file = data::readMap(mapPath);
        if (!file.ok()) {
            return fail(file.message.empty() ? std::string(data::toString(file.error)) : file.message);
        }
        std::filesystem::path missionPath = mapPath;
        missionPath.replace_extension(".dat");
        std::error_code ignored;
        const std::span<const data::TileDefinition> tiles =
            rules == nullptr ? std::span<const data::TileDefinition>{} : rules->tiles;
        if (!std::filesystem::is_regular_file(missionPath, ignored)) {
            missionNote = "no mission script '" + missionPath.string() + "'";
            return loadOriginalMap(file.file, transitions, tiles);
        }
        if (rules == nullptr) {
            missionNote = "the mission rules are missing, '" + missionPath.string() + "' is not applied";
            return loadOriginalMap(file.file, transitions);
        }
        const data::MissionReadResult mission = data::readMission(missionPath);
        if (!mission.ok()) {
            missionNote =
                "cannot read '" + missionPath.string() + "': " +
                (mission.message.empty() ? std::string(data::toString(mission.error)) : mission.message);
            return loadOriginalMap(file.file, transitions, tiles);
        }
        OriginalMapResult result = loadOriginalMap(file.file, transitions, mission.script, *rules);
        if (result.ok()) {
            if (std::string error = applyUnlockFile(mapPath, *rules, *result.map); !error.empty()) {
                return fail(std::move(error));
            }
            if (std::string error = applyEventsFile(mapPath, *rules, *result.map); !error.empty()) {
                return fail(std::move(error));
            }
        }
        return result;
    }

    namespace {

        // The index of the first group with a member on `tile`, as KaM Remake's States.GroupAt.
        std::optional<std::size_t> groupAt(std::span<const MissionGroup> groups, data::EventTile tile) {
            const sim::TilePos at{tile.x, tile.y};
            for (std::size_t i = 0; i < groups.size(); ++i) {
                if (std::ranges::any_of(groups[i].members,
                                        [&](const auto& member) { return member.tile == at; })) {
                    return i;
                }
            }
            return std::nullopt;
        }

        // The group tile of a group action, none for an action without a group.
        std::optional<data::EventTile> groupTileOf(const data::EventAction& action) {
            if (const auto* walk = std::get_if<data::WalkAction>(&action)) {
                return walk->group;
            }
            if (const auto* attack = std::get_if<data::AttackHouseAction>(&action)) {
                return attack->group;
            }
            if (const auto* halt = std::get_if<data::HaltAction>(&action)) {
                return halt->group;
            }
            if (const auto* attackUnit = std::get_if<data::AttackUnitAction>(&action)) {
                return attackUnit->group;
            }
            return std::nullopt;
        }

    }

    std::string checkEventGroups(const data::MissionEvents& file, std::span<const MissionGroup> groups) {
        for (const data::MissionEvent& event : file.events) {
            for (const data::EventAction& action : event.actions) {
                if (const auto tile = groupTileOf(action); tile && !groupAt(groups, *tile)) {
                    return "no group has a member on tile [" + std::to_string(tile->x) + ", " +
                           std::to_string(tile->y) + "]";
                }
            }
        }
        return {};
    }

    namespace {

        // The nodes of one `when` as sim takes them, appended to `out`; the reason when a key does not
        // resolve to a type below sim::kMaxGoalTypes.
        std::string convertCondition(const std::vector<data::EventCondition>& source,
                                     const data::HouseTypeTable& houses, const data::UnitTypeTable& units,
                                     std::vector<sim::ConditionNode>& out) {
            const auto addBit = [](std::uint64_t& mask, std::size_t type) {
                if (type >= sim::kMaxGoalTypes) {
                    return false;
                }
                mask |= std::uint64_t{1} << type;
                return true;
            };
            for (const data::EventCondition& node : source) {
                // EventOp and CompareOp, EventConditionKind and ConditionKind list the same names in the same
                // order.
                sim::ConditionNode result{.kind = static_cast<sim::ConditionKind>(node.kind),
                                          .op = static_cast<sim::CompareOp>(node.op),
                                          .hand = node.hand,
                                          .outcome =
                                              node.won ? sim::HandOutcome::Won : sim::HandOutcome::Lost,
                                          .value = node.value,
                                          .size = node.size};
                for (const std::string& key : node.houses) {
                    const auto found = std::ranges::find(houses.types, key, &data::HouseTypeDefinition::key);
                    if (found == houses.types.end() || !addBit(result.houses, found->id)) {
                        return "unknown house type '" + key + "' in a condition";
                    }
                }
                for (const std::string& key : node.units) {
                    std::vector<std::uint8_t> ids;
                    if (!data::expandUnitEntry(key, units, ids)) {
                        return "unknown unit entry '" + key + "' in a condition";
                    }
                    for (const std::uint8_t id : ids) {
                        if (!addBit(result.units, id)) {
                            return "unit type of '" + key + "' is past the condition masks";
                        }
                    }
                }
                out.push_back(result);
            }
            return {};
        }

    }

    std::string checkEventConditions(const data::MissionEvents& file, const data::HouseTypeTable& houses,
                                     const data::UnitTypeTable& units) {
        std::vector<sim::ConditionNode> scratch;
        for (const data::MissionEvent& event : file.events) {
            if (std::string error = convertCondition(event.when, houses, units, scratch); !error.empty()) {
                return error;
            }
        }
        return {};
    }

    std::vector<sim::MissionEvent> toSimEvents(const data::MissionEvents& file,
                                               std::span<const MissionGroup> groups,
                                               std::span<const sim::EntityId<sim::Group>> groupIds,
                                               const data::HouseTypeTable& houses,
                                               const data::UnitTypeTable& units) {
        const auto idAt = [&](data::EventTile tile) {
            const std::optional<std::size_t> index = groupAt(groups, tile);
            return index && *index < groupIds.size() ? groupIds[*index] : sim::EntityId<sim::Group>{};
        };
        std::vector<sim::MissionEvent> events;
        events.reserve(file.events.size());
        for (const data::MissionEvent& source : file.events) {
            sim::MissionEvent event;
            // A key that does not resolve was refused at load (checkEventConditions); the event then fails
            // World's validation and is dropped with the rest.
            convertCondition(source.when, houses, units, event.when);
            if (event.when.empty()) {
                // A missing `when` is true; sim takes no empty tree, and time >= 0 always holds.
                event.when.push_back(
                    sim::ConditionNode{.kind = sim::ConditionKind::Time, .op = sim::CompareOp::AtLeast});
            }
            if (source.on) {
                event.on = {
                    .kind = sim::EventFilterKind::Attacked, .hand = source.on->hand, .by = source.on->by};
            }
            for (const data::EventAction& action : source.actions) {
                if (const auto* message = std::get_if<data::MessageAction>(&action)) {
                    event.actions.push_back(sim::MessageAction{.hand = message->hand, .text = message->text});
                } else if (const auto* walk = std::get_if<data::WalkAction>(&action)) {
                    sim::OrderGroupWalk order{idAt(walk->group), {walk->to.x, walk->to.y}, std::nullopt};
                    if (walk->facing) {
                        // UnitDirection and Direction list N..NW in the same order.
                        order.direction = static_cast<sim::Direction>(*walk->facing);
                    }
                    event.actions.push_back(sim::GroupWalkAction{order});
                } else if (const auto* attack = std::get_if<data::AttackHouseAction>(&action)) {
                    event.actions.push_back(
                        sim::GroupAttackHouseAction{idAt(attack->group), {attack->house.x, attack->house.y}});
                } else if (const auto* halt = std::get_if<data::HaltAction>(&action)) {
                    event.actions.push_back(sim::GroupHaltAction{idAt(halt->group)});
                } else {
                    const auto& attackUnit = std::get<data::AttackUnitAction>(action);
                    event.actions.push_back(sim::GroupAttackUnitAction{idAt(attackUnit.group)});
                }
            }
            events.push_back(std::move(event));
        }
        return events;
    }

    void applyHouseStart(sim::World& world, sim::EntityId<sim::House> id, const MissionHouse& house) {
        if (house.damage != 0) {
            world.setHouseDamage(id, house.damage);
        }
        const sim::House* placed = world.houses().get(id);
        if (placed != nullptr && house.deliveryMode != sim::DeliveryMode::Delivery &&
            world.houseTypes().types[placed->type].acceptsWares()) {
            world.setHouseTerms(id, house.deliveryMode, placed->notAccept, placed->notAcceptRecruit);
        }
        if (house.closedForWorker) {
            world.closeForWorker(id);
        }
        if (house.rallyPoint) {
            world.setStartRallyPoint(id, *house.rallyPoint);
        }
    }

    InsertedHouse insertMissionHouse(sim::World& world, const MissionHouse& house) {
        InsertedHouse inserted{.id = world.insertBuiltHouse(house.type, house.owner, house.x, house.y)};
        const sim::EntityId<sim::House> id = inserted.id;
        if (id.empty()) {
            return inserted;
        }
        if (house.repair) {
            world.setRepair(house.owner, id, true);
        }
        applyHouseStart(world, id, house);
        for (std::size_t ware = 0; ware < house.stock.size(); ++ware) {
            if (house.stock[ware] != 0) {
                world.addStoreWares(id, ware, house.stock[ware]);
            }
            if (house.input[ware] != 0) {
                world.addInputWares(id, ware, house.input[ware]);
            }
            if (house.output[ware] != 0) {
                world.addOutputWares(id, ware, house.output[ware]);
            }
        }
        for (std::uint8_t i = 0; i < house.recruits; ++i) {
            if (!world.placeRecruit(id)) {
                ++inserted.missingRecruits;
            }
        }
        return inserted;
    }

    PopulateFailures populateWorld(sim::World& world, const OriginalMap& map, PopulatedIds* ids) {
        PopulateFailures failures;
        PopulatedIds placed;
        for (const MissionAlliance& alliance : map.alliances) {
            world.setAlliance(alliance.hand, alliance.other, alliance.alliance);
        }
        for (const MissionHouseLock& lock : map.houseLocks) {
            if (lock.all) {
                world.releaseAllHouses(lock.hand);
            } else {
                world.setHouseLock(lock.hand, lock.type, lock.mode);
            }
        }
        for (const MissionUnitLock& lock : map.unitLocks) {
            if (lock.townHall) {
                world.setTownHallMilitiaLock(lock.hand, true);
            } else {
                world.setUnitLock(lock.hand, lock.type, true);
            }
        }
        for (const MissionTradeLock& lock : map.tradeLocks) {
            world.setTradeLock(lock.hand, lock.ware, true);
        }
        // Before the houses: placing one complete fires its rules.
        for (const MissionUnlockRule& rule : map.unlockRules) {
            world.setUnlockRule(rule.hand, rule.when, rule.type, rule.mode);
        }
        for (const MissionHouse& house : map.houses) {
            // A mission can place a house without a check of its ground; one off the map or on another's
            // tiles would lose its locks when the other is destroyed, and every later save would be refused.
            if (!fitsUnlocked(world, house)) {
                placed.houses.emplace_back();
                ++failures.houses;
                continue;
            }
            const InsertedHouse inserted = insertMissionHouse(world, house);
            placed.houses.push_back(inserted.id);
            if (inserted.id.empty()) {
                ++failures.houses;
            }
            failures.units += static_cast<std::size_t>(inserted.missingRecruits);
        }
        for (const MissionField& field : map.fields) {
            if (!world.insertMissionField(field.tile, field.kind, field.stage)) {
                ++failures.fields;
            }
        }
        // The fields close tiles to wolves and crabs; the units below and anything that reads the world
        // before tick 1 see the passability a load of this world would rebuild.
        world.finishSetup();
        // Units and groups never share a command, so merging by command restores the file order.
        auto unit = map.units.begin();
        auto group = map.groups.begin();
        std::vector<sim::EntityId<sim::Group>>& groupIds = placed.groups; // empty where not inserted
        groupIds.reserve(map.groups.size());
        while (unit != map.units.end() || group != map.groups.end()) {
            if (group == map.groups.end() || (unit != map.units.end() && unit->command < group->command)) {
                placed.units.push_back(world.insertUnit(unit->type, unit->owner, unit->tile, unit->direction,
                                                        unit->condition, unit->fishCount));
                if (placed.units.back().empty()) {
                    ++failures.units;
                }
                ++unit;
            } else {
                groupIds.push_back(
                    world.insertGroup(group->owner, group->direction, group->unitsPerRow, group->members));
                if (groupIds.back().empty()) {
                    ++failures.groups;
                }
                ++group;
            }
        }
        // After every house, road, unit and group, as KaM Remake's PostLoadMission: the orders see the
        // final terrain and every unit.
        for (const MissionGroupOrder& order : map.groupOrders) {
            if (order.group >= groupIds.size() || groupIds[order.group].empty() ||
                !world.orderGroupWalk(groupIds[order.group], order.tile, order.direction,
                                      sim::OrderSource::Mission)) {
                ++failures.groupOrders;
            }
        }
        if (ids != nullptr) {
            *ids = std::move(placed);
        }
        return failures;
    }

}