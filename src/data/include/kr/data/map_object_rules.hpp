#pragma once

#include <kr/data/json.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace kr::data {

    // Game rules of map objects (trees, stones, field crops...) that are not in mapelem.dat, kept in our own
    // data file (assets_src/objects/map_objects.json, ADR-0005). Objects are KaM Remake object ids 0..255.
    //
    // File format, one object per line; objects that are not listed keep every default:
    //   {"objects": [{"id": 0, "killByRoad": "nwCorner"}, {"id": 88, "tree": true}, ...],
    //    "fields": {"corn": [{"tile": 62, "object": "keep", "fromAge": 0}, {"tile": 59, "fromAge": 7}, ...,
    //                        {"tile": 63, "stubble": true}],
    //               "wine": [...]},
    //    "trees": [{"age1": 88, "age2": 89, "age3": 90, "full": 90, "fall": 91, "stump": 37}, ...],
    //    "treeAges": {"age1": 1, "age2": 12, "age3": 25, "full": 40},
    //    "saplings": [{"kinds": [1, 2, 3], "species": [0, 1, 2]}, ...]}
    // Each id appears at most once. New per-object rules become new optional keys of an entry. "fields" is
    // optional; a field type without stages makes field commands change nothing. "trees" is optional; every
    // species names all six objects (ids 0..254). "treeAges" is required when "trees" lists a species.
    // "saplings" is optional: each terrain kind (raw number) in at most one entry, and a non-empty list of
    // species indices into "trees".

    // When a road laid on the map removes the object (KaM Remake TKMKillByRoad, sprites-mapelem.md §6).
    enum class KillByRoad : std::uint8_t {
        Never,    // "never"
        NwCorner, // "nwCorner": the 4 tiles around the object's north-west vertex all have a road
        West,     // "west": the tile west of the object has a road
    };

    struct MapObjectRules {
        KillByRoad killByRoad = KillByRoad::Never;
        // "tree": a tall object (tree, dead tree, palm) under the fog: one shade from its foot, and black
        // covers it only in front of the foot. Default false: the object takes the fog of the ground under
        // it.
        bool tree = false;
    };

    // One growth stage of a corn field or a vineyard (KaM Remake TKMTerrain.SetField): the field's base tile
    // and its crop object. A tile holding a stage's object that is not yet a field starts at that stage.
    struct FieldStage {
        std::uint16_t tile = 0; // 0-based tile id; the stage also drops the tile's rotation and layers
        // "keep": the tile keeps its object, except that a command setting an exact stage (SET_FIELD_STAGED)
        // clears an object of another stage of the same field type. Otherwise `object` is set, 255 = none
        // (the key is missing).
        bool keepObject = false;
        std::uint8_t object = 255;
        // The field age (economy-g3-production.md F1) from which the stage shows, up to the next stage's;
        // 255 is ripe. A mission stage starts at this age. Ignored by the stubble stage, which shows a cut
        // corn field at age 0 instead of the first stage.
        std::uint8_t fromAge = 0;
        bool stubble = false;
        // A mission field at this stage gets the age fromAge + a draw below missionDraw; 0 is exactly fromAge
        // (KaM Remake SetField; its wine stage 1 draws below 0, hence the 0 there).
        std::uint8_t missionDraw = 0;

        friend bool operator==(const FieldStage&, const FieldStage&) = default;
    };

    // File rules: a kind's stages other than stubble have strictly ascending "fromAge" ending at 255; corn
    // has exactly one stage {"stubble": true} (no "fromAge"), wine none. "ripenAt" per non-empty kind is
    // above the highest non-ripe, non-stubble "fromAge" and below 255.
    struct FieldStages {
        std::vector<FieldStage> corn; // indexed by stage
        std::vector<FieldStage> wine;
        // The age at which a growing field jumps to 255 (ripe).
        std::uint8_t cornRipenAt = 255;
        std::uint8_t wineRipenAt = 255;
    };

    // The stage a field of `age` shows in `stages` (one kind's table): the stubble stage for `stubble` at
    // age 0, otherwise the last other stage whose fromAge <= age. None when no stage fits, e.g. stubble at
    // another age or below the first stage's age.
    [[nodiscard]] std::optional<std::size_t> fieldStageIndex(std::span<const FieldStage> stages,
                                                             std::uint8_t age, bool stubble) noexcept;

    // The objects of one tree species through its life (KaM Remake CHOPABLE_TREES row,
    // sprites-mapelem.md §3.1). Age3 and full may be the same object.
    struct TreeSpecies {
        std::uint8_t age1 = 255; // the sapling
        std::uint8_t age2 = 255;
        std::uint8_t age3 = 255;
        std::uint8_t full = 255; // the woodcutter fells only this one
        std::uint8_t fall = 255; // the falling animation, drawn over the stump
        std::uint8_t stump = 255;

        friend bool operator==(const TreeSpecies&, const TreeSpecies&) = default;
    };

    // The tree age (growth steps, terrain-pace §5) at which each stage begins; a tree placed by the map as a
    // stage's object starts at that age. Strictly ascending from age1 >= 1.
    struct TreeAges {
        std::uint8_t age1 = 0;
        std::uint8_t age2 = 0;
        std::uint8_t age3 = 0;
        std::uint8_t full = 0;

        friend bool operator==(const TreeAges&, const TreeAges&) = default;
    };

    // One tree type of KaM Remake's FindBestTreeType (grass, yellow grass, dirt; economy-trees §2.4): the
    // terrain kinds that give it and the species a woodcutter plants on it, one drawn at random.
    struct SaplingSet {
        std::vector<std::uint8_t> kinds;
        std::vector<std::uint8_t> species; // indices into MapObjectRuleTable::trees

        friend bool operator==(const SaplingSet&, const SaplingSet&) = default;
    };

    struct MapObjectRuleTable {
        std::array<MapObjectRules, 256> objects{}; // indexed by object id
        FieldStages fields;
        std::vector<TreeSpecies> trees; // indexed by species; the order of the KaM Remake rows
        TreeAges treeAges;              // all zero when the file lists no trees
        std::vector<SaplingSet> saplings;

        [[nodiscard]] const MapObjectRules& at(std::uint8_t id) const noexcept { return objects[id]; }
    };

    struct MapObjectRulesResult {
        MapObjectRuleTable table; // meaningful only when ok()
        JsonError error;

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    // `terrainKindCount` bounds the terrain kind numbers a sapling set may list.
    [[nodiscard]] MapObjectRulesResult parseMapObjectRules(std::string_view json,
                                                           std::size_t terrainKindCount = 256);

    // Reads `path` from disk and parses it; the error's `file` is set to the path.
    [[nodiscard]] MapObjectRulesResult readMapObjectRules(const std::filesystem::path& path,
                                                          std::size_t terrainKindCount = 256);

}
