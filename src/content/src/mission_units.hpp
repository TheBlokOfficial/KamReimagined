#pragma once

#include <kr/content/original_map.hpp>
#include <kr/data/kam_tiles.hpp>
#include <kr/data/mission_script.hpp>
#include <kr/data/tile_look.hpp>
#include <kr/sim/direction.hpp>
#include <kr/sim/passability.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/walk_connect.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace kr::content::detail {

    // Terrain's tile base byte for a tile showing `look`: the flags of its base tile, layered when a
    // transition layer lies over it; kTileBaseNone when `tiles` does not define the base tile.
    [[nodiscard]] std::uint8_t tileBaseOf(const data::TileLook& look,
                                          std::span<const data::TileDefinition> tiles) noexcept;

    // "<command> <params> (player <n>): <problem>", the form of every mission warning.
    [[nodiscard]] std::string missionWarning(const data::MissionCommand& command,
                                             std::optional<std::int32_t> hand, std::string_view problem);

    // The terrain as the mission pass has changed it so far; MissionUnits reads it lazily.
    struct MissionTerrainState {
        const sim::Terrain& terrain;                 // objects, overlays and kinds; its heights are stale
        std::span<const std::uint8_t> remakeHeights; // per vertex, KaM Remake units, flattened by houses
        std::span<const std::uint8_t> houseTiles;    // per tile: 1 under a house
        std::span<const data::TileLook> looks;       // per tile: fields replace the base tile
        std::span<const data::TileDefinition> tiles; // tiles.json
        std::function<bool(sim::TilePos)> cropField; // KaM Remake TileIsCornField || TileIsWineField
    };

    // The unit commands of a mission (ADR-0008 point 4, unit-placement.md §1-§5), run by the terrain pass in
    // file order. Units claim their tiles in a working occupancy grid at once, so a later SET_HOUSE on them
    // fails; passability and WalkConnect come from a working copy of the terrain in KaM Remake heights,
    // brought up to date with the house and field changes before the next unit command.
    //
    // KaM Remake lays the script's roads (SET_STREET, SET_STOCK's row) only after the last command, so units
    // never see them: their objects are still there and their tiles not yet flattened. tpWalk does not ask
    // for roads, so this is the Remake's own order; only crabs (no road-like overlays) and the slopes next
    // to a flattened road could judge a tile differently once the roads are in.
    class MissionUnits {
    public:
        MissionUnits(const MissionTerrainRules& rules, MissionTerrainState state, MissionTerrainStats& stats);

        // SET_CURR_PLAYER: KaM Remake forgets the last unit and the last group.
        void playerChanged() noexcept;

        // Tiles whose object, overlay, base tile, house lock or corner height changed.
        void terrainChanged(sim::TileRect rect) noexcept;

        [[nodiscard]] bool hasUnit(sim::TilePos tile) const noexcept;

        // `number` is the command's index in the script: the file order and the condition stream's subject.
        // `hand` is the current player, if any; animals need none.
        void addUnit(const data::MissionCommand& command, std::uint32_t number,
                     std::optional<std::int32_t> hand);
        // `storeEntrance`: entrance of the player's first storehouse; without one nothing happens.
        void addUnitByStock(const data::MissionCommand& command, std::uint32_t number, std::int32_t hand,
                            std::optional<sim::TilePos> storeEntrance);
        void addGroup(const data::MissionCommand& command, std::uint32_t number, std::int32_t hand);
        void setUnitFood(const data::MissionCommand& command, std::int32_t hand);
        void setGroupFood(const data::MissionCommand& command, std::int32_t hand);
        void sendGroup(const data::MissionCommand& command, std::int32_t hand);

        // Once, after the last command: moves every unit on a tile that `houseTiles` marks to the nearest
        // free tile it can stand on, and leaves out one that has none. A storehouse of SET_STOCK may be
        // laid over units placed before it, which no map may hold.
        void leaveHouses();

        [[nodiscard]] std::vector<MissionUnit> takeUnits() { return std::move(m_units); }
        [[nodiscard]] std::vector<MissionGroup> takeGroups() { return std::move(m_groups); }
        [[nodiscard]] std::vector<MissionGroupOrder> takeGroupOrders() { return std::move(m_groupOrders); }

    private:
        [[nodiscard]] std::size_t tileIndex(sim::TilePos tile) const noexcept;
        void refreshPassability();
        void copyToScratch(sim::TileRect rect);
        [[nodiscard]] sim::AreaId walkAreaOf(sim::TilePos tile) const noexcept;
        [[nodiscard]] std::optional<sim::TilePos> findTile(sim::TilePos desired, std::size_t type,
                                                           sim::AreaId area) const;
        // A single unit near `desired` (KaM Remake AddUnit with autoplace); its index in m_units, or none
        // after a warning.
        std::optional<std::size_t> placeUnit(const data::MissionCommand& command,
                                             std::optional<std::int32_t> hand, const MissionUnit& unit);
        void placeGroup(const data::MissionCommand& command, std::int32_t hand, MissionGroup group,
                        std::size_t type, sim::TilePos origin, std::int32_t count, std::int32_t unitsPerRow);
        void warn(const data::MissionCommand& command, std::optional<std::int32_t> hand,
                  std::string_view problem);

        const MissionTerrainRules& m_rules;
        MissionTerrainState m_state;
        MissionTerrainStats& m_stats;
        sim::PassabilityRules m_passabilityRules;
        std::optional<sim::Terrain> m_scratch; // built on the first unit command
        sim::PassabilityCache m_passability;   // of m_scratch, KaM Remake heights
        std::optional<sim::TileRect> m_dirty;  // changed since m_passability was last brought up to date
        std::vector<std::uint8_t> m_occupied;  // per tile: 1 under a unit
        std::vector<MissionUnit> m_units;
        std::vector<MissionGroup> m_groups;
        std::vector<MissionGroupOrder> m_groupOrders;
        std::optional<std::size_t> m_lastUnit;  // KaM Remake fLastUnit, index into m_units
        std::optional<std::size_t> m_lastGroup; // KaM Remake fLastTroop, index into m_groups
    };

}
