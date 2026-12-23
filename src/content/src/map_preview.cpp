#include <kr/content/kr_map.hpp>
#include <kr/content/map_preview.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/data/house_footprint.hpp>
#include <kr/sim/passability.hpp>
#include <kr/sim/placement.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

namespace kr::content {

    namespace {

        // KaM Remake's script id of the storehouse SET_STOCK places.
        constexpr std::int32_t kStoreScriptId = 11;
        // CLEAR_UP with this x reveals the whole map.
        constexpr std::int32_t kClearUpAll = 255;
        constexpr std::int32_t kNoHand = -1;

        // Round to nearest of num / den for den > 0, half away from zero.
        [[nodiscard]] std::int32_t roundDiv(std::int32_t num, std::int32_t den) noexcept {
            return num >= 0 ? (num + den / 2) / den : -((-num + den / 2) / den);
        }

        // Round to nearest of num / den for num >= 0, den > 0, half to even (Delphi's Round).
        [[nodiscard]] std::int32_t roundDivEven(std::int64_t num, std::int64_t den) noexcept {
            std::int64_t quotient = num / den;
            const std::int64_t twice = (num % den) * 2;
            if (twice > den || (twice == den && quotient % 2 != 0)) {
                ++quotient;
            }
            return static_cast<std::int32_t>(quotient);
        }

        // What stands for a player without a start, gathered from what they own, offered in the map's order.
        struct StandIn {
            std::optional<sim::TilePos> store;
            std::optional<sim::TilePos> house;
            std::optional<sim::TilePos> unit;

            void addHouse(sim::TilePos at, bool isStore) noexcept {
                std::optional<sim::TilePos>& first = isStore ? store : house;
                if (!first) {
                    first = at;
                }
            }
            void addUnit(sim::TilePos at) noexcept {
                if (!unit) {
                    unit = at;
                }
            }
            [[nodiscard]] std::optional<sim::TilePos> tile() const noexcept {
                return store ? store : house ? house : unit;
            }
        };

        struct PreviewTile {
            std::int32_t owner = kNoHand;
            bool revealed = false;
        };

        // One pass over the commands, as KaM Remake's preview parser: owners and reveal per map vertex
        // (a vertex record is the tile whose top-left corner it is; the last column and row show nowhere).
        class PreviewPass {
        public:
            PreviewPass(const data::MapFile& map, const MapPreviewRules& rules, std::optional<int> revealFor,
                        std::size_t handCount)
                : m_map(map), m_rules(rules), m_revealFor(revealFor),
                  m_tiles(static_cast<std::size_t>(map.verticesX) * static_cast<std::size_t>(map.verticesY)),
                  m_starts(handCount), m_standIns(handCount) {}

            void apply(const data::MissionCommand& command) {
                const std::string_view name = command.name;
                const auto p = [&command](std::size_t index) { return command.param(index).value_or(-1); };
                if (name == "SET_CURR_PLAYER") {
                    m_hand = p(0); // taken literally, unlike the game's loader
                } else if (name == "SET_HOUSE") {
                    setHouse(p(0), p(1), p(2));
                } else if (name == "CENTER_SCREEN") {
                    if (inMap(p(0), p(1)) && m_hand >= 0 && std::cmp_less(m_hand, m_starts.size())) {
                        m_starts[static_cast<std::size_t>(m_hand)] = MapPreviewTile{p(0), p(1)};
                    }
                } else if (name == "SET_STREET" || name == "SET_FIELD" || name == "SET_WINEFIELD") {
                    setOwner(p(0), p(1));
                } else if (name == "SET_UNIT") {
                    setUnit(p(0), p(1), p(2));
                } else if (name == "SET_STOCK") {
                    // Remake checks the second and third parameters here and places the store one tile
                    // right and down of the game's; with the usual two parameters nothing is drawn.
                    if (inMap(p(1), p(2))) {
                        setHouse(kStoreScriptId, p(0) + 1, p(1) + 1);
                        setOwner(p(0) - 2, p(1) + 1);
                        setOwner(p(0) - 1, p(1) + 1);
                        setOwner(p(0), p(1) + 1);
                    }
                } else if (name == "SET_GROUP") {
                    setGroup(command);
                } else if (name == "CLEAR_UP") {
                    if (p(0) == kClearUpAll) {
                        revealAll();
                    } else if (inMap(p(0), p(1))) {
                        revealCircle(p(0), p(1), p(2));
                    }
                }
            }

            // What the commands of a .dat say, taken from a map of the project's own format. Its types are
            // checked by its reader, so they index the rules' tables.
            void apply(const OriginalMap& content) {
                const sim::Terrain& terrain = content.terrain;
                for (std::int32_t y = 0; y < terrain.height(); ++y) {
                    for (std::int32_t x = 0; x < terrain.width(); ++x) {
                        const std::uint8_t owner = terrain.roadOwnerAt(x, y);
                        if (owner != sim::kRoadOwnerNone &&
                            terrain.overlayAt(x, y) == sim::TileOverlay::Road) {
                            m_hand = owner;
                            setOwner(x, y);
                        }
                    }
                }
                const auto store = m_rules.houseTable.typeOfScriptId(kStoreScriptId);
                for (const MissionHouse& house : content.houses) {
                    m_hand = house.owner;
                    if (StandIn* standIn = currentStandIn()) {
                        standIn->addHouse({house.x, house.y}, store == house.type);
                    }
                    if (house.type < m_rules.housesByType.size()) {
                        placeHouse(m_rules.housesByType[house.type], house.x, house.y);
                    }
                }
                for (const MissionUnit& unit : content.units) {
                    m_hand = unit.owner;
                    const auto type = static_cast<std::size_t>(unit.type);
                    if (type < m_rules.unitsByType.size()) {
                        placeUnit(m_rules.unitsByType[type], unit.tile.x, unit.tile.y);
                    }
                }
                for (const MissionGroup& group : content.groups) {
                    m_hand = group.owner;
                    if (group.members.empty()) {
                        continue;
                    }
                    const auto type = static_cast<std::size_t>(group.members.front().type);
                    if (type >= m_rules.groupSightByType.size()) {
                        continue;
                    }
                    const sim::TilePos origin = group.members.front().tile;
                    if (StandIn* standIn = currentStandIn()) {
                        standIn->addUnit(origin);
                    }
                    for (const sim::World::MemberPlacement& member : group.members) {
                        setOwner(member.tile.x, member.tile.y);
                    }
                    revealCircle(origin.x, origin.y, m_rules.groupSightByType[type]);
                }
                for (const MissionClearUp& clearUp : content.clearUps) {
                    m_hand = clearUp.hand;
                    if (clearUp.all) {
                        revealAll();
                    } else if (inMap(clearUp.at.x, clearUp.at.y)) {
                        revealCircle(clearUp.at.x, clearUp.at.y, clearUp.radius);
                    }
                }
                for (std::size_t hand = 0; hand < m_starts.size() && hand < content.centerScreens.size();
                     ++hand) {
                    if (const auto& centre = content.centerScreens[hand]) {
                        m_starts[hand] = MapPreviewTile{centre->x, centre->y};
                    }
                }
            }

            [[nodiscard]] const PreviewTile& at(std::int32_t x, std::int32_t y) const {
                return m_tiles[index(x, y)];
            }

            [[nodiscard]] std::vector<std::optional<MapPreviewTile>> takeStarts() {
                for (std::size_t hand = 0; hand < m_starts.size(); ++hand) {
                    const std::optional<sim::TilePos> standIn = m_standIns[hand].tile();
                    if (!m_starts[hand] && standIn) {
                        m_starts[hand] = MapPreviewTile{standIn->x, standIn->y};
                    }
                }
                return std::move(m_starts);
            }

        private:
            // Of the player the commands are for; null for none of the previewed locations.
            [[nodiscard]] StandIn* currentStandIn() noexcept {
                return m_hand >= 0 && std::cmp_less(m_hand, m_standIns.size())
                           ? &m_standIns[static_cast<std::size_t>(m_hand)]
                           : nullptr;
            }

            [[nodiscard]] bool reveals() const noexcept { return !m_revealFor || m_hand == *m_revealFor; }

            [[nodiscard]] bool inMap(std::int32_t x, std::int32_t y) const noexcept {
                return x >= 0 && x < m_map.verticesX && y >= 0 && y < m_map.verticesY;
            }

            [[nodiscard]] std::size_t index(std::int32_t x, std::int32_t y) const noexcept {
                return static_cast<std::size_t>(y) * static_cast<std::size_t>(m_map.verticesX) +
                       static_cast<std::size_t>(x);
            }

            void setOwner(std::int32_t x, std::int32_t y) {
                if (inMap(x, y)) {
                    m_tiles[index(x, y)].owner = m_hand;
                }
            }

            // Remake passes the radius as a 16-bit word, so a negative one wraps to a huge disc.
            void revealCircle(std::int32_t x, std::int32_t y, std::int32_t radius) {
                if (!reveals()) {
                    return;
                }
                const std::int64_t r = static_cast<std::uint16_t>(radius);
                const std::int64_t top = std::max<std::int64_t>(y - r, 0);
                const std::int64_t bottom = std::min<std::int64_t>(y + r, m_map.verticesY - 1);
                const std::int64_t left = std::max<std::int64_t>(x - r, 0);
                const std::int64_t right = std::min<std::int64_t>(x + r, m_map.verticesX - 1);
                for (std::int64_t i = top; i <= bottom; ++i) {
                    for (std::int64_t k = left; k <= right; ++k) {
                        if ((x - k) * (x - k) + (y - i) * (y - i) <= r * r) {
                            m_tiles[index(static_cast<std::int32_t>(k), static_cast<std::int32_t>(i))]
                                .revealed = true;
                        }
                    }
                }
            }

            void setHouse(std::int32_t scriptId, std::int32_t x, std::int32_t y) {
                if (scriptId < 0 || std::cmp_greater_equal(scriptId, m_rules.houses.size()) || !inMap(x, y)) {
                    return;
                }
                if (const auto& house = m_rules.houses[static_cast<std::size_t>(scriptId)]) {
                    if (StandIn* standIn = currentStandIn()) {
                        standIn->addHouse({x, y}, scriptId == kStoreScriptId);
                    }
                    placeHouse(*house, x, y);
                }
            }

            void placeHouse(const MapPreviewRules::House& house, std::int32_t x, std::int32_t y) {
                revealCircle(x, y, house.sight);
                for (std::size_t row = 0; row < data::kHousePlanSize; ++row) {
                    for (std::size_t column = 0; column < data::kHousePlanSize; ++column) {
                        if (house.plan[row][column] != data::HousePlanTile::None) {
                            setOwner(x + static_cast<std::int32_t>(column) -
                                         static_cast<std::int32_t>(data::kHousePlanPositionColumn),
                                     y + static_cast<std::int32_t>(row) -
                                         static_cast<std::int32_t>(data::kHousePlanPositionRow));
                        }
                    }
                }
            }

            [[nodiscard]] const MapPreviewRules::Unit* unitOf(std::int32_t scriptId) const noexcept {
                if (scriptId < 0 || std::cmp_greater_equal(scriptId, m_rules.units.size())) {
                    return nullptr;
                }
                const auto& unit = m_rules.units[static_cast<std::size_t>(scriptId)];
                return unit ? &*unit : nullptr;
            }

            void setUnit(std::int32_t scriptId, std::int32_t x, std::int32_t y) {
                if (const MapPreviewRules::Unit* unit = unitOf(scriptId)) {
                    placeUnit(*unit, x, y);
                }
            }

            void placeUnit(const MapPreviewRules::Unit& unit, std::int32_t x, std::int32_t y) {
                if (unit.animal || !inMap(x, y)) {
                    return;
                }
                if (StandIn* standIn = currentStandIn()) {
                    standIn->addUnit({x, y});
                }
                setOwner(x, y);
                revealCircle(x, y, unit.sight);
            }

            void revealAll() {
                if (reveals()) {
                    for (PreviewTile& tile : m_tiles) {
                        tile.revealed = true;
                    }
                }
            }

            // Members on their formation tiles; a group with a member on the map reveals around its origin
            // with the sight of the SET_UNIT type of the same id (the group's own type past that table), as
            // the original's preview does. One disc per group: a script may name tens of thousands of
            // members.
            void setGroup(const data::MissionCommand& command) {
                const auto p = [&command](std::size_t index) { return command.param(index).value_or(-1); };
                const std::int32_t scriptId = p(0);
                const std::int32_t x = p(1);
                const std::int32_t y = p(2);
                const std::int32_t direction = p(3);
                const std::int32_t unitsPerRow = std::min(p(4), sim::kMaxGroupParameter);
                const std::int32_t count = std::min(p(5), sim::kMaxGroupParameter);
                if (scriptId < 0 || std::cmp_greater_equal(scriptId, m_rules.groups.size()) || !inMap(x, y)) {
                    return;
                }
                const auto& group = m_rules.groups[static_cast<std::size_t>(scriptId)];
                // A group with a bad direction or row width has no formation to draw.
                if (!group || direction < 0 || direction >= sim::kDirectionCount || unitsPerRow <= 0) {
                    return;
                }
                if (StandIn* standIn = currentStandIn(); standIn != nullptr && count > 0) {
                    standIn->addUnit({x, y});
                }
                const MapPreviewRules::Unit* sightUnit = unitOf(scriptId);
                const std::int16_t sight = sightUnit != nullptr ? sightUnit->sight : group->sight;
                bool anyFits = false;
                for (std::int32_t i = 0; i < count; ++i) {
                    const sim::GroupPosition position =
                        sim::positionInGroup({x, y}, static_cast<sim::Direction>(direction), i, unitsPerRow,
                                             m_map.verticesX - 1, m_map.verticesY - 1);
                    if (position.fits) {
                        setOwner(position.tile.x, position.tile.y);
                        anyFits = true;
                    }
                }
                if (anyFits) {
                    revealCircle(x, y, sight);
                }
            }

            const data::MapFile& m_map;
            const MapPreviewRules& m_rules;
            std::optional<std::int32_t> m_revealFor;
            std::int32_t m_hand = kNoHand;
            std::vector<PreviewTile> m_tiles;
            std::vector<std::optional<MapPreviewTile>> m_starts;
            std::vector<StandIn> m_standIns; // index = location
        };

        // Remake's sepia: the classic sepia matrix, then 40 % of it mixed with 60 % of the original.
        [[nodiscard]] data::Rgb8 sepia(data::Rgb8 c) noexcept {
            const auto tone = [&c](std::int32_t kr, std::int32_t kg, std::int32_t kb, std::uint8_t original) {
                const std::int32_t toned = std::min((kr * c.r + kg * c.g + kb * c.b + 500) / 1000, 255);
                return static_cast<std::uint8_t>((4 * toned + 6 * original + 5) / 10);
            };
            return {
                .r = tone(393, 769, 189, c.r), .g = tone(349, 686, 168, c.g), .b = tone(272, 534, 131, c.b)};
        }

        // KaM Remake's terrain lighting: the slope against the west and south neighbours, +-64 at most.
        // `height` is the map's height in tiles: the south neighbour of the last row is the row itself.
        [[nodiscard]] std::int32_t light(const data::MapFile& map, std::int32_t x, std::int32_t y,
                                         std::int32_t height) noexcept {
            const std::int32_t west = map.tileAt(std::max(x - 1, 0), y).height;
            const std::int32_t south = map.tileAt(x, std::min(y + 1, height - 1)).height;
            // (h - (south + west) / 2) / 22 clamped to -1..1, times 64; the quotient never ends in .5.
            const std::int32_t slope = 2 * map.tileAt(x, y).height - south - west;
            return std::clamp(roundDiv(slope * 16, 11), -64, 64);
        }

        [[nodiscard]] std::uint8_t lit(std::uint8_t channel, std::int32_t amount) noexcept {
            return static_cast<std::uint8_t>(std::clamp(channel + amount, 0, 255));
        }

        // The height of a .map that the import scaled to `height`, so that both formats are lit alike.
        [[nodiscard]] std::uint8_t mapHeight(std::uint8_t height) noexcept {
            return static_cast<std::uint8_t>((std::int32_t{height} * 10 + 8) / 17);
        }
        static_assert(sim::scaleMapHeight(100) == 170);

        // The tile id a tile of ours is drawn with: the saved look while the corners keep the kinds it was
        // made for, else the base tile of the lowest of the corner kinds in the layer order.
        [[nodiscard]] std::uint16_t drawnTile(const OriginalMap& content, const MapPreviewRules& rules,
                                              std::int32_t x, std::int32_t y) {
            const sim::Terrain& terrain = content.terrain;
            const std::array<std::pair<std::int32_t, std::int32_t>, 4> corners{
                {{x, y}, {x + 1, y}, {x + 1, y + 1}, {x, y + 1}}};
            const std::size_t tile = terrain.tileIndex(x, y);
            const data::SavedTerrainLook& saved = content.look;
            if (tile < saved.looks.size() && saved.looks[tile].baseTile != 0xFFFF &&
                std::ranges::all_of(
                    corners,
                    [&](const auto& corner) {
                        const std::size_t vertex = terrain.vertexIndex(corner.first, corner.second);
                        return vertex < saved.kindSnapshot.size() &&
                               saved.kindSnapshot[vertex] ==
                                   static_cast<std::uint8_t>(terrain.kindAt(corner.first, corner.second));
                    })) {
                return saved.looks[tile].baseTile;
            }
            std::optional<std::pair<std::int16_t, std::size_t>> lowest;
            for (const auto& [cornerX, cornerY] : corners) {
                const auto kind = static_cast<std::size_t>(terrain.kindAt(cornerX, cornerY));
                if (kind < rules.kindTiles.size()) {
                    const std::pair key{rules.kindTiles[kind].order, kind};
                    lowest = lowest ? std::min(*lowest, key) : key;
                }
            }
            return lowest ? rules.kindTiles[lowest->second].tileId : std::uint16_t{0};
        }

        [[nodiscard]] data::MapFile previewTerrain(const OriginalMap& content, const MapPreviewRules& rules) {
            const sim::Terrain& terrain = content.terrain;
            data::MapFile map;
            map.verticesX = terrain.vertexWidth();
            map.verticesY = terrain.vertexHeight();
            map.tiles.resize(static_cast<std::size_t>(map.verticesX) *
                             static_cast<std::size_t>(map.verticesY));
            for (std::int32_t y = 0; y < map.verticesY; ++y) {
                for (std::int32_t x = 0; x < map.verticesX; ++x) {
                    data::MapTile& tile = map.tiles[terrain.vertexIndex(x, y)];
                    tile.height = mapHeight(terrain.heightAt(x, y));
                    if (x < terrain.width() && y < terrain.height()) {
                        tile.terrain = drawnTile(content, rules, x, y);
                    }
                }
            }
            return map;
        }

        [[nodiscard]] MapPreview draw(const data::MapFile& map,
                                      std::span<const data::MissionCommand> commands,
                                      const OriginalMap* content, const MapPreviewRules& rules,
                                      std::optional<int> revealFor, std::span<const data::Rgb8> handColors,
                                      bool wholeMap);

    }

    std::optional<sim::TilePos> playerStandIn(const OriginalMap& map, const data::HouseTypeTable& houses,
                                              std::uint8_t player) {
        StandIn standIn;
        const auto store = houses.typeOfScriptId(kStoreScriptId);
        for (const MissionHouse& house : map.houses) {
            if (house.owner == player) {
                standIn.addHouse({house.x, house.y}, store == house.type);
            }
        }
        for (const MissionUnit& unit : map.units) {
            if (unit.owner == player) {
                standIn.addUnit(unit.tile);
            }
        }
        for (const MissionGroup& group : map.groups) {
            if (group.owner == player && !group.members.empty()) {
                standIn.addUnit(group.members.front().tile);
            }
        }
        return standIn.tile();
    }

    MapPreviewRules makeMapPreviewRules(const SimData& data, const ImportData& importData,
                                        std::vector<data::Rgb8> tileColors) {
        MapPreviewRules rules;
        rules.tileColors = std::move(tileColors);
        const sim::UnitDefinitions& units = data.unitDefinitions;
        rules.houses.resize(data::kHouseScriptIdCount);
        for (std::uint8_t id = 0; id < data::kHouseScriptIdCount; ++id) {
            if (const auto type = data.houseTypes.typeOfScriptId(id)) {
                rules.houses[id] = MapPreviewRules::House{
                    .plan = data.houseTypes.types[*type].plan,
                    .sight = *type < units.houseSight.size() ? units.houseSight[*type] : std::int16_t{0}};
            }
        }
        const auto unitOf =
            [&units](std::optional<std::size_t> type) -> std::optional<MapPreviewRules::Unit> {
            if (!type || *type >= units.types.types.size()) {
                return std::nullopt;
            }
            return MapPreviewRules::Unit{.animal = units.types.types[*type].kind == data::UnitKind::Animal,
                                         .sight = *type < units.stats.size() ? units.stats[*type].sight
                                                                             : std::int16_t{0}};
        };
        rules.units.resize(data::kUnitScriptUnitIdCount);
        for (std::uint8_t id = 0; id < data::kUnitScriptUnitIdCount; ++id) {
            rules.units[id] = unitOf(units.types.typeOfScriptUnitId(id));
        }
        rules.groups.resize(data::kUnitScriptGroupIdCount);
        for (std::uint8_t id = 0; id < data::kUnitScriptGroupIdCount; ++id) {
            rules.groups[id] = unitOf(units.types.typeOfScriptGroupId(id));
        }

        rules.tiles = importData.tileDefinitions;
        rules.houseTable = data.houseTypes;
        rules.unitTable = units.types;
        rules.wares = data.wares;
        rules.fieldStages = data.fieldStages;
        rules.houseMaxHealth = units.houseMaxHealth;
        rules.playerColors = importData.playerColors;
        rules.kindTiles = data.terrainKinds.baseTiles();
        for (std::size_t type = 0; type < data.houseTypes.types.size(); ++type) {
            rules.housesByType.push_back(
                {.plan = data.houseTypes.types[type].plan,
                 .sight = type < units.houseSight.size() ? units.houseSight[type] : std::int16_t{0}});
        }
        for (std::size_t type = 0; type < units.types.types.size(); ++type) {
            const MapPreviewRules::Unit unit = unitOf(type).value_or(MapPreviewRules::Unit{});
            rules.unitsByType.push_back(unit);
            rules.groupSightByType.push_back(unit.sight);
        }
        // A group reveals with the sight of the SET_UNIT type that shares its script id (setGroup).
        for (std::uint8_t id = 0; id < data::kUnitScriptGroupIdCount; ++id) {
            const auto type = units.types.typeOfScriptGroupId(id);
            if (type && *type < rules.groupSightByType.size() && id < rules.units.size() && rules.units[id]) {
                rules.groupSightByType[*type] = rules.units[id]->sight;
            }
        }
        return rules;
    }

    std::optional<MapPreviewSource> readMapPreview(const std::filesystem::path& mapPath,
                                                   const MapPreviewRules& rules) {
        if (isKrMapPath(mapPath)) {
            KrMapReadResult read = readKrMap(mapPath, {.tiles = rules.tiles,
                                                       .houses = rules.houseTable,
                                                       .units = rules.unitTable,
                                                       .wares = rules.wares,
                                                       .fieldStages = rules.fieldStages,
                                                       .playerColors = rules.playerColors,
                                                       .houseMaxHealth = rules.houseMaxHealth});
            if (!read.ok()) {
                return std::nullopt;
            }
            auto document = std::make_shared<const MapDocument>(std::move(*read.document));
            data::MapFile map = previewTerrain(document->map, rules);
            return MapPreviewSource{.map = std::move(map), .commands = {}, .own = std::move(document)};
        }
        data::MapReadResult map = data::readMap(mapPath);
        std::filesystem::path datPath = mapPath;
        datPath.replace_extension(".dat");
        data::MissionReadResult mission = data::readMission(datPath);
        if (!map.ok() || !mission.ok()) {
            return std::nullopt;
        }
        return MapPreviewSource{
            .map = std::move(map.file), .commands = std::move(mission.script.commands), .own = nullptr};
    }

    MapPreview renderMapPreview(const data::MapFile& map, std::span<const data::MissionCommand> commands,
                                const MapPreviewRules& rules, std::optional<int> revealFor,
                                std::span<const data::Rgb8> handColors, bool wholeMap) {
        return draw(map, commands, nullptr, rules, revealFor, handColors, wholeMap);
    }

    MapPreview renderMapPreview(const MapPreviewSource& source, const MapPreviewRules& rules,
                                std::optional<int> revealFor, std::span<const data::Rgb8> handColors,
                                bool wholeMap) {
        return draw(source.map, source.commands, source.own ? &source.own->map : nullptr, rules, revealFor,
                    handColors, wholeMap);
    }

    namespace {

        MapPreview draw(const data::MapFile& map, std::span<const data::MissionCommand> commands,
                        const OriginalMap* content, const MapPreviewRules& rules,
                        std::optional<int> revealFor, std::span<const data::Rgb8> handColors, bool wholeMap) {
            MapPreview preview;
            const std::int32_t width = map.verticesX - 1;
            const std::int32_t height = map.verticesY - 1;
            if (width <= 0 || height <= 0 ||
                map.tiles.size() !=
                    static_cast<std::size_t>(map.verticesX) * static_cast<std::size_t>(map.verticesY)) {
                preview.starts.resize(handColors.size());
                return preview;
            }
            PreviewPass pass(map, rules, revealFor, handColors.size());
            for (const data::MissionCommand& command : commands) {
                pass.apply(command);
            }
            if (content != nullptr) {
                pass.apply(*content);
            }
            preview.starts = pass.takeStarts();

            MapPreviewImage& image = preview.image;
            image.width = width;
            image.height = height;
            image.rgba.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4);
            std::size_t out = 0;
            for (std::int32_t y = 0; y < height; ++y) {
                for (std::int32_t x = 0; x < width; ++x) {
                    const PreviewTile& tile = pass.at(x, y);
                    const bool revealed = wholeMap || tile.revealed;
                    // An unrevealed tile stays black: Remake's 88 % black turns opaque in the sepia pass.
                    data::Rgb8 color{};
                    if (revealed && tile.owner >= 0 && std::cmp_less(tile.owner, handColors.size())) {
                        color = handColors[static_cast<std::size_t>(tile.owner)];
                    } else if (revealed) {
                        const std::uint16_t terrain = map.tileAt(x, y).terrain;
                        const data::Rgb8 base =
                            terrain < rules.tileColors.size() ? rules.tileColors[terrain] : data::Rgb8{};
                        const std::int32_t amount = light(map, x, y, height);
                        color = {
                            .r = lit(base.r, amount), .g = lit(base.g, amount), .b = lit(base.b, amount)};
                    }
                    const data::Rgb8 toned = sepia(color);
                    image.rgba[out++] = toned.r;
                    image.rgba[out++] = toned.g;
                    image.rgba[out++] = toned.b;
                    image.rgba[out++] = 255;
                }
            }
            return preview;
        }

        // Where the picture sits in its `side` square: the longer side fills it, the shorter is centred.
        struct PaintRect {
            int left = 0;
            int top = 0;
            int width = 0;
            int height = 0;
        };

        [[nodiscard]] PaintRect paintRect(int imageWidth, int imageHeight, int side) noexcept {
            int paintWidth = side;
            int paintHeight = side;
            if (imageWidth > imageHeight) {
                paintHeight = roundDivEven(std::int64_t{side} * imageHeight, imageWidth);
            } else {
                paintWidth = roundDivEven(std::int64_t{side} * imageWidth, imageHeight);
            }
            return {(side - paintWidth) / 2, (side - paintHeight) / 2, paintWidth, paintHeight};
        }

        // A marker's centre in the `side` square, kept `radius` inside the picture like Remake's
        // MapCoordsToLocal.
        struct Point {
            int x = 0;
            int y = 0;
        };

        [[nodiscard]] Point markerCentre(const MapPreviewMarker& marker, int imageWidth, int imageHeight,
                                         int side, int radius) noexcept {
            const PaintRect paint = paintRect(imageWidth, imageHeight, side);
            const std::int64_t x = std::max(0, marker.tile.x);
            const std::int64_t y = std::max(0, marker.tile.y);
            return {paint.left + std::clamp(roundDivEven(x * paint.width, imageWidth), radius,
                                            std::max(radius, paint.width - radius)),
                    paint.top + std::clamp(roundDivEven(y * paint.height, imageHeight), radius,
                                           std::max(radius, paint.height - radius))};
        }

        // Source-over of an Outline texel (straight RGBA) onto an opaque or transparent pixel.
        void blendTexel(std::uint8_t* pixel, const std::uint8_t* texel) noexcept {
            const int alpha = texel[3];
            if (alpha == 0) {
                return;
            }
            for (int c = 0; c < 3; ++c) {
                pixel[c] =
                    static_cast<std::uint8_t>((texel[c] * alpha + pixel[c] * (255 - alpha) + 127) / 255);
            }
            pixel[3] = static_cast<std::uint8_t>(alpha + (pixel[3] * (255 - alpha) + 127) / 255);
        }

        constexpr int kDiscVertices = 16;
        constexpr double kPi = 3.14159265358979323846;

        // Remake's WriteCircle: a filled 16-gon with vertices at sin/cos of i/8 pi, sampled at pixel centres.
        void fillDisc(MapPreviewImage& image, Point centre, int radius, data::Rgb8 color,
                      std::uint8_t alpha) {
            std::array<std::pair<double, double>, kDiscVertices> poly{};
            for (int i = 0; i < kDiscVertices; ++i) {
                const double angle = i / 8.0 * kPi;
                poly[static_cast<std::size_t>(i)] = {centre.x + std::sin(angle) * radius,
                                                     centre.y + std::cos(angle) * radius};
            }
            for (int y = std::max(0, centre.y - radius); y <= std::min(image.height - 1, centre.y + radius);
                 ++y) {
                for (int x = std::max(0, centre.x - radius);
                     x <= std::min(image.width - 1, centre.x + radius); ++x) {
                    const double px = x + 0.5;
                    const double py = y + 0.5;
                    bool inside = true;
                    for (int i = 0; i < kDiscVertices && inside; ++i) {
                        const auto& a = poly[static_cast<std::size_t>(i)];
                        const auto& b = poly[static_cast<std::size_t>((i + 1) % kDiscVertices)];
                        // The vertices wind so that the inside has a non-positive cross product on every
                        // edge.
                        inside =
                            (b.first - a.first) * (py - a.second) - (b.second - a.second) * (px - a.first) <=
                            0.0;
                    }
                    if (!inside) {
                        continue;
                    }
                    std::uint8_t* pixel =
                        &image.rgba[(static_cast<std::size_t>(y) * static_cast<std::size_t>(image.width) +
                                     static_cast<std::size_t>(x)) *
                                    4];
                    const std::array<std::uint8_t, 4> texel = {color.r, color.g, color.b, alpha};
                    if (alpha == 255) {
                        std::ranges::copy(texel, pixel);
                    } else {
                        blendTexel(pixel, texel.data());
                    }
                }
            }
        }

        // A line of `width` x `width` blocks from `from` to `to` (Bresenham), white.
        void drawLine(MapPreviewImage& image, Point from, Point to, int width) {
            const int dx = std::abs(to.x - from.x);
            const int dy = -std::abs(to.y - from.y);
            const int stepX = from.x < to.x ? 1 : -1;
            const int stepY = from.y < to.y ? 1 : -1;
            int error = dx + dy;
            Point at = from;
            while (true) {
                for (int y = at.y - width / 2; y < at.y - width / 2 + width; ++y) {
                    for (int x = at.x - width / 2; x < at.x - width / 2 + width; ++x) {
                        if (x >= 0 && y >= 0 && x < image.width && y < image.height) {
                            std::uint8_t* pixel = &image.rgba[(static_cast<std::size_t>(y) *
                                                                   static_cast<std::size_t>(image.width) +
                                                               static_cast<std::size_t>(x)) *
                                                              4];
                            std::fill_n(pixel, 4, std::uint8_t{255});
                        }
                    }
                }
                if (at.x == to.x && at.y == to.y) {
                    return;
                }
                const int doubled = 2 * error;
                if (doubled >= dy) {
                    error += dy;
                    at.x += stepX;
                }
                if (doubled <= dx) {
                    error += dx;
                    at.y += stepY;
                }
            }
        }

        // The digits of `number` centred on `centreX`, the text cell's top at `top`, each font texel drawn as
        // a factor x factor block.
        void drawNumber(MapPreviewImage& image, int number, int centreX, int top, const data::FntxFont& font,
                        data::FntxAtlasSet atlasSet, int factor) {
            struct Placed {
                const data::FntxGlyph* glyph;
                int x;
            };
            std::vector<Placed> glyphs;
            int advance = 0;
            for (const char digit : std::to_string(number)) {
                const data::FntxGlyph* glyph = font.findGlyph(static_cast<char32_t>(digit));
                if (glyph == nullptr && atlasSet == data::FntxAtlasSet::All) {
                    glyph = font.fallbackGlyph();
                }
                glyphs.push_back({glyph, advance});
                advance += std::max(0, (glyph != nullptr ? int{glyph->width} : 0) + font.charSpacing);
            }
            // The trailing charSpacing does not count, as in the UI's text layout.
            const int width = advance - font.charSpacing;
            const int origin = centreX - (width * factor) / 2;
            for (const Placed& placed : glyphs) {
                if (placed.glyph == nullptr) {
                    continue;
                }
                const data::FntxGlyph& glyph = *placed.glyph;
                if (glyph.atlasIndex >= font.atlases.size()) {
                    continue;
                }
                const std::vector<std::uint8_t>& atlas = font.atlases[glyph.atlasIndex];
                for (int gy = 0; gy < glyph.atlasHeight; ++gy) {
                    for (int gx = 0; gx < glyph.atlasWidth; ++gx) {
                        const std::size_t at =
                            (static_cast<std::size_t>(glyph.atlasY + gy) * font.atlasWidth +
                             static_cast<std::size_t>(glyph.atlasX + gx)) *
                            4;
                        if (at + 4 > atlas.size()) {
                            continue;
                        }
                        for (int dy = 0; dy < factor; ++dy) {
                            for (int dx = 0; dx < factor; ++dx) {
                                const int x = origin + (placed.x + gx) * factor + dx;
                                const int y = top + (glyph.yOffset + gy) * factor + dy;
                                if (x < 0 || y < 0 || x >= image.width || y >= image.height) {
                                    continue;
                                }
                                blendTexel(&image.rgba[(static_cast<std::size_t>(y) *
                                                            static_cast<std::size_t>(image.width) +
                                                        static_cast<std::size_t>(x)) *
                                                       4],
                                           &atlas[at]);
                            }
                        }
                    }
                }
            }
        }

    }

    MapPreviewImage fitMapPreview(const MapPreviewImage& image, int side) {
        MapPreviewImage result;
        if (side < 1 || image.width < 1 || image.height < 1 ||
            image.rgba.size() !=
                static_cast<std::size_t>(image.width) * static_cast<std::size_t>(image.height) * 4) {
            return result;
        }
        const PaintRect paint = paintRect(image.width, image.height, side);
        const int paintWidth = paint.width;
        const int paintHeight = paint.height;
        const int left = paint.left;
        const int top = paint.top;
        result.width = side;
        result.height = side;
        result.rgba.assign(static_cast<std::size_t>(side) * static_cast<std::size_t>(side) * 4, 0);
        for (int py = 0; py < paintHeight; ++py) {
            // The source pixel under the centre of the destination pixel.
            const auto sy =
                static_cast<std::size_t>((std::int64_t{2} * py + 1) * image.height / (2 * paintHeight));
            for (int px = 0; px < paintWidth; ++px) {
                const auto sx =
                    static_cast<std::size_t>((std::int64_t{2} * px + 1) * image.width / (2 * paintWidth));
                const std::size_t from = (sy * static_cast<std::size_t>(image.width) + sx) * 4;
                const std::size_t to = (static_cast<std::size_t>(top + py) * static_cast<std::size_t>(side) +
                                        static_cast<std::size_t>(left + px)) *
                                       4;
                std::copy_n(image.rgba.begin() + static_cast<std::ptrdiff_t>(from), 4,
                            result.rgba.begin() + static_cast<std::ptrdiff_t>(to));
            }
        }
        return result;
    }

    std::vector<MapPreviewLink> teamLinks(std::span<const MapPreviewMarker> markers) {
        struct Edge {
            std::int64_t distance;
            int from;
            int to;
        };
        std::vector<Edge> edges;
        for (const MapPreviewMarker& a : markers) {
            for (const MapPreviewMarker& b : markers) {
                if (a.team > 0 && a.team == b.team && a.location < b.location) {
                    const std::int64_t dx = std::int64_t{a.tile.x} - b.tile.x;
                    const std::int64_t dy = std::int64_t{a.tile.y} - b.tile.y;
                    edges.push_back({dx * dx + dy * dy, a.location, b.location});
                }
            }
        }
        // Kruskal over the edges in a total order, so the tree is the same whatever the markers' order.
        std::ranges::sort(edges, [](const Edge& l, const Edge& r) {
            return std::tie(l.distance, l.from, l.to) < std::tie(r.distance, r.from, r.to);
        });
        std::vector<int> root;
        const auto find = [&root](int location) {
            if (static_cast<std::size_t>(location) >= root.size()) {
                const std::size_t old = root.size();
                root.resize(static_cast<std::size_t>(location) + 1);
                for (std::size_t i = old; i < root.size(); ++i) {
                    root[i] = static_cast<int>(i);
                }
            }
            int at = location;
            while (root[static_cast<std::size_t>(at)] != at) {
                at = root[static_cast<std::size_t>(at)];
            }
            return at;
        };
        std::vector<MapPreviewLink> links;
        for (const Edge& edge : edges) {
            const int a = find(edge.from);
            const int b = find(edge.to);
            if (a != b) {
                root[static_cast<std::size_t>(b)] = a;
                links.push_back({edge.from, edge.to});
            }
        }
        std::ranges::sort(links, [](const MapPreviewLink& l, const MapPreviewLink& r) {
            return std::tie(l.from, l.to) < std::tie(r.from, r.to);
        });
        return links;
    }

    void drawMapPreviewMarkers(MapPreviewImage& fitted, const MapPreviewImage& source,
                               const data::FntxFont& font, data::FntxAtlasSet atlasSet, int factor) {
        if (fitted.width < 1 || fitted.height < 1 || fitted.width != fitted.height || source.width < 1 ||
            source.height < 1 || factor < 1 ||
            fitted.rgba.size() !=
                static_cast<std::size_t>(fitted.width) * static_cast<std::size_t>(fitted.height) * 4) {
            return;
        }
        const int radius = kMapPreviewMarkerRadius * factor;
        std::vector<Point> centres;
        for (const MapPreviewMarker& marker : source.markers) {
            centres.push_back(markerCentre(marker, source.width, source.height, fitted.width, radius));
        }
        for (const MapPreviewLink& link : teamLinks(source.markers)) {
            const auto centreOf = [&](int location) {
                const auto at = std::ranges::find(source.markers, location, &MapPreviewMarker::location);
                return centres[static_cast<std::size_t>(at - source.markers.begin())];
            };
            drawLine(fitted, centreOf(link.from), centreOf(link.to), factor);
        }
        for (std::size_t i = 0; i < centres.size(); ++i) {
            fillDisc(fitted, centres[i], radius, source.markers[i].color, source.markers[i].alpha);
        }
        for (std::size_t i = 0; i < centres.size(); ++i) {
            // Remake writes the label at the centre's y - 6 in logical pixels.
            drawNumber(fitted, source.markers[i].location + 1, centres[i].x, centres[i].y - 6 * factor, font,
                       atlasSet, factor);
        }
    }

    std::optional<int> markerAt(const MapPreviewImage& image, int side, int radius, int x, int y) {
        if (side < 1 || image.width < 1 || image.height < 1 || radius < 1) {
            return std::nullopt;
        }
        for (const MapPreviewMarker& marker : image.markers) {
            const Point centre = markerCentre(marker, image.width, image.height, side, radius);
            const std::int64_t dx = std::int64_t{centre.x} - x;
            const std::int64_t dy = std::int64_t{centre.y} - y;
            if (dx * dx + dy * dy < std::int64_t{radius} * radius) {
                return marker.location;
            }
        }
        return std::nullopt;
    }

}
