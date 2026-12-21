#pragma once

#include "scenario_internal.hpp"
#include "scenario_parse_internal.hpp"

#include <span>
#include <string>
#include <string_view>

// Private: the order vocabulary, one descriptor per keyword, in ScenarioOrderKind order.
namespace kr::content {

    struct OrderDescriptor {
        std::string_view key;
        ScenarioOrderKind kind;
        bool handOnly; // requires `hand` rather than `group` when the order has an issuer
        // Reads the keyword's body into `order`; false with the parser's error set.
        bool (*parse)(scenario_parse::Parser& parser, const data::JsonValue& body, const std::string& path,
                      ScenarioOrder& order);
        // The command, or nothing when the group or target is gone. `group` is invalid for a hand order.
        std::optional<sim::Command> (*command)(const sim::World& world, const ScenarioOrder& order,
                                               sim::EntityId<sim::Group> group, const ScenarioIds& ids);
        // Names to ids on the load copy of the order (i is its index, for the failure), or nothing.
        std::optional<Failure> (*resolve)(const content::SimData& sim, const std::string& source,
                                          std::size_t i, ScenarioOrder& order) = nullptr;
        // A second command for the same order, issued after command (SetMarketWares: the To side).
        std::optional<sim::Command> (*second)(const sim::World& world, const ScenarioOrder& order,
                                              sim::EntityId<sim::Group> group,
                                              const ScenarioIds& ids) = nullptr;
    };

    std::span<const OrderDescriptor> orderTable();

    // Scenario actions do not take a player or group issuer.
    bool isScenarioAction(ScenarioOrderKind kind);

}
