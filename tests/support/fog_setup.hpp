#pragma once

#include <kr/sim/fog.hpp>
#include <kr/sim/house.hpp>
#include <kr/sim/world.hpp>

#include <cstdint>

// A hand-built test world never runs buildWorld, so its fog is unstarted and nothing is explored: enemy
// search and the ranged check (fog-of-war.md "Queries and gates") would see no one. Tests that are not about
// fog start it in classic mode with the whole map explored for every hand, which makes every tile visible.
inline kr::sim::World withMapExplored(kr::sim::World world) {
    world.startFog(kr::sim::FogMode::Classic);
    for (std::uint8_t hand = 0; hand < kr::sim::kMaxPlayers; ++hand) {
        world.exploreFogAll(hand);
    }
    return world;
}
