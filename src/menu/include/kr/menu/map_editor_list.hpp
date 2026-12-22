#pragma once

#include <kr/content/map_catalog.hpp>

#include <array>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace kr::menu {

    // What the map editor page's filter panel asks for.
    struct MapEditorFilter {
        int kind = 0;               // the listed folder: 0 single, 1 multiplayer, 2 downloaded
        int mode = -1;              // -1 any, 0 building, 1 fighting
        int tag = -1;               // -1 any, 0 special, 1 co-operative
        std::optional<int> players; // the exact number of human locations
        std::array<bool, 6> sizes{true, true, true, true, true, true}; // XS..XXL

        bool operator==(const MapEditorFilter&) const = default;
    };

    // The columns of the map editor's list, left to right.
    inline constexpr int kEditorColumnFavourite = 0;
    inline constexpr int kEditorColumnType = 1;
    inline constexpr int kEditorColumnTitle = 2;
    inline constexpr int kEditorColumnHumans = 3;
    inline constexpr int kEditorColumnLocations = 4;
    inline constexpr int kEditorColumnSize = 5;

    // The locations a person can take, all of them, also beyond the players a match holds.
    [[nodiscard]] int editorHumanLocations(const content::MapEntry& map);

    // Whether `map` passes every filter at once. `kind` is not looked at: it picks the list the map is from.
    // A map too large to have a size class passes the size filter.
    [[nodiscard]] bool passesEditorFilter(const content::MapEntry& map, const MapEditorFilter& filter);

    // Re-sorts `order`, indices into `maps`, by a column: -1 or the title by natural name order, the type
    // with building maps first, the size by area. `reversed` turns the direction round. Favourites
    // (`favourite`, by map index) stay on top whatever the direction, except when sorting by the favourite
    // column itself. The sort is stable, so maps with equal keys keep the order they had.
    void sortEditorMaps(std::vector<int>& order, std::span<const content::MapEntry> maps,
                        const std::vector<bool>& favourite, int column, bool reversed);

    // The sides of a new map, in tiles. The radios offer the multiples of kMapSideStep from the first up to
    // kMaxMapSide.
    inline constexpr int kMapSideStep = 32;
    inline constexpr int kMinMapSide = 32;
    inline constexpr int kMaxMapSide = 256;

    // The number a size field holds while the player types: 0..kMaxMapSide, 0 when `text` is empty. `text`
    // holds digits only.
    [[nodiscard]] int typedMapSide(std::string_view text);
    // The side a new map gets: `side` within kMinMapSide..kMaxMapSide.
    [[nodiscard]] int clampMapSide(int side);
    // The radio item that offers `side`, -1 when none does.
    [[nodiscard]] int mapSideRadio(int side);

}
