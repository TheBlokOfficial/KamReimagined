#pragma once

#include <kr/data/json.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string_view>

namespace kr::data {

    // Game rules of map objects (trees, stones, field crops...) that are not in mapelem.dat, kept in our own
    // data file (assets_src/objects/map_objects.json, ADR-0005). Objects are KaM Remake object ids 0..255.
    //
    // File format, one object per line; objects that are not listed keep every default:
    //   {"objects": [{"id": 0, "killByRoad": "nwCorner"}, ...]}
    // Each id appears at most once. New per-object rules become new optional keys of an entry.

    // When a road laid on the map removes the object (KaM Remake TKMKillByRoad, sprites-mapelem.md §6).
    enum class KillByRoad : std::uint8_t {
        Never,    // "never"
        NwCorner, // "nwCorner": the 4 tiles around the object's north-west vertex all have a road
        West,     // "west": the tile west of the object has a road
    };

    struct MapObjectRules {
        KillByRoad killByRoad = KillByRoad::Never;
    };

    struct MapObjectRuleTable {
        std::array<MapObjectRules, 256> objects{}; // indexed by object id

        [[nodiscard]] const MapObjectRules& at(std::uint8_t id) const noexcept { return objects[id]; }
    };

    struct MapObjectRulesResult {
        MapObjectRuleTable table; // meaningful only when ok()
        JsonError error;

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    [[nodiscard]] MapObjectRulesResult parseMapObjectRules(std::string_view json);

    // Reads `path` from disk and parses it; the error's `file` is set to the path.
    [[nodiscard]] MapObjectRulesResult readMapObjectRules(const std::filesystem::path& path);

}
