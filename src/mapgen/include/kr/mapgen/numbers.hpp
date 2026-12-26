#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace kr::mapgen {

    // The relief of the meadow. Height units are those of the original maps (0..100).
    struct MeadowNumbers {
        std::int32_t calmTiles = 1200; // calm ground of every player, in tiles
        std::int32_t growthWidth = 25; // tiles from calm ground to full strength
        std::int32_t swells = 1000;    // broad swells, in hundredths of a height unit
        std::int32_t folds = 1250;     // the usual fold, in hundredths of a height unit
        std::int32_t roughness = 350;  // vertex by vertex, in hundredths of a height unit
        std::int32_t patchLow = 35;    // hundredths of the usual strength of folds and roughness in the
        std::int32_t patchHigh = 180;  // calmest and in the liveliest stretches; 1..100 and from 100
    };

    // What every player begins with: the road and the crew at their storehouse, and the wares in it.
    struct StartPlaceNumbers {
        std::int32_t roadTiles = 3; // in a row across the storehouse's front
        std::int32_t serfs = 4;
        std::int32_t builders = 3;
        std::int32_t stone = 65; // the wares, 1..65535 each
        std::int32_t timber = 50;
        std::int32_t gold = 60;
        std::int32_t wine = 60;
        std::int32_t bread = 45;
        std::int32_t sausage = 20;
        std::int32_t fish = 30;
    };

    // The wood every player has near their storehouse.
    // One sort of wood a start may get. Species are the map objects of their youngest trees.
    struct GroveKind {
        std::int32_t weight = 1; // how often it is drawn, against the other kinds
        // The wood mixes three or four of these.
        std::vector<std::uint8_t> species{97};
        // Species that take `otherPercent` of the trees, in stretches of the wood; may be empty.
        std::vector<std::uint8_t> others{};
        std::int32_t otherPercent = 0;
        // The others take one end of the wood instead, and the earth of a cleared wood lies only under
        // them.
        bool othersOnEarth = false;
        std::int32_t earthPercent = 0; // chance that the ground is cleared to earth, not left grass
        // How closed a wood is, drawn within the range: 0, no two trees touch; 100, crowns close.
        std::int32_t densityLow = 0;
        std::int32_t densityHigh = 100;
        std::int32_t litterPercent = 0; // small objects per hundred trees
        // The small objects, drawn evenly: one listed twice lies twice as often. None may block.
        std::vector<std::uint8_t> litter{};
    };

    struct GroveNumbers {
        std::int32_t startTrees = 40; // full-grown; a wood counts 4/5 to 6/5 of this
        std::int32_t clearRadius = 9; // no tree of a wood stands nearer to any storehouse entrance
        std::vector<GroveKind> kinds{GroveKind{}};
    };

    // The tunable numbers of the generator, as mapgen/generator.json holds them. Lengths are in tiles.
    struct GeneratorNumbers {
        std::int32_t recommendedEdgeAt8 = 200; // map edge for 8 players
        std::int32_t minEdge = 128;
        std::int32_t maxEdge = 256;
        std::int32_t tilesPerPlayer = 3500; // the least map area a player needs
        MeadowNumbers meadow{};
        StartPlaceNumbers startPlace{};
        GroveNumbers grove{};
    };

    struct NumbersResult {
        GeneratorNumbers numbers;
        std::string error; // empty on success: the file and the reason

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    // Reads mapgen/generator.json of the data directory `dataDir`. Every member is required.
    [[nodiscard]] NumbersResult loadGeneratorNumbers(const std::filesystem::path& dataDir);

}
