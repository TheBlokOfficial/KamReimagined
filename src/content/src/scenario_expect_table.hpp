#pragma once

#include "scenario_parse_internal.hpp"

#include <kr/content/scenario_expect.hpp>

#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Private: the expectation vocabulary, one descriptor per condition keyword and subject.
namespace kr::content {

    inline std::string tileText(sim::TilePos tile) {
        return "(" + std::to_string(tile.x) + "," + std::to_string(tile.y) + ")";
    }

    inline bool inRect(sim::TilePos tile, const ScenarioRect& rect) {
        return tile.x >= rect.x0 && tile.x <= rect.x1 && tile.y >= rect.y0 && tile.y <= rect.y1;
    }

    inline std::string rectText(const ScenarioRect& rect) {
        return "[" + std::to_string(rect.x0) + "," + std::to_string(rect.y0) + "," + std::to_string(rect.x1) +
               "," + std::to_string(rect.y1) + "]";
    }

    // What the checks of one entry read: the world and the subject, resolved once by the evaluator.
    struct ExpectContext {
        ExpectContext(const sim::World& worldIn, const ScenarioIds& idsIn, const ScenarioExpect& entryIn,
                      const ScenarioTrack& trackIn)
            : world(worldIn), ids(idsIn), entry(entryIn), track(trackIn) {}

        const sim::World& world;
        const ScenarioIds& ids;
        const ScenarioExpect& entry;
        const ScenarioTrack& track;
        std::string subject; // starts every failure, ends with a space (a count's does not)
        std::string out;     // the failures of the entry, joined with "; "
        const sim::Group* group = nullptr;
        sim::EntityId<sim::Group> groupId;
        std::vector<std::pair<std::size_t, const sim::Unit*>> living; // group: slot, living member
        const sim::Unit* unit = nullptr;                              // unit: null when dead or gone
        sim::EntityId<sim::Unit> unitId;
        const sim::House* house = nullptr; // house, or the house on a tile
        sim::EntityId<sim::House> houseId;
        sim::TilePos tile;
        std::optional<sim::FieldEntry> field;
        std::uint32_t trees = 0;
        std::uint32_t saplings = 0;
        std::uint32_t held = 0; // units and groups: the count

        void add(const std::string& text) { out += (out.empty() ? "" : "; ") + text; }
    };

    struct ExpectCondition {
        std::string_view key;
        unsigned subjects; // bits of ScenarioSubjectKind; one key has a row for each subject it serves
        // Reads the key's body from `object` into `entry`; false with the parser's error set.
        bool (*parse)(scenario_parse::Parser& parser, const data::JsonValue& object,
                      const ExpectCondition& row, const std::string& path, ScenarioExpect& entry);
        // Adds the failures of the condition; none when it was not given. Null: only narrows another one.
        void (*check)(ExpectContext& context);
        std::string_view partner = {}; // a Max row: the Min key it must not be below
    };

    // In the order the failures of one entry are listed.
    std::span<const ExpectCondition> expectTable();

}
