#include "build_menu.hpp"

namespace kr::game {

    // The cost is the type's own or its houses.dat record's (the load already checked that one of them
    // exists).
    std::vector<BuildHouse> buildMenuHouses(const content::SimData& sim) {
        std::vector<BuildHouse> houses;
        for (const std::uint8_t id : sim.buildMenu.houses) {
            const data::HouseTypeDefinition& type = sim.houseTypes.types[id];
            const data::HouseBuildCost cost = data::houseBuildCost(type, sim.houseDat);
            houses.push_back({.type = id,
                              .scriptId = type.scriptId,
                              .icon = type.guiIcon,
                              .woodCost = cost.wood,
                              .stoneCost = cost.stone});
        }
        return houses;
    }

}
