#pragma once

#include <kr/content/map_meta.hpp>
#include <kr/content/original_map.hpp>

namespace kr::content {

    // A map as a file of the project's own format holds it (kr_map.hpp).
    struct MapDocument {
        // The struct buildWorld takes. The format stores everything in it except tile locks, events and
        // defaultGoals, which must be empty; the fight flag is fightMode. Player numbers below the location
        // count own houses, units, groups, camera tiles and computer player settings; the flag colour of
        // every other player number is the default one (KrMapRules::playerColors). The command numbers of
        // units and groups only order them among each other: a read document numbers them by their place in
        // the file.
        OriginalMap map;
        MapMeta meta = {};
    };

}
