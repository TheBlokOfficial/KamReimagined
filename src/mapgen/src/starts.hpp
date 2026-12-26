#pragma once

#include "element.hpp"

#include <vector>

namespace kr::mapgen {

    // Where each player starts, in player order, one for every entry of `in.teams`, which is what it reads
    // with `in.size` and `in.random`. The starts go clockwise round a square inside the map, so that players
    // of one team, who have consecutive numbers, are neighbours.
    //
    // Two things are sought, in straight lines between start tiles: every player's nearest enemy at least
    // 1.2 times as far as their nearest ally, and two of the gaps between neighbours round the square at
    // least 60 tiles wide (with two players both gaps are the one pair). Where the map is too small for both,
    // the starts are those of the tried placings whose second widest gap is widest.
    [[nodiscard]] std::vector<sim::TilePos> placeStarts(const ElementInput& in);

}
