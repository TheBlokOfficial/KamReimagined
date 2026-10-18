#pragma once

#include <kr/sim/terrain.hpp>

#include <cstdint>

namespace kr::sim {

    struct TerrainGenParams {
        std::int32_t width = 128;  // in tiles, 1..Terrain::kMaxEdge
        std::int32_t height = 128; // in tiles, 1..Terrain::kMaxEdge
        std::uint64_t seed = 0;
    };

    // Random world: gentle hills of multi-octave value noise, mostly Grass with Stone on high ground and in
    // scattered rocky patches. A pure function of the parameters (integer and Fixed arithmetic only,
    // RngDomain::MapGen), so the same parameters give the same terrain on every machine. Lattice values
    // depend only on (seed, lattice point), not on the map size, so a larger map with the same seed extends
    // the smaller one.
    [[nodiscard]] Terrain generateTerrain(const TerrainGenParams& params);

}
