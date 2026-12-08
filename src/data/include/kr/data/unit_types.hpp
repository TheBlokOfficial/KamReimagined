#pragma once

#include <kr/data/anim_loop.hpp>
#include <kr/data/json.hpp>
#include <kr/data/stats_slot.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/data/ware_types.hpp>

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
    //               "slide": {"straight": [0, 0, 1, ...], "diagonal": [0, 0, 1, ...]},
    //               "thoughts": {"frames": 8, "first": {"quest": 6298, "home": 6258, ...}}},
    //    "rules": {"maxCondition": 2700, "defaultFishCount": 10, "fishType": "fish", "hungryBelow": 360,
    //    ...}}
    // `id` is the unit type saved in game state (sim::UnitType), so it never changes once given: ids are
    // unique and cover 0..N-1, in any file order; `units` is not empty and `key` matches [a-z][a-z0-9_]*.
    // `datRecord` is the unit.dat slot; `nonUnitDatRecords` lists the slots that are not unit types (siege
    // engines and placeholders), which no `datRecord` may use. `scriptUnitId` (SET_UNIT, 0..31) and
    // `scriptGroupId` (SET_GROUP, 0..37) are two separate numberings, both optional. `groupType` is required
    // for warriors and not allowed for others. `statPatches` (optional) apply only when unit.dat holds
    // `from`. Arrays per direction are in UnitDirection order N..NW. `rules.fishType` (optional) is the key
    // of an animal type. A `slide` row is not empty and holds 0..40 pixels per entry. `thoughts.first` gives
    // the first sprite id (Remake's 1-based numbering, which is the 0-based slot of the second sprite) of
    // each of the seven thoughts, all required; `frames` (2..255) is the length of every range, and ranges do
    // not overlap. A warrior's `equip` (optional, not empty) lists the ware keys (wares.json) the barracks
    // spends on him, one of each. `walkArm` (optional, default false, citizens only) marks the citizens
    // whose unit.dat WalkArm animation is their own empty hand (KaM Remake's SupportsAction(uaWalkArm)); the
    // others hold unrelated frames there, e.g. the animal breeder's are an axeman's. The condition rules are
    // all required: `hungryBelow`, `deathThoughtAtMost`, `innServesBelow`, `feedBelow`, `trainedCondition`
    // (0..maxCondition), `decayTicks` (1..255), `startPermille` and `startSpreadPermille` (the school's start
    // condition in thousandths of maxCondition, a spread that stays within 0..1000).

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
        std::vector<std::string> equip; // ware keys the barracks spends, 1 each; warriors only, may be empty
        std::optional<StatsSlot> statsSlot{}; // its place on the statistics page; citizens only
        bool walkArm = false;                 // draws the WalkArm hand layer over its walk; citizens only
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

    // Thoughts that have a bubble, in sim::UnitThought order from Quest (that enum's None has none).
    inline constexpr std::size_t kUnitThoughtCount = 7;

    // KaM Remake's THOUGHT_BOUNDS: each bubble is `frames` unit sprites from its first slot
    // (economy-g4-people.md T4).
    struct ThoughtSprites {
        std::uint8_t frames = 0;
        std::array<std::int16_t, kUnitThoughtCount> first{}; // quest, home, build, stone, wood, eat, death
    };

    struct UnitRenderData {
        std::array<std::uint8_t, kUnitDirectionCount> stillFrames{}; // walk loop step of a standing unit
        std::array<std::array<UnitFlagOffset, kUnitDirectionCount>, kUnitGroupTypeCount> flagOffsets{};
        std::vector<FishStage> fishStages; // minFishCount strictly descending, the last one is 1
        SlideTable slide;
        ThoughtSprites thoughts;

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

        // Condition rules (economy-g4-people.md C1..C3), in condition points of 0..maxCondition.
        std::int32_t hungryBelow = 0;        // a unit below this looks for an inn
        std::int32_t deathThoughtAtMost = 0; // the death thought shows at or below this
        std::int32_t innServesBelow = 0;     // the inn feeds a unit while it is below this
        std::int32_t feedBelow = 0;          // the Feed button refills a warrior below this
        std::int32_t trainedCondition = 0;   // a warrior the barracks equips starts with this
        std::uint8_t decayPeriod = 1;        // ticks per 1 point of condition lost
        // A unit from the school starts with maxCondition * (startPermille +- startSpreadPermille) / 1000.
        std::int32_t startPermille = 0;
        std::int32_t startSpreadPermille = 0;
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

    // Checks that every ware key of an `equip` list is in `wares`. Returns the first problem, empty when
    // there is none.
    [[nodiscard]] std::string checkUnitReferences(const UnitTypeTable& table, const WareTable& wares);

    // What combat needs to know about a type beyond its stats (ADR-0011 pkt 5, 13): unit.dat the length of
    // the work (strike, shot) and die animations per direction. Whether it shoots or rides is its groupType.
    // A worker's field work loops Work, Work1 or Work2 (work_plans.json `workAnimation`).
    struct UnitCombatTraits {
        std::array<std::uint8_t, kUnitDirectionCount> workCount{};  // Count(Work, direction)
        std::array<std::uint8_t, kUnitDirectionCount> dieCount{};   // Count(Die, direction)
        std::array<std::uint8_t, kUnitDirectionCount> work1Count{}; // Count(Work1, direction)
        std::array<std::uint8_t, kUnitDirectionCount> work2Count{}; // Count(Work2, direction)

        // The frames of the Work, Work1, Work2 or Die loop facing `direction`; 0 for any other action.
        [[nodiscard]] std::uint8_t frames(UnitAction action, UnitDirection direction) const noexcept {
            const auto d = static_cast<std::size_t>(direction);
            switch (action) {
            case UnitAction::Work:
                return workCount[d];
            case UnitAction::Work1:
                return work1Count[d];
            case UnitAction::Work2:
                return work2Count[d];
            case UnitAction::Die:
                return dieCount[d];
            default:
                return 0;
            }
        }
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
