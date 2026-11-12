#pragma once

#include <kr/data/anim_loop.hpp>
#include <kr/data/json.hpp>
#include <kr/data/unit_dat.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace kr::data {

    // Unit types (assets_src/units/units.json, ADR-0008 pkt 1): the data KaM Remake hard-codes next to
    // unit.dat.
    //
    // File format, one type per line:
    //   {"units": [{"id": 21, "key": "scout", "kind": "warrior", "datRecord": 21, "scriptUnitId": 21,
    //               "scriptGroupId": 21, "passability": "walk", "groupType": "mounted",
    //               "statPatches": [{"field": "sight", "from": 9, "to": 13}]}, ...],
    //    "nonUnitDatRecords": [28, 29, 38, 39, 40],
    //    "render": {"stillFrames": [8 x frame], "flagOffsets": {"melee": {"x": [8], "y": [8]}, ...},
    //               "fishStages": [{"minFishCount": 9, "action": "work1"}, ...],
    //               "slide": {"straight": [0, 0, 1, ...], "diagonal": [0, 0, 1, ...]}},
    //    "rules": {"maxCondition": 2700, "defaultFishCount": 10, "fishType": "fish"}}
    // `id` is the unit type saved in game state (sim::UnitType), so it never changes once given: ids are
    // unique and cover 0..N-1, in any file order; `units` is not empty and `key` matches [a-z][a-z0-9_]*.
    // `datRecord` is the unit.dat slot; `nonUnitDatRecords` lists the slots that are not unit types (siege
    // engines and placeholders), which no `datRecord` may use. `scriptUnitId` (SET_UNIT, 0..31) and
    // `scriptGroupId` (SET_GROUP, 0..37) are two separate numberings, both optional. `groupType` is required
    // for warriors and not allowed for others. `statPatches` (optional) apply only when unit.dat holds
    // `from`. Arrays per direction are in UnitDirection order N..NW. `rules.fishType` (optional) is the key
    // of an animal type. A `slide` row is not empty and holds 0..40 pixels per entry.

    inline constexpr std::uint8_t kUnitScriptUnitIdCount = 32;  // SET_UNIT ids 0..31
    inline constexpr std::uint8_t kUnitScriptGroupIdCount = 38; // SET_GROUP ids 0..37

    enum class UnitKind : std::uint8_t { Citizen, Warrior, Animal };

    // Which tile flag the type needs to stand on (KaM Remake AllowedPassability).
    enum class UnitPassability : std::uint8_t { Walk, Wolf, Fish, Crab };

    // Selects the group flag offsets (KaM Remake UNIT_TO_GROUP_TYPE).
    enum class UnitGroupType : std::uint8_t { Melee, AntiHorse, Ranged, Mounted };
    inline constexpr std::size_t kUnitGroupTypeCount = 4;

    enum class UnitStatField : std::uint8_t { HitPoints, Attack, AttackHorse, Defence, Speed, Sight };

    // KaM Remake's PatchUnitSpec: `field` becomes `to` only when unit.dat holds `from`, so a modded unit.dat
    // keeps its own value.
    struct UnitStatPatch {
        UnitStatField field = UnitStatField::HitPoints;
        std::int16_t from = 0;
        std::int16_t to = 0;
    };

    struct UnitTypeDefinition {
        std::uint8_t id = 0; // index into UnitTypeTable::types
        std::string key;     // snake_case, e.g. "lance_carrier"
        UnitKind kind = UnitKind::Citizen;
        std::uint8_t datRecord = 0; // unit.dat slot
        std::optional<std::uint8_t> scriptUnitId;
        std::optional<std::uint8_t> scriptGroupId;
        UnitPassability passability = UnitPassability::Walk;
        std::optional<UnitGroupType> groupType; // warriors only
        std::vector<UnitStatPatch> statPatches;
    };

    struct UnitFlagOffset {
        std::int16_t x = 0; // pixels
        std::int16_t y = 0;
    };

    // The fish is drawn with `action` while its fish count is at least `minFishCount`.
    struct FishStage {
        std::uint8_t minFishCount = 0;
        UnitAction action = UnitAction::Walk;
    };

    // KaM Remake's SLIDE_LOOKUP: the sideways offset in pixels (40 per tile) of a unit swapping tiles with
    // another one, by how far along its step it is (unit-walk.md Q1). Two rows: a straight step and a
    // diagonal one; an index past the end of a row is 0.
    struct SlideTable {
        std::vector<std::uint8_t> straight;
        std::vector<std::uint8_t> diagonal;

        [[nodiscard]] std::int32_t pixels(bool isDiagonal, std::int32_t index) const noexcept;
    };

    struct UnitRenderData {
        std::array<std::uint8_t, kUnitDirectionCount> stillFrames{}; // walk loop step of a standing unit
        std::array<std::array<UnitFlagOffset, kUnitDirectionCount>, kUnitGroupTypeCount> flagOffsets{};
        std::vector<FishStage> fishStages; // minFishCount strictly descending, the last one is 1
        SlideTable slide;

        [[nodiscard]] const UnitFlagOffset& flagOffset(UnitGroupType group,
                                                       UnitDirection direction) const noexcept {
            return flagOffsets[static_cast<std::size_t>(group)][static_cast<std::size_t>(direction)];
        }

        // Action drawn for a fish with `fishCount` fish; counts below 1 use the last stage.
        [[nodiscard]] UnitAction fishAction(int fishCount) const noexcept;
    };

    // KaM Remake's unit constants that are game rules rather than per-type data.
    struct UnitRules {
        std::int32_t maxCondition = 0;     // UNIT_MAX_CONDITION: SET_*_FOOD clamp to 0..this, -1 fills it
        std::uint8_t defaultFishCount = 0; // a shoal's fish count when SET_UNIT gives no valid one
        // The type that carries a fish count and draws the fishStages action of it; none: no such type.
        std::optional<std::uint8_t> fishType;
    };

    struct UnitTypeTable {
        std::vector<UnitTypeDefinition> types; // indexed by id
        UnitRenderData render;
        UnitRules rules;

        // Id of the type with this SET_UNIT / SET_GROUP id; nullopt when no type has it.
        [[nodiscard]] std::optional<std::size_t> typeOfScriptUnitId(std::uint8_t scriptId) const noexcept;
        [[nodiscard]] std::optional<std::size_t> typeOfScriptGroupId(std::uint8_t scriptId) const noexcept;

        // Id of the type with this key; nullopt when there is none.
        [[nodiscard]] std::optional<std::size_t> idOfKey(std::string_view key) const noexcept;
    };

    struct UnitTypesResult {
        UnitTypeTable table; // meaningful only when ok()
        JsonError error;

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    [[nodiscard]] UnitTypesResult parseUnitTypes(std::string_view json);

    // Reads `path` from disk and parses it; the error's `file` is set to the path.
    [[nodiscard]] UnitTypesResult readUnitTypes(const std::filesystem::path& path);

    // What combat needs to know about a type beyond its stats (ADR-0011 pkt 5, 13): unit.dat the length of
    // the work (strike, shot) and die animations per direction. Whether it shoots or rides is its groupType.
    // A worker's field work loops Work, Work1 or Work2 (work_plans.json `workAnimation`).
    struct UnitCombatTraits {
        std::array<std::uint8_t, kUnitDirectionCount> workCount{};  // Count(Work, direction)
        std::array<std::uint8_t, kUnitDirectionCount> dieCount{};   // Count(Die, direction)
        std::array<std::uint8_t, kUnitDirectionCount> work1Count{}; // Count(Work1, direction)
        std::array<std::uint8_t, kUnitDirectionCount> work2Count{}; // Count(Work2, direction)
    };

    // A type whose unit.dat record is missing gets zero counts.
    [[nodiscard]] UnitCombatTraits unitCombatTraits(const UnitTypeDefinition& type, const UnitDatFile& file);

    // unitCombatTraits of each type, indexed by id.
    [[nodiscard]] std::vector<UnitCombatTraits> unitCombatTraitsTable(const UnitTypeTable& table,
                                                                      const UnitDatFile& file);

    // Applies every type's statPatches to its record in `file` (as read by readUnitDat). Returns one warning
    // per patch left unapplied (unit.dat does not hold `from`, or the record is missing); never logs.
    [[nodiscard]] std::vector<std::string> applyStatPatches(const UnitTypeTable& table, UnitDatFile& file);

    // Sprite step a unit standing with `stillFrame` shows from `loop`: Step[stillFrame mod Count]. -1 (also
    // for an empty loop) means nothing is drawn (unit-render.md O3).
    [[nodiscard]] std::int16_t stillStep(const AnimLoop& loop, std::uint8_t stillFrame) noexcept;

}
