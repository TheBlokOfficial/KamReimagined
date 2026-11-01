#pragma once

#include <kr/data/json.hpp>
#include <kr/data/unit_dat.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace kr::data {

    // Scenario test file (tests/data/scenarios/<name>.json, ADR-0016 pkt 1, design note scenario-tests.md
    // E2): a small world written as text. The parser only checks shape and cross references between the
    // file's own ids; it never resolves names (terrain palette, house and unit type keys) and knows nothing
    // of `sim`, which is left to the translation in `game`. All coordinates are 0-based tiles; the parser
    // does not check them against the grid, the importer rejects what does not fit. Errors carry the file,
    // the JSON line and column, and in the message the JSON path ("groups[2].type") or the grid row and
    // column.

    inline constexpr int kScenarioFormat = 1;

    // A tile or object given by palette name or by original number (tile id, `mapelem.dat` record).
    struct ScenarioRef {
        std::string name;        // palette name; empty when the file gave a number
        std::uint8_t number = 0; // valid only when isNumber
        bool isNumber = false;
    };

    // What one grid character stands for. A bare palette name in the file is a legend entry with only `tile`.
    struct ScenarioLegendEntry {
        char symbol = 0;
        ScenarioRef tile;
        std::optional<std::uint8_t> height; // Remake height units, as in a .map; none: the palette's default
        std::optional<ScenarioRef> object;  // none: no object
    };

    struct ScenarioTerrain {
        std::vector<ScenarioLegendEntry> legend;
        std::vector<std::string> rows; // top to bottom, all of one length, every character is in the legend

        [[nodiscard]] std::size_t width() const noexcept { return rows.empty() ? 0 : rows.front().size(); }
        [[nodiscard]] std::size_t height() const noexcept { return rows.size(); }
        [[nodiscard]] const ScenarioLegendEntry* find(char symbol) const noexcept;
    };

    struct ScenarioPoint {
        std::uint16_t x = 0;
        std::uint16_t y = 0;
    };

    struct ScenarioPlayer {
        std::uint8_t hand = 0;
        std::vector<std::uint8_t> allyOf; // one-sided alliance, like SET_ALLIANCE
    };

    // A house or a unit: `type` is the `key` of houses.json or units.json.
    struct ScenarioPlacement {
        std::string id; // empty: no id
        std::string type;
        std::uint8_t owner = 0;
        ScenarioPoint at; // house: entrance tile (SET_HOUSE); unit: its tile
    };

    struct ScenarioGroup : ScenarioPlacement { // `at` is the leader's flag tile (SET_GROUP)
        std::uint16_t count = 1;
        std::uint16_t columns = 1;
        UnitDirection facing = UnitDirection::N;
    };

    enum class ScenarioOrderKind : std::uint8_t { Walk, Halt, Formation, AttackUnit, AttackHouse, Storm };

    // One order; only the fields of its kind are meaningful, the others keep their defaults.
    struct ScenarioOrder {
        std::uint32_t tick = 0;
        std::string group; // id of a group
        ScenarioOrderKind kind = ScenarioOrderKind::Halt;
        ScenarioPoint walkTo;                // Walk
        std::optional<UnitDirection> facing; // Walk: none keeps the group's direction
        std::int8_t turn = 0;                // Formation: 45-degree steps clockwise
        std::int16_t rows = 0;               // Formation: change of units per row
        std::string target;                  // AttackUnit: id of a unit or group; AttackHouse: id of a house
    };

    struct ScenarioFile {
        std::string description;
        std::uint64_t seed = 0;
        std::uint8_t localHand = 0;
        ScenarioTerrain terrain;
        std::vector<ScenarioPlayer> players;
        std::vector<ScenarioPlacement> houses;
        std::vector<ScenarioPlacement> units;
        std::vector<ScenarioGroup> groups;
        std::vector<ScenarioOrder> orders; // in file order, ticks never decrease
    };

    struct ScenarioResult {
        ScenarioFile scenario; // meaningful only when ok()
        JsonError error;

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    [[nodiscard]] ScenarioResult parseScenario(std::string_view json);

    // Reads `path` from disk and parses it; the error's `file` is set to the path.
    [[nodiscard]] ScenarioResult readScenario(const std::filesystem::path& path);

}
