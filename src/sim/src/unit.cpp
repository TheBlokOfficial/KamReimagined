#include <kr/sim/unit.hpp>

#include <utility>

namespace kr::sim {

    UnitDefinitions makeUnitDefinitions(data::UnitTypeTable types, const data::UnitDatFile& dat,
                                        const data::SpeedRules& speed) {
        UnitDefinitions definitions{.types = std::move(types),
                                    .stats = {},
                                    .stepTicks = {},
                                    .animal = {},
                                    .pathCost = {},
                                    .walk = {},
                                    .group = {},
                                    .interaction = {},
                                    .outOfTheWay = {},
                                    .jam = {},
                                    .combat = {},
                                    .combatTraits = {},
                                    .houseMaxHealth = {},
                                    .houseSight = {},
                                    .soundSteps = {}};
        definitions.stats.reserve(definitions.types.types.size());
        for (const data::UnitTypeDefinition& type : definitions.types.types) {
            definitions.stats.push_back(
                type.datRecord < dat.records.size() ? dat.records[type.datRecord].stats : data::UnitStats{});
        }
        definitions.stepTicks = data::stepTicksTable(speed, definitions.stats);
        definitions.combatTraits = data::unitCombatTraitsTable(definitions.types, dat);
        return definitions;
    }

}
