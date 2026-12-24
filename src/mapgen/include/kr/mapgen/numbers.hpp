#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace kr::mapgen {

    // A closed range a value is drawn from; low <= high.
    struct Range {
        std::int32_t low = 0;
        std::int32_t high = 0;
    };

    // What one kind of place gets: the chance of a small object on a tile, per mille, and the map objects
    // one is drawn from, weighted by repetition; never empty.
    struct SceneryPlace {
        std::int32_t perMille = 0;
        std::vector<std::uint8_t> objects;
    };

    // Small objects by place, and the single trees past the edge of a wood.
    struct SceneryNumbers {
        std::int32_t townRadius = 0;     // tiles from a start within which only free ground cover lies
        std::int32_t fringeReach = 0;    // tiles past a wood that single trees reach; at least 1
        std::int32_t fringePercent = 0;  // chance of one right beside the wood, falling to none at the reach
        std::vector<std::uint8_t> fresh; // objects that only grow on grass, or reeds in water
        SceneryPlace shore;              // water by a bank
        SceneryPlace bank;               // land by water
        SceneryPlace rock;               // under mountains and outcrops
        SceneryPlace wood;
        SceneryPlace woodEdge;
        SceneryPlace earth;
        SceneryPlace meadow;
    };

    // Stone, coal, iron, gold: the order of data::DepositResource.
    struct DepositNumbers {
        std::int32_t walk = 0;  // tiles from the start location to the nearest of it; unused for coal
        std::int32_t tiles = 0; // deposit tiles per player
    };

    // How an outcrop of stone is laid.
    struct StoneNumbers {
        // Percent of an outcrop's tiles at stages 1 to 5; their sum is 100.
        std::array<std::int32_t, 5> stageShares{};
        std::int32_t bankGap = 0; // the fewest vertices from stone to water that it may not undercut
    };

    // Where a player's coal lies and how much of it is enough.
    struct CoalNumbers {
        // Walks from an iron or gold mine to a field, tiles: the farthest a field begins on a map that
        // keeps its coal at the mines, and on any map.
        std::int32_t reach = 0;
        std::int32_t maxWalk = 0;                   // at least 11
        std::int32_t nearPercent = 0;               // of maps, keeping their coal at the mines
        std::array<std::int32_t, 3> fieldWeights{}; // of maps with 1, 2 and 3 fields a player; sum above 0
        std::int32_t minField = 0;                  // tiles; no field is started for fewer
        std::int32_t floor = 0;                     // the fewest tiles a player may have
        std::int32_t spread = 0; // how much more than the least of the players one may have, percent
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
        Range foldStretch;          // how long the folds of a map are against their breadth, percent
        Range foldStrength;         // how high a map's swells and folds stand outside its towns, percent
        // How often the folds of a map run at 0, 22.5, ... 157.5 degrees, clockwise from east; weights,
        // their sum above 0.
        std::array<std::int32_t, 8> foldDirections{};
        // Mean rise of a stone outcrop over the ground under it 2, 3, and 4 or more steps from its edge,
        // and how far a single vertex strays from that.
        std::array<std::int32_t, 3> stoneLift{};
        std::int32_t stoneNoise = 0;
    };

    // The broken surface of ridges and mine massifs. Heights in map units, over the ground under the
    // mountain; the ring of vertices beside other ground always lies on it.
    struct FoldNumbers {
        std::int32_t noise = 0;             // each vertex draws up to this much either way, then blends it
        std::array<std::int32_t, 3> lift{}; // mean rise 2, 3, and 4 or more steps from the edge
        std::int32_t hollow = 0;            // the most a hollow sinks below the ground
    };

    // How the stages of an iron or gold deposit are spread; the rest of it is stage 4.
    struct OreNumbers {
        std::int32_t richPercent = 0;              // of the tiles: stage 5
        std::int32_t poorPercent = 0;              // of the tiles: stages 1 to 3
        std::array<std::int32_t, 3> poorWeights{}; // of stages 1, 2, 3; their sum above 0
        Range patch;                               // tiles of one patch of another stage, at least 1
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
        StoneNumbers stone;
        CoalNumbers coal;
        std::int32_t walkTolerance = 0;
        std::int32_t mineSites = 0; // mines per metal that must stand together
        std::int32_t ironFoot = 0;
        std::int32_t goldFoot = 0;
        FoldNumbers folds;
        OreNumbers ore;
        std::int32_t woodThreshold = 0; // of 0..255 forest noise
        std::int32_t woodPercent = 0;
        std::int32_t strayPerMille = 0;
        std::int32_t timberTrees = 0;
        SceneryNumbers scenery;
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
