#pragma once

#include <kr/data/house_dat.hpp>
#include <kr/data/json.hpp>
#include <kr/data/stats_slot.hpp>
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

    // House types (assets_src/houses/houses.json, ADR-0007 pkt 1): the data KaM Remake hard-codes instead of
    // reading it from houses.dat.
    //
    // File format, one type per line:
    //   {"houses": [{"id": 0, "key": "sawmill", "scriptId": 0, "plan": ["0000", "0000", "1111", "1211"]},
    //               {"id": 4, "key": "iron_mine", "scriptId": 4, "plan": [...], "mine": "iron"}, ...]}
    // `id` is the house type saved in game state, so it never changes once given: ids are unique and cover
    // 0..N-1, in any file order.
    // `plan` is KaM Remake's PlanYX, rows from the top: 0 = not part of the house, 1 = house tile, 2 = house
    // tile with the entrance, exactly one and always in the bottom row. `mine` is optional.
    // `hiddenActions` (optional) lists houses.dat animations KaM Remake never plays for the type although the
    // record has frames, by HouseAction name in snake_case ("flag3", "work1", "smoke", "fire8"), each once.
    // `woodCost` and `stoneCost` (optional, both or neither, 0..255) are the build cost of a type that has no
    // houses.dat record (the marketplace); the other types take it from their record.
    // `inputs` and `outputs` (optional, up to kHouseWareSlots each) are the ware keys (wares.json) the house
    // consumes and produces, in houses.dat's slot order; `worker` (optional) is the unit key (units.json) of
    // its worker. They are the same numbers houses.dat holds, written by key. `accepts` (optional) is a
    // house that takes wares without a recipe: "any" (the store) or "arms" (the barracks, the arms group of
    // wares.json); it is not a ware, so `inputs` holds only real wares. `overrides` (optional) lists the
    // houses.dat values KaM Remake patches in code: "resProduction" and "workerRest". `workerPost` (optional,
    // default true) false: no unit becomes the house's worker although houses.dat names one (KaM Remake's
    // barracks takes its recruits without a worker post, FindHome). `orders` (optional, default false) true:
    // the house makes its outputs only to the player's ware orders (ADR-0019 §5). `outputSumLimit` (optional,
    // default false) true: the house does not look for work while its output slots hold 5 wares together
    // (economy-g3-production.md C7). `market` (optional, default false) true: the house trades wares at the
    // market ratios (economy-g5-market-panel.md M5..M9); it takes no "accepts". scarceOffer (optional,
    // default false) true: the house bids like an "orders" house in the scarce-offer case (R6). eastAnimSet
    // (optional, 0 or 1) the houses.dat beast animation set the house draws; absent: no beasts. `statsSlot`
    // (optional) is [row, position], the house's place on the statistics page; absent: not on it.
    // `maxBuilders` (required, 1..255) is how many builders may work on the type's construction site at once
    // (ADR-0018 §2). `releasedBy` (optional) is the key of the house type whose completion unlocks this one
    // for building (the build tree); absent: a start type, available at once. The tree must be acyclic and
    // every type reachable from a start type.
    // `trains` (optional, not empty) lists the citizen unit keys a school trains in UI order and goes with
    // `trainPhases`, the ticks of each training phase (1..65535 each); `equips` (optional, not empty) lists
    // the warrior unit keys a barracks equips in UI order. `eaterSlots` (1..6), `mealTicks` (1..65535) and
    // `mealsPerVisit` (1..255) come together with `eaterFacing`, one compass name ("N".."NW") per input in
    // `inputs` order, and make a house an inn.
    // `maxGold` (optional, 0..65535, needs exactly one input) makes a house the town hall: it asks for its
    // input (gold) up to this count, stock and gold en route together, and turns back a delivery past it
    // (economy-g5-townhall-gold.md: Max(5, highest town hall troop gold cost) in KaM Remake).
    // `sight` (optional, top level next to `houses`, 0..255) is the sight radius in tiles of every house
    // type, in place of houses.dat's per-record radius (owner decision: a house sees as its cells plus a
    // ring); absent: houses.dat's radius, market.json's for the marketplace.
    // `unoccupiedText` (optional, 1..65535) is the game text id of the message log's "this house is not
    // occupied" row of the type (KaM Remake's 966..988); absent: the type posts no such row.

    inline constexpr std::size_t kHousePlanSize = 4;
    // The house position is the plan tile at [kHousePlanPositionRow][kHousePlanPositionColumn]; plan tile
    // [row][column] lies at position + (column - 2, row - 3) (house-placement.md §2).
    inline constexpr std::size_t kHousePlanPositionRow = 3;
    inline constexpr std::size_t kHousePlanPositionColumn = 2;
    inline constexpr std::uint8_t kHouseScriptIdCount = 30;  // KaM script ids 0..29
    inline constexpr std::uint8_t kHouseScriptIdUnused = 26; // an empty slot in KaM's id table, not a house

    enum class HousePlanTile : std::uint8_t { None = 0, House = 1, Entrance = 2 };

    // Which deposit every plan tile needs (KaM Remake TileGoodForIronMine/GoldMine). The coal mine has none.
    enum class MineKind : std::uint8_t { None, Iron, Gold };

    using HousePlan = std::array<std::array<HousePlanTile, kHousePlanSize>, kHousePlanSize>; // [row][column]

    struct HouseBuildCost {
        std::uint8_t wood = 0;
        std::uint8_t stone = 0;
    };

    // Wares a house takes without listing them in `inputs`.
    enum class HouseAccepts : std::uint8_t { None, Any, Arms };

    // houses.dat values KaM Remake replaces in code; nullopt keeps the record's value.
    struct HouseDatOverrides {
        std::optional<std::int8_t> resProduction;
        std::optional<std::int16_t> workerRest;
    };

    // The most units an inn seats at once: the sim keeps a fixed slot array per house (ADR-0020 §9).
    inline constexpr std::uint8_t kMaxInnEaterSlots = 6;

    // The inn's eating rules (economy-g4-people.md I5..I7); the eating order is its `inputs` order.
    struct HouseInnRules {
        std::uint8_t eaterSlots = 0;    // units eating at once
        std::uint16_t mealTicks = 0;    // ticks of one meal
        std::uint8_t mealsPerVisit = 0; // meals a unit eats before it leaves
        // Base facing of an eater per input, parallel to `inputs`; the second row of slots faces the next
        // direction clockwise (economy-g4-people.md I11).
        std::vector<UnitDirection> eaterFacing{};
    };

    struct HouseTypeDefinition {
        std::uint8_t id = 0;       // index into HouseTypeTable::types
        std::string key;           // snake_case, e.g. "swine_farm"
        std::uint8_t scriptId = 0; // 0-based id in KaM mission scripts and houses.dat
        std::uint16_t guiIcon =
            0; // GUI sprite of the house's logo in its panel; 0: none (optional in the file)
        std::uint16_t unoccupiedText = 0; // game text id of the "not occupied" message; 0: none
        HousePlan plan{};
        MineKind mine = MineKind::None;
        std::uint32_t hiddenActions = 0;                   // bit 1 << HouseAction
        std::optional<HouseBuildCost> cost = std::nullopt; // only for a type without a houses.dat record
        std::vector<std::string> inputs{};                 // ware keys, houses.dat slot order
        std::vector<std::string> outputs{};                // ware keys, houses.dat slot order
        std::string worker{};                              // unit key; empty: the house has no worker
        bool workerPost = true;
        bool orders = false;
        bool outputSumLimit = false;
        bool market = false;
        // Counts as a case A house of the scarce-offer bid (R6) though it takes no orders (the iron smithy).
        bool scarceOffer = false;
        // Which houses.dat beast animation set the house draws: 0 the swine farm's, 1 the stables'; none: no
        // beasts.
        std::optional<std::uint8_t> beastAnimSet{};
        std::optional<StatsSlot> statsSlot{}; // its place on the statistics page
        // The player refuses each input ware of the finished house on its own (the armor workshop,
        // economy-g5-market-panel.md D8).
        bool inputToggle = false;
        HouseAccepts accepts = HouseAccepts::None;
        HouseDatOverrides overrides{};
        std::uint8_t maxBuilders = 1; // builders allowed on the construction site at once
        std::optional<std::uint8_t>
            releasedBy{};                  // id of the house type that unlocks this one; none: start type
        std::vector<std::string> trains{}; // school: citizen unit keys it trains, UI order
        std::vector<std::uint16_t> trainPhases{}; // school: ticks of each training phase, in order
        std::vector<std::string> equips{};        // barracks: warrior unit keys it equips, UI order
        std::optional<HouseInnRules> inn{};       // the inn only
        std::optional<std::uint16_t> maxGold{};   // the town hall only
        // Vertex rows above the footprint's top vertex row that the body or site sprite reaches (from the
        // Houses.rxx pivots, checked by a [kam-remake] test): the house is seen while any of them is lit.
        std::uint8_t viewRowsAbove = 0;

        [[nodiscard]] bool hides(HouseAction action) const noexcept {
            return (hiddenActions >> static_cast<std::uint32_t>(action) & 1U) != 0;
        }

        // A type serfs deliver wares to (store, barracks, market, a type with inputs): the one whose
        // finished house has a delivery mode (economy-g5-market-panel.md D1).
        [[nodiscard]] bool acceptsWares() const noexcept {
            return accepts != HouseAccepts::None || market || !inputs.empty();
        }

        // A house with a worker's post that the player can close to its worker; a barracks, whose recruits
        // only reside there, has none.
        [[nodiscard]] bool closableForWorker() const noexcept {
            return !worker.empty() && workerPost && accepts != HouseAccepts::Arms;
        }

        // 0-based column of the entrance in the bottom row.
        [[nodiscard]] std::size_t entranceColumn() const noexcept;

        // Entrance tile = position + (entranceOffsetX(), 0); matches houses.dat's EntranceOffsetX.
        [[nodiscard]] int entranceOffsetX() const noexcept {
            return static_cast<int>(entranceColumn()) - static_cast<int>(kHousePlanPositionColumn);
        }
    };

    struct HouseTypeTable {
        std::vector<HouseTypeDefinition> types; // indexed by id
        std::optional<std::int16_t> sight{};    // every type's sight radius; nullopt: houses.dat's

        // Id of the type with this script id; nullopt when no type has it.
        [[nodiscard]] std::optional<std::size_t> typeOfScriptId(std::uint8_t scriptId) const noexcept;
    };

    struct HouseTypesResult {
        HouseTypeTable table; // meaningful only when ok()
        JsonError error;

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    [[nodiscard]] HouseTypesResult parseHouseTypes(std::string_view json);

    // Reads `path` from disk and parses it; the error's `file` is set to the path.
    [[nodiscard]] HouseTypesResult readHouseTypes(const std::filesystem::path& path);

    // Checks the keys the types hold against other files: every ware of `inputs` and `outputs` is in `wares`
    // and every `worker` and `trains` entry is a citizen type and every `equips` entry a warrior type of
    // `units`. Returns the first problem, empty when there is none.
    [[nodiscard]] std::string checkHouseReferences(const HouseTypeTable& table, const WareTable& wares,
                                                   const UnitTypeTable& units);

    // The build cost of a type: its own `cost`, else its houses.dat record's; zero when it has neither.
    [[nodiscard]] HouseBuildCost houseBuildCost(const HouseTypeDefinition& type, const HouseDatFile& file);

    struct HouseMaxHealthResult {
        std::vector<std::int32_t> maxHealth; // indexed by house type id; meaningful only when ok()
        std::string error;

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    // maxHealth = (woodCost + stoneCost) * healthPerResource of each type (ADR-0011 pkt 13), the cost from
    // the type's `cost` or else its houses.dat record. Fails on the first type with neither or with a
    // maxHealth of 0, which no house may have.
    [[nodiscard]] HouseMaxHealthResult houseMaxHealthTable(const HouseTypeTable& table,
                                                           const HouseDatFile& file,
                                                           std::uint16_t healthPerResource);

}
