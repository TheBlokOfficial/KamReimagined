#pragma once

#include <kr/data/map_file.hpp>
#include <kr/data/map_object_rules.hpp>
#include <kr/data/mission_script.hpp>
#include <kr/data/terrain_transitions.hpp>
#include <kr/render/terrain_appearance.hpp>
#include <kr/sim/terrain.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace kr::game {

    // A KaM / KaM Remake map turned into game state (ADR-0006, point 9): the simulation terrain plus the look
    // saved in the file, which belongs to the presentation side and goes to render.
    struct OriginalMap {
        sim::Terrain terrain;
        render::SavedTerrainLook look;
    };

    // What a mission script laid on the map, for diagnostics.
    struct MissionTerrainStats {
        std::size_t roads = 0;  // SET_STREET / SET_STOCK road tiles inside the map, repeats included
        std::size_t fields = 0; // SET_FIELD* / SET_WINEFIELD* commands on tiles of the map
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

    // The same, then what `mission` (the map's .dat) lays on the terrain at mission start, as KaM Remake does
    // (tile-overlays.md): fields (SET_FIELD, SET_WINEFIELD and their _STAGED forms) replace the saved look's
    // base tile and set the crop object; roads (SET_STREET, three tiles below SET_STOCK) become Road
    // overlays, remove field objects and the objects `objectRules` marks KillByRoad, and flatten the terrain
    // under them. Other commands are ignored, and so are coordinates outside the map.
    [[nodiscard]] OriginalMapResult loadOriginalMap(const data::MapFile& map,
                                                    const data::TerrainTransitions& transitions,
                                                    const data::MissionScript& mission,
                                                    const data::MapObjectRuleTable& objectRules);

}
