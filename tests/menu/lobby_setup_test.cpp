#include <kr/menu/lobby_setup.hpp>

#include <catch2/catch_test_macros.hpp>

#include <vector>

using namespace kr::menu;
using kr::content::MapEntry;

namespace {

    MapEntry map(const char* name, bool fight, bool coop, bool special) {
        MapEntry entry;
        entry.name = name;
        entry.fightMode = fight;
        entry.texts.coop = coop;
        entry.texts.special = special;
        return entry;
    }

}

TEST_CASE("The map type filter lists every map under exactly one type", "[menu][lobby]") {
    const MapEntry build = map("a", false, false, false);
    const MapEntry fight = map("b", true, false, false);
    const MapEntry coop = map("c", true, true, false);
    const MapEntry special = map("d", false, false, true);
    const auto types = [](const MapEntry& entry) {
        return std::vector<bool>{mapMatchesType(entry, 0), mapMatchesType(entry, 1),
                                 mapMatchesType(entry, 2), mapMatchesType(entry, 3),
                                 mapMatchesType(entry, 4), mapMatchesType(entry, 5)};
    };
    CHECK(types(build) == std::vector<bool>{true, false, false, false, false, false});
    CHECK(types(fight) == std::vector<bool>{false, true, false, false, false, false});
    CHECK(types(coop) == std::vector<bool>{false, false, true, false, false, false});
    CHECK(types(special) == std::vector<bool>{false, false, false, true, false, false});
}

TEST_CASE("The human count of a map is capped at twelve", "[menu][lobby]") {
    MapEntry entry;
    entry.locations.locations.resize(14);
    for (auto& location : entry.locations.locations) {
        location.canBeHuman = true;
    }
    CHECK(humanLocationCount(entry) == kLobbyMaxHumans);
    entry.locations.locations[0].canBeHuman = false;
    entry.locations.locations[1].canBeHuman = false;
    entry.locations.locations[2].canBeHuman = false;
    CHECK(humanLocationCount(entry) == 11);
}

TEST_CASE("Map names sort in natural order", "[menu][lobby]") {
    CHECK(naturalLess("Map 2", "Map 10"));
    CHECK_FALSE(naturalLess("Map 10", "Map 2"));
    CHECK(naturalLess("alpha", "Beta"));
    CHECK(naturalLess("Map 02", "Map 2")); // equal numbers: the exact text decides
    CHECK_FALSE(naturalLess("Map 2", "Map 02"));
    CHECK_FALSE(naturalLess("Map", "Map"));
    CHECK(naturalLess("Map", "Map 1"));

    std::vector<MapEntry> maps = {map("Map 10", false, false, false), map("map 2", false, false, false),
                                  map("Across", false, false, false)};
    const std::vector<int> order = lobbyMapOrder(maps, 0, static_cast<int>(LobbySortColumn::Name), false);
    CHECK(order == std::vector<int>{2, 1, 0});
    const std::vector<int> reversed = lobbyMapOrder(maps, 0, static_cast<int>(LobbySortColumn::Name), true);
    CHECK(reversed == std::vector<int>{0, 1, 2});
}

TEST_CASE("The room's map name selects the radio item and catalogue index that show it", "[menu][lobby]") {
    const std::vector<MapEntry> maps = {map("Build", false, false, false), map("Fight", true, false, false),
                                        map("Coop", true, true, false)};
    const auto build = static_cast<int>(LobbyMapType::Building);
    const auto fight = static_cast<int>(LobbyMapType::Fighting);
    const auto coop = static_cast<int>(LobbyMapType::Coop);

    CHECK(lobbyMapChoice(maps, "Fight", build).mapIndex == 1);
    CHECK(lobbyMapChoice(maps, "Fight", build).mapType == fight);
    CHECK(lobbyMapChoice(maps, "Coop", fight).mapType == coop);
    CHECK(lobbyMapChoice(maps, "Build", build).mapType == build);
    // A name the catalogue lacks, or none, shows no map and leaves the radio where it is.
    CHECK(lobbyMapChoice(maps, "Missing", fight).mapIndex == -1);
    CHECK(lobbyMapChoice(maps, "Missing", fight).mapType == fight);
    CHECK(lobbyMapChoice(maps, "", coop).mapIndex == -1);
    CHECK(lobbyMapChoice(maps, "", coop).mapType == coop);
}
