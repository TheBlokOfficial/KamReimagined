#pragma once

#include <kr/data/json.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace kr::data {

    // Terrain kinds (KaM Remake TKMTerrainKind) with their base tile and layer order (BASE_TERRAIN and
    // TER_KIND_ORDER in KM_ResTilesetTypes.pas). Kinds are raw numbers here because data sits below sim; the
    // numbering is the one of sim::TerrainKind. Names are the Remake's (`tkGrass`), so tiles.json and our
    // other data files can refer to kinds by name.
    //
    // File format (assets_src/terrain/terrain_kinds.json), one kind per line:
    //   {"kinds": [{"number": 0, "name": "tkCustom", "baseTile": 0, "order": 0, "factorable": false,
    //               "walkable": true, "soil": true, "roadable": true}, ...]}
    // Every kind from 0 to the largest number must appear exactly once, so the table can be indexed by kind
    // without gaps; names must be unique.
    struct TerrainBaseTile {
        std::uint16_t tileId = 0; // 0-based tile id (Tileset.rxx sprite index - 1)
        std::int16_t order = 0;   // lower = closer to the base layer; ties of corner counts are broken by it
    };

    struct TerrainKindInfo {
        std::string name; // e.g. "tkGrass"
        TerrainBaseTile base;
        // Optional key, default true. False for kinds whose vertices never pull the average when the terrain
        // under a road is flattened (KaM Remake VerticeIsFactorable: mines, lava, abyss, custom).
        bool factorable = true;
        // Optional keys, default false: the passability flags of the kind's base tile (KaM Remake tiles.json
        // Walkable, Water, Sand, Soil), read per corner by sim's passability (unit-placement.md O1).
        bool walkable = false;
        bool water = false;
        bool sand = false;
        bool soil = false;
        // Optional key, default false. One corner of this kind leaves a layered tile without any passability
        // (KaM Remake TileHasParameter: lava, abyss).
        bool impassableCorner = false;
        // Optional keys, default false. Roads and houses may be built on the kind's base tile (KaM Remake
        // tiles.json Roadable); one noRoadCorner corner keeps a layered tile from being roadable whatever
        // its other corners (KaM Remake's strict Roadable: grassy water, swamp, ice, water, fast water).
        bool roadable = false;
        bool noRoadCorner = false;
    };

    struct TerrainKindTable {
        std::vector<TerrainKindInfo> kinds; // indexed by kind number

        [[nodiscard]] std::optional<std::uint8_t> findByName(std::string_view name) const noexcept;

        // Base tile of every kind, indexed by kind number.
        [[nodiscard]] std::vector<TerrainBaseTile> baseTiles() const;
    };

    struct TerrainKindsResult {
        TerrainKindTable table; // meaningful only when ok()
        JsonError error;

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    [[nodiscard]] TerrainKindsResult parseTerrainKinds(std::string_view json);

    // Reads `path` from disk and parses it; the error's `file` is set to the path.
    [[nodiscard]] TerrainKindsResult readTerrainKinds(const std::filesystem::path& path);

}
