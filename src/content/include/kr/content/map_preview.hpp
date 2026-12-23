#pragma once

#include <kr/content/original_map.hpp>
#include <kr/data/color.hpp>
#include <kr/data/fntx_file.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/kam_tiles.hpp>
#include <kr/data/map_file.hpp>
#include <kr/data/map_object_rules.hpp>
#include <kr/data/mission_script.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/data/ware_types.hpp>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace kr::content {

    struct SimData;
    struct ImportData;
    struct MapDocument;

    // The menu's minimap of a map, drawn the way KaM Remake's map preview does: base tile colour lit by the
    // height slope, tiles a location owns in its flag colour, only the tiles revealed for the chosen
    // location, all toned sepia. Not simulation state; the output is a pure function of the inputs.

    // What the preview needs to know about the game, plain data so the menu needs no sim.
    struct MapPreviewRules {
        struct House {
            data::HousePlan plan{}; // KaM Remake's PlanYX; non-empty tiles become the location's
            std::int16_t sight = 0; // reveal radius in tiles
        };
        struct Unit {
            bool animal = false;    // animals of SET_UNIT neither own nor reveal
            std::int16_t sight = 0; // reveal radius in tiles
        };
        std::vector<std::optional<House>> houses; // by SET_HOUSE script id; nullopt: no such house
        std::vector<std::optional<Unit>> units;   // by SET_UNIT script id; nullopt: no such unit
        std::vector<std::optional<Unit>> groups;  // by SET_GROUP script id; nullopt: no such unit
        std::vector<data::Rgb8> tileColors;       // main colour by base tile id; black past the end

        // For maps of the project's own format, which name houses and units by type, not by script id. The
        // tables their files are read and checked against (KrMapRules) come first. Left empty, such a map
        // cannot be read.
        std::vector<data::TileDefinition> tiles;
        data::HouseTypeTable houseTable;
        data::UnitTypeTable unitTable;
        data::WareTable wares;
        data::FieldStages fieldStages;
        std::vector<std::int32_t> houseMaxHealth; // by house type id: a map's house damage stays below it
        std::vector<data::Rgb8> playerColors;
        std::vector<data::TerrainBaseTile> kindTiles; // by terrain kind: draws a tile without a saved look
        std::vector<House> housesByType;              // by house type id
        std::vector<Unit> unitsByType;                // by unit type id
        std::vector<std::int16_t> groupSightByType;   // by unit type id: what a group of it reveals
    };

    // The rules from the loaded game data; `tileColors` is the tileset's mean colour per tile id.
    [[nodiscard]] MapPreviewRules makeMapPreviewRules(const SimData& data, const ImportData& importData,
                                                      std::vector<data::Rgb8> tileColors);

    // A map of either format as read for its preview.
    struct MapPreviewSource {
        data::MapFile map;                          // vertex heights as in a .map, and base tile ids
        std::vector<data::MissionCommand> commands; // of a .dat; empty for the project's own format
        std::shared_ptr<const MapDocument> own;     // the content of a map of the project's own format
    };

    // Reads the map of `mapPath`: a .krmap with its layer file, else a .map with the .dat next to it. The
    // files are not trusted: empty when one is missing or refused by its reader.
    [[nodiscard]] std::optional<MapPreviewSource> readMapPreview(const std::filesystem::path& mapPath,
                                                                 const MapPreviewRules& rules);

    // The tile that stands for `player` on a map that sets them no start, where their number is marked on a
    // preview or minimap: their storehouse, else their first house, else their first unit or group, each in
    // the map's order; nullopt when they own nothing. `houses` is the table the map's house types index.
    [[nodiscard]] std::optional<sim::TilePos>
    playerStandIn(const OriginalMap& map, const data::HouseTypeTable& houses, std::uint8_t player);

    struct MapPreviewTile {
        int x = 0; // 0-based tile coordinates as in the .dat
        int y = 0;

        friend bool operator==(const MapPreviewTile&, const MapPreviewTile&) = default;
    };

    // A location's marker on the preview: a disc in the flag colour with the location's number over it.
    struct MapPreviewMarker {
        MapPreviewTile tile;      // where the location starts
        data::Rgb8 color;         // the disc
        int location = 0;         // 0-based; the label is location + 1
        std::uint8_t alpha = 255; // opacity of the disc; the number stays opaque
        int team = 0;             // 0 none; markers of one team above 0 are joined by teamLinks
    };

    // A line between the markers of locations `from` < `to` (the 0-based `location` fields).
    struct MapPreviewLink {
        int from = 0;
        int to = 0;

        friend bool operator==(const MapPreviewLink&, const MapPreviewLink&) = default;
    };

    // The lines that join the markers of each team (team above 0): a minimum spanning tree per team over the
    // Euclidean distance between the markers' start tiles, so n markers give n - 1 lines that never cross
    // within a team. Equal distances are broken by the smaller locations first, so the result depends only on
    // the markers, not on their order. Sorted by (from, to). Deterministic; locations are assumed unique.
    [[nodiscard]] std::vector<MapPreviewLink> teamLinks(std::span<const MapPreviewMarker> markers);

    // An RGBA8 image, rows from the top, 4 bytes per pixel in R, G, B, A order.
    struct MapPreviewImage {
        int width = 0;
        int height = 0;
        std::vector<std::uint8_t> rgba; // width * height * 4
        // The location markers to draw over the image once it is fitted (drawMapPreviewMarkers) and to hit
        // test clicks against (markerAt); renderMapPreview leaves it empty and the caller fills it.
        std::vector<MapPreviewMarker> markers;
    };

    struct MapPreview {
        // One pixel per map tile: (verticesX - 1) x (verticesY - 1), every pixel opaque. Unrevealed tiles are
        // black.
        MapPreviewImage image;
        // CENTER_SCREEN of each location, indexed like the `handColors` given, or without one the tile that
        // stands for its player (as playerStandIn); nullopt for a location with neither.
        std::vector<std::optional<MapPreviewTile>> starts;
    };

    // Draws `map` with the `commands` of its .dat, revealed for location `revealFor`, or for every
    // location when it is empty (the lobby preview). With `wholeMap` every tile shows, fog-free, whatever the
    // locations see (a view of the map itself, not of a player in it). `handColors[i]` is the
    // flag colour of location i (the caller resolves SET_MAP_COLOR / SET_RGB_COLOR and the player's choice);
    // tiles owned by a location without an entry show their terrain. Commands keep KaM Remake's preview
    // reading, quirks included: missing or non-numeric parameters count as -1, so a SET_STOCK without a
    // third parameter changes nothing. A map without tiles gives an empty image.
    [[nodiscard]] MapPreview renderMapPreview(const data::MapFile& map,
                                              std::span<const data::MissionCommand> commands,
                                              const MapPreviewRules& rules, std::optional<int> revealFor,
                                              std::span<const data::Rgb8> handColors, bool wholeMap = false);

    // The same for a map readMapPreview() gave. A map of the project's own format does not say whose a field
    // is, so its fields show as terrain; its roads take their owner's colour.
    [[nodiscard]] MapPreview renderMapPreview(const MapPreviewSource& source, const MapPreviewRules& rules,
                                              std::optional<int> revealFor,
                                              std::span<const data::Rgb8> handColors, bool wholeMap = false);

    // `image` scaled into a `side` x `side` square as KaM Remake's minimap view does: the longer side fills
    // it, the shorter is centred, each pixel samples the nearest source pixel; the margins are transparent
    // (alpha 0). An empty image or a side below 1 gives an empty image.
    [[nodiscard]] MapPreviewImage fitMapPreview(const MapPreviewImage& image, int side);

    // Marker radius in logical pixels, KaM Remake's fLocRad; a view scaled by an integer factor uses the
    // radius times the factor.
    inline constexpr int kMapPreviewMarkerRadius = 8;

    // Draws `source.markers` over `fitted` (what fitMapPreview(source, fitted.width) gave): the teamLinks as
    // white lines `factor` pixels wide, then all the discs, then all the numbers so a close disc never covers
    // a number (Remake's order, with its all-pairs lines replaced by the tree). `font` is
    // the Outline font, drawn as it is (texel colour) and replicated `factor` times per texel; `factor` >= 1
    // is the raster factor the preview is shown at (radius and offsets scale with it). A marker's centre is
    // kept a radius inside the picture. A no-op for an empty `fitted`.
    void drawMapPreviewMarkers(MapPreviewImage& fitted, const MapPreviewImage& source,
                               const data::FntxFont& font, data::FntxAtlasSet atlasSet, int factor);

    // The location of the first marker of `image` whose disc holds the pixel (`x`, `y`) of the preview shown
    // at `side` pixels with the given marker `radius` (same units as `side`), counted from the preview's top
    // left; nullopt when none. The test is Remake's: the distance to the centre is below the radius.
    [[nodiscard]] std::optional<int> markerAt(const MapPreviewImage& image, int side, int radius, int x,
                                              int y);

}
