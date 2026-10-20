#pragma once

#include <kr/data/color.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/kam_tiles.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/map_file.hpp>
#include <kr/data/map_object_rules.hpp>
#include <kr/data/mission_script.hpp>
#include <kr/data/palette.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/terrain_transitions.hpp>
#include <kr/render/terrain_appearance.hpp>
#include <kr/sim/house.hpp>
#include <kr/sim/terrain.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace kr::game {

    // KaM Remake MAX_HANDS: player numbers a mission may use (SET_CURR_PLAYER 0..26).
    inline constexpr std::size_t kMaxPlayers = sim::kMaxPlayers;

    // A finished house a mission placed, for sim::World::insertBuiltHouse (ADR-0007 point 3).
    struct MissionHouse {
        std::uint8_t type = 0;  // data::HouseTypeDefinition::id
        std::uint8_t owner = 0; // player
        std::int32_t x = 0;     // house position in 0-based tiles (sim::House)
        std::int32_t y = 0;

        friend bool operator==(const MissionHouse&, const MissionHouse&) = default;
    };

    // A KaM / KaM Remake map turned into game state (ADR-0006, point 9): the simulation terrain plus the look
    // saved in the file, which belongs to the presentation side and goes to render. With a mission, also its
    // houses (their tiles are not locked yet: World::insertBuiltHouse does that) and the player colours;
    // without one, no houses and all colours black (the caller has the defaults).
    struct OriginalMap {
        sim::Terrain terrain;
        render::SavedTerrainLook look;
        std::vector<MissionHouse> houses;                 // in mission order
        std::array<data::Rgb8, kMaxPlayers> playerColors; // flag colour of each player
    };

    // What a mission script laid on the map, for diagnostics.
    struct MissionTerrainStats {
        std::size_t roads = 0;          // SET_STREET / SET_STOCK road tiles inside the map, repeats included
        std::size_t fields = 0;         // SET_FIELD* / SET_WINEFIELD* commands on tiles of the map
        std::size_t houses = 0;         // SET_HOUSE / SET_STOCK houses placed
        std::size_t housesRejected = 0; // SET_HOUSE commands KaM Remake refuses (also in `warnings`)
        std::vector<std::string> warnings; // KaM Remake's minor mission errors; the mission still loads
    };

    struct OriginalMapResult {
        std::optional<OriginalMap> map;
        std::string error; // empty on success
        MissionTerrainStats mission;

        [[nodiscard]] bool ok() const noexcept { return map.has_value(); }
    };

    // KaM Remake height (editor range 0..150, raw byte unbounded) to ours: round(h * 17 / 10), half up,
    // clamped to sim::Terrain::kMaxHeight (ADR-0004, point 10).
    [[nodiscard]] std::uint8_t scaleMapHeight(std::uint8_t remakeHeight) noexcept;

    // The file's X x Y vertices become (X - 1) x (Y - 1) tiles. Vertex kinds come from the ADDN chunk; a map
    // without it is an error until the tile -> kind generation exists. The saved look's kind snapshot is the
    // vertex kinds the terrain starts with, so a tile keeps its file look until one of its corners changes.
    // Tile (x, y) gets the map object and the overlay (neutral roads, dig stages) of record (x, y); ids above
    // 255 (undefined in KaM Remake) become none.
    [[nodiscard]] OriginalMapResult loadOriginalMap(const data::MapFile& map,
                                                    const data::TerrainTransitions& transitions);

    // Game rules a mission needs to change the terrain, all read from data files.
    struct MissionTerrainRules {
        const data::MapObjectRuleTable& objects;     // map_objects.json: KillByRoad, field stages
        const data::TerrainKindTable& kinds;         // terrain_kinds.json: factorable kinds, base tiles
        std::span<const data::TileDefinition> tiles; // KaM Remake tiles.json: corner kinds, corn / wine tiles
        std::span<const data::MapElement> elements;  // KaM Remake mapelem.dat: WineOrCorn objects
        const data::HouseTypeTable& houses;          // houses.json: plans, mines
        std::span<const data::Rgb8> playerColors;    // player_colors.json: colours before the mission's
        const data::Palette* palette;                // pal0.bbm for SET_MAP_COLOR; null = not available
    };

    // The same, then what `mission` (the map's .dat) lays on the terrain at mission start, as KaM Remake does
    // (tile-overlays.md, house-placement.md): fields (SET_FIELD, SET_WINEFIELD and their _STAGED forms)
    // replace the saved look's base tile and set the crop object; houses (SET_HOUSE if KaM Remake accepts
    // the place, SET_STOCK always) get a road at the entrance, clear the objects under them and flatten
    // their plan; roads (SET_STREET, three tiles below SET_STOCK) become Road overlays, remove WineOrCorn
    // objects and the objects marked KillByRoad, and flatten the terrain under them without moving vertices
    // of houses. SET_MAP_COLOR / SET_RGB_COLOR set the current player's colour. Other commands are ignored,
    // and so are coordinates outside the map. Tiles the tile definitions do not cover count as neither field
    // nor any terrain kind. Every other tile gets the passability base override of its final base tile
    // (sim::Terrain::tileBaseAt); the overload without a mission has no tile definitions and sets none.
    [[nodiscard]] OriginalMapResult loadOriginalMap(const data::MapFile& map,
                                                    const data::TerrainTransitions& transitions,
                                                    const data::MissionScript& mission,
                                                    const MissionTerrainRules& rules);

    // The map file at `mapPath` with its mission, as the game starts it (--map): the mission script is the
    // .dat of the same name next to the map, laid on with `rules`. Without that file, with one that cannot be
    // read or without rules (null) the map loads without its mission and `missionNote` says why; otherwise
    // the note is empty. A map file that cannot be read or converted is an error.
    [[nodiscard]] OriginalMapResult loadMapFile(const std::filesystem::path& mapPath,
                                                const data::TerrainTransitions& transitions,
                                                const MissionTerrainRules* rules, std::string& missionNote);

}
