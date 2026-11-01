#pragma once

#include <kr/data/scenario_file.hpp>
#include <kr/data/scenario_palette.hpp>
#include <kr/game/world_assembly.hpp>
#include <kr/render/terrain_appearance.hpp>
#include <kr/sim/world.hpp>

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace kr::game {

    // A scenario test file turned into a World (docs/design/scenario-tests.md E2, E3): the file becomes a
    // .map and a mission script in memory, goes through the same importer as a map with its .dat, and is
    // assembled by buildWorld(). Orders are not run here; the scenario keeps them for the executor.

    // What a scenario `id` names. A group is the Group entity: that is what the OrderGroup* commands take,
    // and its leader (the unit that carries the flag, and the target of an attack on the group) is
    // World::groups().get(id).members[0].
    using ScenarioEntity =
        std::variant<sim::EntityId<sim::House>, sim::EntityId<sim::Unit>, sim::EntityId<sim::Group>>;

    struct Scenario {
        std::string description;
        sim::World world;
        render::SavedTerrainLook look; // the terrain's saved look, for drawing
        std::uint64_t seed = 0;
        std::uint8_t localHand = 0;
        std::vector<data::ScenarioOrder> orders;                // in file order, ticks never decrease
        std::map<std::string, ScenarioEntity, std::less<>> ids; // every house, unit and group that has an id
    };

    struct ScenarioLoadResult {
        std::optional<Scenario> scenario;
        std::string error; // empty on success: the file, the JSON path or the grid position, the reason

        [[nodiscard]] bool ok() const noexcept { return scenario.has_value(); }
    };

    // Translates a parsed scenario; `source` names it in errors. A name the palette or the data files do
    // not know, a place outside the map and anything the import rejects or warns about is an error.
    [[nodiscard]] ScenarioLoadResult buildScenario(const data::ScenarioFile& file, const std::string& source,
                                                   const SimData& sim, const ImportData& importData,
                                                   const data::ScenarioPalette& palette);

    // Reads and parses `path`, then buildScenario().
    [[nodiscard]] ScenarioLoadResult loadScenario(const std::filesystem::path& path, const SimData& sim,
                                                  const ImportData& importData,
                                                  const data::ScenarioPalette& palette);

}
