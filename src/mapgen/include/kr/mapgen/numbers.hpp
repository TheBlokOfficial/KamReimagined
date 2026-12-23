#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>

namespace kr::mapgen {

    // A closed range a value is drawn from; low <= high.
    struct Range {
        std::int32_t low = 0;
        std::int32_t high = 0;
    };

    // Stone, coal, iron, gold: the order of data::DepositResource.
    struct DepositNumbers {
        std::int32_t walk = 0;  // tiles from the start location to the nearest of it
        std::int32_t tiles = 0; // deposit tiles per player
    };

    // The shape of the base ground. Heights in map units (0..150), lengths in vertices.
    struct ReliefNumbers {
        std::int32_t broad = 0;       // how far the broad landforms rise and fall
        std::int32_t hills = 0;       // the same for single hills, before the country scales them
        std::int32_t bumps = 0;       // and for the small unevenness
        std::int32_t grain = 0;       // and for single vertices
        std::int32_t calm = 0;        // the least strength of hills and bumps on dry ground, percent
        std::int32_t valleyReach = 0; // how far from water the ground starts to sink
        std::int32_t valleyDepth = 0;
        std::int32_t footReach = 0; // how far from a ridge the ground starts to rise
        std::int32_t footRise = 0;
        std::int32_t homeBlend = 0; // width over which level home ground passes into the land round it
        std::int32_t maxStep = 0;   // the most that neighbouring vertices of the base ground differ
    };

    // The tunable numbers of the generator, as mapgen/generator.json holds them. Lengths are in tiles.
    struct GeneratorNumbers {
        std::int32_t recommendedEdgeAt8 = 200;
        std::int32_t minEdge = 128;
        std::int32_t maxEdge = 256;
        std::int32_t widthCapPercent = 130; // how much barriers may widen on a larger map
        // Per mille.
        Range openness;
        Range wetness;
        Range ruggedness;
        Range unevenness;
        Range middle;
        std::int32_t homeRadius = 0; // walking radius that caps a home region
        std::int32_t coreRadius = 0; // flat open ground around a start
        std::int32_t minHomeSpacing = 0;
        std::int32_t homeBuildable = 0;
        std::int32_t homeSoil = 0;
        ReliefNumbers relief;
        Range riverWidth; // vertices
        Range ridgeWidth; // vertices
        std::int32_t bend = 0;
        Range mainRiverWidth; // vertices, of a river that is the map's main feature
        Range mainRidgeWidth; // vertices, of a ridge that is the map's main feature
        Range waterShare;     // per mille of the tiles the rivers aim at, from the driest map to the wettest
        Range openingWidth;   // walkable tiles
        std::int32_t openingSpacing = 0;
        std::array<DepositNumbers, 4> deposits{};
        std::int32_t walkTolerance = 0;
        std::int32_t mineSites = 0; // mines per metal that must stand together
        std::int32_t ironFoot = 0;
        std::int32_t goldFoot = 0;
        std::int32_t woodThreshold = 0; // of 0..255 forest noise
        std::int32_t woodPercent = 0;
        std::int32_t strayPerMille = 0;
        std::int32_t timberTrees = 0;
        std::int32_t candidates = 0;
        std::int32_t maps = 0;
        std::int32_t keepCharacter = 0;
    };

    struct NumbersResult {
        GeneratorNumbers numbers;
        std::string error; // empty on success: the file and the reason

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    // Reads mapgen/generator.json of the data directory `dataDir`. Every member is required.
    [[nodiscard]] NumbersResult loadGeneratorNumbers(const std::filesystem::path& dataDir);

}
