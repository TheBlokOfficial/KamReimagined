#pragma once

#include <kr/mapgen/plan.hpp>

#include <cstdint>
#include <span>

// Drawing the composition sketch. All steps are deterministic.
namespace kr::mapgen {

    // Places scattered over a `width` by `height` tile map and a margin round it, their links and values.
    // The fields are left empty. `nonce` tells the draws of one seed apart.
    [[nodiscard]] Sketch drawSketch(std::uint64_t seed, std::uint32_t nonce, std::int32_t width,
                                    std::int32_t height);

    // Draws the main feature of the map: water or rock, along an edge or inside, sized from the ground
    // each of `players` has, and none where that is too little. `kindNonce` picks the material and whether
    // it lies on an edge, `nonce` its place and shape. `wetness` 0..1000 is how likely water is;
    // `percent` scales the size. Also raises the rock and hills of the places beside a rocky one.
    void drawElement(Sketch& sketch, std::uint64_t seed, std::uint32_t kindNonce, std::uint32_t nonce,
                     std::int32_t players, std::int32_t wetness, std::int32_t percent);

    // Gives the places near each home to its town and calms their values. `homes` are by player.
    void settleTowns(Sketch& sketch, std::span<const Point> homes);

    // Fills the fields from the places. `warp` is how far, per mille of the spacing, noise pushes a vertex
    // aside before it looks for its places; 0 leaves the outlines of their areas straight.
    void blendSketch(Sketch& sketch, std::uint64_t seed, std::uint32_t nonce, std::int32_t warp = 400);

}
