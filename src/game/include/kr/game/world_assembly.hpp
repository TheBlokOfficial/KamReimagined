#pragma once

#include <kr/data/house_dat.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/game/original_map.hpp>
#include <kr/sim/unit.hpp>
#include <kr/sim/world.hpp>

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace kr::game {

    // Everything a sim::World needs besides its terrain and its seed, from our data files and the KaM Remake
    // installation. No window, no GL, no UI assets. All of it is required: a world on zeroed stats or empty
    // tables would run and hide the mistake.
    struct SimData {
        data::TerrainKindTable terrainKinds;                                // terrain_kinds.json
        std::array<data::MapElement, data::kMapElementCount> mapElements{}; // mapelem.dat
        data::HouseTypeTable houseTypes;                                    // houses.json
        data::HouseDatFile houseDat;                                        // houses.dat, also for drawing
        data::UnitDatFile unitDat;                                          // unit.dat, also for drawing
        sim::UnitDefinitions unitDefinitions; // units.json + unit.dat + movement.json + combat.json
    };

    struct SimDataResult {
        std::optional<SimData> data;
        std::string error;                 // empty on success: the file and the reason
        std::vector<std::string> warnings; // minor data mistakes (unit.dat patches) that do not stop the load

        [[nodiscard]] bool ok() const noexcept { return data.has_value(); }
    };

    // Reads our data files from `dataDir` (the assets_src layout) and the game files from `kamDir`
    // (the KaM Remake installation: data/defines/{unit,houses,mapelem}.dat).
    [[nodiscard]] SimDataResult loadSimData(const std::filesystem::path& dataDir,
                                            const std::filesystem::path& kamDir);

    // Houses first, then units and groups in mission order (ADR-0008 point 4). The mission import already
    // checked every place, so anything populateWorld() cannot insert is a bug and is reported on stderr.
    // Takes the map's terrain.
    [[nodiscard]] sim::World buildWorld(OriginalMap& map, const SimData& data, std::uint64_t matchSeed);

}
