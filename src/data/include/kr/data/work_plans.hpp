#pragma once

#include <kr/data/deposit_table.hpp>
#include <kr/data/house_dat.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/json.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/data/unit_types.hpp>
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

    // Work plans (assets_src/houses/work_plans.json): what a house does in one work cycle, the numbers KaM
    // Remake hard-codes in its work plans (economy-g1-production.md D5, D6).
    //
    // File format:
    //   {"plans": [{"house": "sawmill", "consumes": [{"ware": "trunk", "count": 1}], "produces": ["timber"],
    //               "houseSteps": [{"action": "work1", "repeat": 1}, {"action": "work2", "repeat": 25},
    //               ...]},
    //              {"house": "woodcutter", "fieldRange": 10,
    //               "fieldWork": [{"kind": "chop", "workCycle": 15, "afterWorkDelay": 20, "beforeEffect": 10,
    //                              "product": "trunk", "walkOut": "walk_booty", "walkBack": "walk_tool2"},
    //                             {"kind": "plant", "workCycle": 12, ...}]}]}
    // `house` is a houses.json key, at most one plan per house. All lists are optional. `consumes` is what a
    // cycle takes from the house's input, `produces` the wares it makes (each ResProductionX times, from
    // houses.dat). A house step plays the houses.dat animation `action` ("work1".."work5") for
    // round(frames * repeat) ticks inside the house; `repeat` is a positive integer or decimal (at most 3
    // fraction digits, at most 255). A `houseSteps` element may also be {"group": [step, ...], "times": n},
    // unrolled in place; the unrolled list holds at most kMaxHouseSteps steps. A field work is done by the
    // worker outside: `workCycle` repeats of its work animation, `beforeEffect` ticks of waiting before the
    // effect (default 1), `afterWorkDelay` ticks after it, and an optional `product` ware it brings home.
    // `kind` is one of "chop", "plant", "stone", "fish", "cornCut", "cornSow", "wine" (ADR-0019 §6). The
    // hand layer over the walk ("walk_arm".."walk_booty2") is `walkOut` on the way out (default "walk_arm"),
    // `walkBack` on the way back with the product and `walkBackEmpty` without it (both default `walkOut`).
    // Instead of `workCycle` and `workAnimation` a field work may list 1..4 `workPhases` played in order:
    // {"animation": "work1", "ticks": 13} or {"animation": "work2", "cycles": 10} (cycles x frames).
    // `fieldRange` (at least 1, required with `fieldWork`) is how far from the entrance, in tiles, the worker
    // looks for field work.
    // A mine has `oreArea` instead of field work: {"ore": "coal", "left": 4, "top": 5, "right": 5,
    // "bottom": 2}. Each cycle its miner picks an ore tile of that kind inside the rect around the tile below
    // the entrance, `left`..`bottom` tiles out (inclusive, 0..31), and works in the house
    // (economy-g3-deposits.md DP:18-29). `ore` is "coal", "iron" or "gold"; `oreArea` excludes `fieldWork`.
    // `"beasts": true` marks a house that breeds beasts (swine farm, stables); it needs `produces` and
    // excludes `recipes`, `fieldWork` and `oreArea`. A house that works to orders (houses.json `orders`) has
    // `recipes` instead of `consumes` and `produces`:
    //   "recipes": [{"ware": "sword", "consumes": [{"ware": "iron", "count": 1}, ...]}, ...]
    // one per output, each what one cycle making that ware takes (economy-g3-production.md C5).

    // Append-only: sim's saved FieldAction follows this order.
    enum class FieldWorkKind : std::uint8_t { Chop, Plant, Stone, Fish, CornCut, CornSow, Wine };

    struct WorkConsume {
        std::string ware; // ware key
        std::uint8_t count = 1;
    };

    // An exact positive fraction, reduced: "repeat": 0.25 is 1/4, so no float reaches the sim (ADR-0019 §2).
    struct StepRepeat {
        std::uint32_t numerator = 1;
        std::uint32_t denominator = 1;

        friend bool operator==(const StepRepeat&, const StepRepeat&) = default;
    };

    struct WorkHouseStep {
        HouseAction action = HouseAction::Work1; // Work1..Work5
        StepRepeat repeat{};
    };

    // KaM Remake MAX_WORKPLAN: the most house steps one plan holds once its groups are unrolled.
    inline constexpr std::size_t kMaxHouseSteps = 24;

    // One animation a field work plays in sequence: `ticks` fixed, or `cycles` times the animation's frame
    // count in the facing direction (at least 1 frame). Exactly one of them is non-zero.
    struct FieldWorkPhase {
        UnitAction animation = UnitAction::Work; // Work, Work1 or Work2
        std::uint16_t ticks = 0;
        std::uint16_t cycles = 0;

        friend bool operator==(const FieldWorkPhase&, const FieldWorkPhase&) = default;
    };

    inline constexpr std::size_t kMaxFieldWorkPhases = 4;

    struct FieldWorkPlan {
        FieldWorkKind kind = FieldWorkKind::Chop;
        std::uint8_t workCycle = 0;
        std::uint8_t beforeEffect = 1;
        std::uint8_t afterWorkDelay = 0;
        std::string product{};                    // ware key; empty: brings nothing home
        UnitAction walkOut = UnitAction::WalkArm; // hand layers, WalkArm..WalkBooty2
        UnitAction walkBack = UnitAction::WalkArm;
        UnitAction walkBackEmpty = UnitAction::WalkArm;
        // Back from a target that turned into another kind on arrival (a corn cut on a bare field sows).
        UnitAction walkBackRetarget = UnitAction::WalkArm;
        UnitAction workAnimation = UnitAction::Work; // Work, Work1 or Work2; its frames time a work cycle
        std::vector<FieldWorkPhase> workPhases{};    // empty: one phase {workAnimation, workCycle cycles}
    };

    struct WorkRecipe {
        std::string ware; // the product's ware key
        std::vector<WorkConsume> consumes{};
    };

    // The tiles a mine's miner picks from, as distances from the tile below the entrance.
    struct OreArea {
        DepositResource ore = DepositResource::Coal;
        std::uint8_t left = 0;
        std::uint8_t top = 0;
        std::uint8_t right = 0;
        std::uint8_t bottom = 0;
    };

    struct HouseWorkPlan {
        std::string house; // houses.json key
        std::vector<WorkConsume> consumes{};
        std::vector<std::string> produces{}; // ware keys
        std::vector<WorkRecipe> recipes{};
        std::vector<WorkHouseStep> houseSteps{};
        std::vector<FieldWorkPlan> fieldWork{};
        std::uint8_t fieldRange = 0; // tiles; 0 only without field work
        std::optional<OreArea> oreArea{};
        bool beasts =
            false; // the house breeds beasts: its product is a beast, made only when one is released
    };

    struct WorkPlanTable {
        std::vector<HouseWorkPlan> plans; // file order

        // The plan of the house with this key; nullptr when it has none.
        [[nodiscard]] const HouseWorkPlan* find(std::string_view house) const noexcept;
    };

    struct WorkPlansResult {
        WorkPlanTable table; // meaningful only when ok()
        JsonError error;

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    [[nodiscard]] WorkPlansResult parseWorkPlans(std::string_view json);

    // Reads `path` from disk and parses it; the error's `file` is set to the path.
    [[nodiscard]] WorkPlansResult readWorkPlans(const std::filesystem::path& path);

    // Checks the keys the plans hold: every house is in `houses` and every ware in `wares`. Returns the first
    // problem, empty when there is none.
    [[nodiscard]] std::string checkWorkPlanReferences(const WorkPlanTable& plans,
                                                      const HouseTypeTable& houses, const WareTable& wares);

    // A house type's economy numbers in one place: houses.json joined with its houses.dat record (with the
    // `overrides` applied) and its work plan, keys resolved to ids.
    struct WareAmount {
        std::uint8_t ware = 0; // ware id
        std::uint8_t count = 0;
    };

    struct FieldWork {
        FieldWorkKind kind = FieldWorkKind::Chop;
        std::uint8_t beforeEffect = 1;
        std::uint8_t afterWorkDelay = 0;
        std::optional<std::uint8_t> product; // ware id
        UnitAction walkOut = UnitAction::WalkArm;
        UnitAction walkBack = UnitAction::WalkArm;
        UnitAction walkBackEmpty = UnitAction::WalkArm;
        UnitAction walkBackRetarget = UnitAction::WalkArm;
        std::vector<FieldWorkPhase> phases{}; // never empty; the work's animations in order
    };

    // A work animation step that plays a house work sound (sound/house_work.json): `step` is the animation
    // step mod workFrames[work] as Remake's MakeSound reads it, before the tick's increment.
    struct HouseSoundStep {
        HouseAction work = HouseAction::Work1;
        std::uint8_t step = 0;
    };

    struct HouseEconomy {
        HouseBuildCost cost{};
        std::int8_t resProduction = 0;      // wares per `produces` entry and cycle
        std::int16_t workerRest = 0;        // in units of 10 ticks
        std::optional<std::uint8_t> worker; // unit type id; none without a worker post
        // Unit type id of a house's `worker` without a worker post: any number of them live there (a
        // barracks' recruits).
        std::optional<std::uint8_t> resident;
        std::vector<std::uint8_t> inputs; // ware ids, houses.dat slot order
        std::vector<std::uint8_t> outputs;
        std::array<std::uint8_t, 5> workFrames{}; // houses.dat Work1..Work5 frame counts
        std::vector<WareAmount> consumes;         // per cycle
        std::vector<std::uint8_t> produces;       // ware ids, each made resProduction times
        // An order house's inputs per cycle by output slot: recipes[s] makes outputs[s], resProduction times.
        // Empty for the other houses, which use `consumes` and `produces`.
        std::vector<std::vector<WareAmount>> recipes;
        std::vector<WorkHouseStep> houseSteps;
        std::vector<HouseSoundStep> soundSteps; // filled by loadSimData from sound/house_work.json
        std::vector<FieldWork> fieldWork;
        std::uint8_t fieldRange = 0; // tiles from the entrance
        std::optional<OreArea> oreArea;
        bool beasts = false; // see HouseWorkPlan::beasts
    };

    struct HouseEconomyResult {
        std::vector<HouseEconomy> houses; // indexed by house type id; meaningful only when ok()
        std::string error;

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    // Fails on the first house with neither a cost in houses.json nor a houses.dat record (the other numbers
    // stay zero without a record), on a key that is not in `wares` or `units`, on a plan that consumes a ware
    // outside the house's inputs or makes one outside its outputs, on an order house without exactly one
    // recipe per output or with a flat `consumes` or `produces`, and on recipes in any other house.
    [[nodiscard]] HouseEconomyResult houseEconomyTable(const HouseTypeTable& houses, const HouseDatFile& file,
                                                       const WareTable& wares, const UnitTypeTable& units,
                                                       const WorkPlanTable& plans);

}
