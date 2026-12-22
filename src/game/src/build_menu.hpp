#pragma once

#include <kr/content/world_assembly.hpp>

#include <cstdint>
#include <vector>

namespace kr::game {

    // One house button of the build page: what its model needs besides the name text, which is the type's
    // scriptId.
    struct BuildHouse {
        std::uint8_t type = 0;
        std::uint8_t scriptId = 0;
        std::int32_t icon = 0;
        std::uint8_t woodCost = 0;
        std::uint8_t stoneCost = 0;
    };

    // The build page's houses in grid order, of a loaded `sim`.
    [[nodiscard]] std::vector<BuildHouse> buildMenuHouses(const content::SimData& sim);

}
