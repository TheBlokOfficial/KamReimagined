#include <kr/menu/map_editor_list.hpp>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace kr::menu;
using kr::content::MapEntry;

namespace {

    MapEntry map(const std::string& name, int side, int humans, bool fight = false) {
        MapEntry entry;
        entry.name = name;
        entry.sizeX = side;
        entry.sizeY = side;
        entry.fightMode = fight;
        entry.locations.locations.resize(static_cast<std::size_t>(humans) + 1);
        for (int i = 0; i < humans; ++i) {
            entry.locations.locations[static_cast<std::size_t>(i)].canBeHuman = true;
        }
        entry.locCount = humans + 1;
        return entry;
    }

}

TEST_CASE("map editor filters combine, and each one hides on its own", "[menu][editor]") {
    MapEntry entry = map("Fight", 96, 4, true);
    entry.texts.special = true;

    MapEditorFilter filter;
    filter.mode = 1;
    filter.tag = 0;
    filter.players = 4;
    filter.sizes = {false, false, true, false, false, false}; // 96 x 96 is M
    CHECK(passesEditorFilter(entry, filter));

    MapEditorFilter other = filter;
    other.mode = 0;
    CHECK_FALSE(passesEditorFilter(entry, other));
    other = filter;
    other.tag = 1;
    CHECK_FALSE(passesEditorFilter(entry, other));
    other = filter;
    other.players = 3; // the count is exact, not a minimum
    CHECK_FALSE(passesEditorFilter(entry, other));
    other.players = 5;
    CHECK_FALSE(passesEditorFilter(entry, other));
    other = filter;
    other.sizes[2] = false;
    CHECK_FALSE(passesEditorFilter(entry, other));
}

TEST_CASE("a map beyond the size classes survives the size filter", "[menu][editor]") {
    MapEditorFilter filter;
    filter.sizes = {};
    CHECK(passesEditorFilter(map("Huge", 400, 2), filter));
    CHECK_FALSE(passesEditorFilter(map("Small", 48, 2), filter));
}

TEST_CASE("map editor order: natural names, favourites on top, stable and reversible", "[menu][editor]") {
    const std::vector<MapEntry> maps{map("Map 10", 128, 2), map("Map 2", 64, 2), map("alpha", 128, 6),
                                     map("Zeta", 64, 4, true)};
    std::vector<bool> favourite(maps.size(), false);
    std::vector<int> order{0, 1, 2, 3};

    sortEditorMaps(order, maps, favourite, -1, false);
    CHECK(order == std::vector<int>{2, 1, 0, 3}); // alpha, Map 2, Map 10, Zeta

    sortEditorMaps(order, maps, favourite, kEditorColumnSize, false);
    CHECK(order == std::vector<int>{1, 3, 2, 0}); // equal areas keep the name order
    sortEditorMaps(order, maps, favourite, kEditorColumnSize, true);
    CHECK(order == std::vector<int>{2, 0, 1, 3});

    favourite[3] = true;
    sortEditorMaps(order, maps, favourite, kEditorColumnTitle, false);
    CHECK(order == std::vector<int>{3, 2, 1, 0});
    sortEditorMaps(order, maps, favourite, kEditorColumnTitle, true);
    CHECK(order == std::vector<int>{3, 0, 1, 2});
    sortEditorMaps(order, maps, favourite, kEditorColumnFavourite, true);
    CHECK(order == std::vector<int>{0, 1, 2, 3});

    favourite[3] = false;
    sortEditorMaps(order, maps, favourite, kEditorColumnType, true);
    CHECK(order.front() == 3); // reversed: fighting maps first
    sortEditorMaps(order, maps, favourite, kEditorColumnHumans, false);
    CHECK(order == std::vector<int>{0, 1, 3, 2});
}

TEST_CASE("a new map's side: typed range, clamp and the radio that offers it", "[menu][editor]") {
    CHECK(typedMapSide("") == 0);
    CHECK(typedMapSide("7") == 7);
    CHECK(typedMapSide("999") == kMaxMapSide);

    CHECK(clampMapSide(0) == 32);
    CHECK(clampMapSide(100) == 100);
    CHECK(clampMapSide(1000) == 256);

    CHECK(mapSideRadio(32) == 0);
    CHECK(mapSideRadio(128) == 3);
    CHECK(mapSideRadio(256) == 7);
    CHECK(mapSideRadio(100) == -1);
    CHECK(mapSideRadio(0) == -1);
}
