#pragma once

#include <kr/content/scenario.hpp>
#include <kr/data/mission_script.hpp>

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

// Private to the scenario translation units (scenario_*.cpp).
namespace kr::content {

    // One failed translation: "<file>: <where>: <what>".
    struct Failure {
        std::string text;
    };

    inline Failure fail(const std::string& source, const std::string& where, const std::string& what) {
        return Failure{source + ": " + where + ": " + what};
    }

    inline std::string indexed(std::string_view list, std::size_t index, std::string_view field) {
        return std::string(list) + "[" + std::to_string(index) + "]." + std::string(field);
    }

    inline const data::HouseTypeDefinition* findHouse(const content::SimData& sim, std::string_view key) {
        const auto& types = sim.houseTypes.types;
        const auto found = std::ranges::find(types, key, &data::HouseTypeDefinition::key);
        return found == types.end() ? nullptr : &*found;
    }

    inline const data::UnitTypeDefinition* findUnit(const content::SimData& sim, std::string_view key) {
        const auto& types = sim.unitDefinitions.types.types;
        const auto found = std::ranges::find(types, key, &data::UnitTypeDefinition::key);
        return found == types.end() ? nullptr : &*found;
    }

    template <typename Id> std::optional<Id> idOf(const ScenarioIds& ids, const std::string& name) {
        const auto found = ids.find(name);
        if (found == ids.end() || !std::holds_alternative<Id>(found->second)) {
            return std::nullopt;
        }
        return std::get<Id>(found->second);
    }

    // The house a name stands for, or nothing when it is gone.
    inline std::optional<sim::EntityId<sim::House>> liveHouse(const sim::World& world, const ScenarioIds& ids,
                                                              const std::string& name) {
        const auto house = idOf<sim::EntityId<sim::House>>(ids, name);
        return house && world.houses().get(*house) != nullptr ? house : std::nullopt;
    }

    // Resolve: names in the file to ids, on copies of the file's expectations and orders.
    std::optional<Failure> resolveExpect(const ScenarioFile& file, const std::string& source,
                                         const content::SimData& sim, std::vector<ScenarioExpect>& expect);
    std::optional<Failure> resolveOrders(const ScenarioFile& file, const std::string& source,
                                         const content::SimData& sim, std::vector<ScenarioOrder>& orders);

    // Setup: the file's wares, market, terms, beasts, recruits, units inside houses and fields in the built
    // world.
    std::optional<Failure> addHouseWares(const ScenarioFile& file, const std::string& source,
                                         const content::SimData& sim, sim::World& world,
                                         const std::vector<sim::EntityId<sim::House>>& houses);
    std::optional<Failure> placeUnitsInside(const ScenarioFile& file, const std::string& source,
                                            sim::World& world,
                                            const std::vector<sim::EntityId<sim::House>>& houses,
                                            const std::vector<sim::EntityId<sim::Unit>>& units);
    std::optional<Failure> placeFields(const ScenarioFile& file, const std::string& source,
                                       sim::World& world);

    // Orders: the commands for one order (the second only for SetMarketWares), or nothing when its group or
    // target is gone. `group` is unused by a hand order.
    std::array<std::optional<sim::Command>, 2> commandsFor(const sim::World& world,
                                                           const ScenarioOrder& order,
                                                           sim::EntityId<sim::Group> group,
                                                           const ScenarioIds& ids);

}