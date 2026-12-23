#pragma once

#include <kr/content/map_meta.hpp>
#include <kr/data/ai_setup.hpp>
#include <kr/data/color.hpp>
#include <kr/data/deposit_table.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/kam_tiles.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/map_file.hpp>
#include <kr/data/map_object_rules.hpp>
#include <kr/data/mission_events.hpp>
#include <kr/data/mission_script.hpp>
#include <kr/data/mission_unlocks.hpp>
#include <kr/data/palette.hpp>
#include <kr/data/saved_terrain_look.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/terrain_transitions.hpp>
#include <kr/data/ware_types.hpp>
#include <kr/sim/event_state.hpp>
#include <kr/sim/house.hpp>
#include <kr/sim/passability.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/unit.hpp>
#include <kr/sim/world.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace kr::content {

    // KaM Remake MAX_HANDS: player numbers a mission may use (SET_CURR_PLAYER 0..26).
    inline constexpr std::size_t kMaxPlayers = sim::kMaxPlayers;

    // Per hand, the classic AI settings of a SET_AI_PLAYER hand (readAiSetups); empty for any other hand.
    using MissionAiSetups = std::array<std::optional<data::AiSetup>, kMaxPlayers>;

    // A finished house a mission placed, for sim::World::insertBuiltHouse (ADR-0007 point 3).
    struct MissionHouse {
        std::uint8_t type = 0;  // data::HouseTypeDefinition::id
        std::uint8_t owner = 0; // player
        std::int32_t x = 0;     // house position in 0-based tiles (sim::House)
        std::int32_t y = 0;
        // By ware id: what ADD_WARE / ADD_WARE_TO_SECOND gave this storehouse, for World::addStoreWares.
        std::array<std::uint16_t, sim::kWareCount> stock{};
        // By ware id: what ADD_WARE_TO_LAST put into a recipe house's input and output slots, already
        // clamped as KaM Remake does (input 5 per slot, output topped up to 5), for World::addInputWares
        // and addOutputWares.
        std::array<std::uint16_t, sim::kWareCount> input{};
        std::array<std::uint16_t, sim::kWareCount> output{};
        std::uint8_t recruits = 0; // ADD_UNIT_TO_LAST recruits inside a barracks, for World::placeRecruit
        bool repair = false;       // SET_HOUSE_REPAIR_MODE
        // Hit points lost at mission start, 0 up to the type's maximum health - 1.
        std::uint16_t damage = 0;
        // Other than Delivery only for a type that accepts wares.
        sim::DeliveryMode deliveryMode = sim::DeliveryMode::Delivery;
        // Only for a type with data::HouseTypeDefinition::closableForWorker.
        bool closedForWorker = false;
        // A barracks' flag point, a tile of the map; empty: none, as is the tile below the entrance.
        std::optional<sim::TilePos> rallyPoint{};

        friend bool operator==(const MissionHouse&, const MissionHouse&) = default;
    };

    // A unit a mission placed outside any group, for sim::World::insertUnit (ADR-0008 point 4).
    struct MissionUnit {
        std::uint32_t command = 0; // index of the creating command in the script: the file order
        sim::UnitType type{};
        std::uint8_t owner = 0; // player, or sim::kNatureOwner for animals
        sim::TilePos tile;
        sim::Direction direction = sim::Direction::S;
        std::int32_t condition = 0;
        // Fish only: fish in the shoal (SET_UNIT's fourth parameter 1..255, else 10); 0 for other types.
        std::uint8_t fishCount = 0;

        friend bool operator==(const MissionUnit&, const MissionUnit&) = default;
    };

    // A warrior group a mission placed, for sim::World::insertGroup; members[0] carries the flag.
    struct MissionGroup {
        std::uint32_t command = 0; // as MissionUnit::command
        std::uint8_t owner = 0;
        sim::Direction direction = sim::Direction::S;
        std::uint8_t unitsPerRow = 1; // the script's value clamped to 1..members
        std::vector<sim::World::MemberPlacement> members;
    };

    // A SEND_GROUP march order for sim::World::orderGroupWalk at mission start (ADR-0009 point 6).
    struct MissionGroupOrder {
        std::size_t group = 0; // index into OriginalMap::groups: the last SET_GROUP before the command
        sim::TilePos tile;
        std::optional<sim::Direction> direction; // none: -1 in the script, the group keeps its facing

        friend bool operator==(const MissionGroupOrder&, const MissionGroupOrder&) = default;
    };

    // A SET_ALLIANCE for sim::World::setAlliance: how `hand` (the current player) sees `other`.
    struct MissionAlliance {
        std::uint8_t hand = 0;
        std::uint8_t other = 0;
        sim::Alliance alliance = sim::Alliance::Enemy;

        friend bool operator==(const MissionAlliance&, const MissionAlliance&) = default;
    };

    // A !CLEAR_UP x y r of `hand`, the current player (fog-of-war.md "Mission data"): explores the disc of
    // radius `radius` around vertex (x + 1, y + 1), or the whole map when x is 255 (`all`, the rest unused).
    struct MissionClearUp {
        std::uint8_t hand = 0;
        bool all = false;
        sim::TilePos at;
        std::int32_t radius = 0;

        friend bool operator==(const MissionClearUp&, const MissionClearUp&) = default;
    };

    // An ADD_GOAL (Victory) or ADD_LOST_GOAL (Survive) of `hand`, the current player (mission-goals-end.md,
    // "Goals in the file"): the Remake condition number (3, 4, 6, 7 or 8; the others are dropped when parsed)
    // and the target hand it asks about. Whether the target is an enabled hand and what the condition means
    // is decided when the goal is resolved into a sim::Goal, not here.
    enum class MissionGoalKind : std::uint8_t { Victory, Survive };

    struct MissionGoal {
        std::uint8_t hand = 0;
        MissionGoalKind kind = MissionGoalKind::Victory;
        std::uint8_t condition = 0;
        std::uint8_t target = 0;

        friend bool operator==(const MissionGoal&, const MissionGoal&) = default;
    };

    // The default goals a played map gets on top of its own (mission-goals-end.md "Default goals"): none, or
    // for a building / fighting mission a survive goal on each hand and a victory goal per enemy hand.
    enum class DefaultGoals : std::uint8_t { None, Build, Fight };

    // A BLOCK_HOUSE, RELEASE_HOUSE or RELEASE_ALL_HOUSES for sim::World::setHouseLock / releaseAllHouses:
    // the lock mode of house `type` for `hand`; `all` ignores `type` and grants every type.
    struct MissionHouseLock {
        std::uint8_t hand = 0;
        std::uint8_t type = 0;
        sim::HouseLock mode = sim::HouseLock::Default;
        bool all = false;

        friend bool operator==(const MissionHouseLock&, const MissionHouseLock&) = default;
    };

    // A unit lock of `hand` for sim::World::setUnitLock, `type` a unit type id of a citizen or warrior. With
    // `townHall` it is sim::World::setTownHallMilitiaLock instead, and `type` is the militia.
    struct MissionUnitLock {
        std::uint8_t hand = 0;
        std::uint8_t type = 0;
        bool townHall = false;

        friend bool operator==(const MissionUnitLock&, const MissionUnitLock&) = default;
    };

    // A ware `hand` may not trade, for sim::World::setTradeLock.
    struct MissionTradeLock {
        std::uint8_t hand = 0;
        std::uint8_t ware = 0;

        friend bool operator==(const MissionTradeLock&, const MissionTradeLock&) = default;
    };

    // An unlock rule for sim::World::setUnlockRule (ADR-0026): completing a house of type `when` of `hand`
    // sets the lock of house type `type` to `mode`. Types are house type ids, not script ids.
    struct MissionUnlockRule {
        std::uint8_t hand = 0;
        std::uint8_t when = 0;
        std::uint8_t type = 0;
        sim::HouseLock mode = sim::HouseLock::Granted;

        friend bool operator==(const MissionUnlockRule&, const MissionUnlockRule&) = default;
    };

    // A field a mission laid that is still a field after its houses and roads, for
    // sim::World::insertMissionField; `stage` indexes its kind's table of data::FieldStages.
    struct MissionField {
        sim::TilePos tile;
        sim::FieldKind kind = sim::FieldKind::Corn;
        std::uint8_t stage = 0;

        friend bool operator==(const MissionField&, const MissionField&) = default;
    };

    // A KaM / KaM Remake map turned into game state (ADR-0006, point 9): the simulation terrain plus the look
    // saved in the file, which belongs to the presentation side and goes to render. With a mission, also its
    // houses (their tiles are not locked yet: World::insertBuiltHouse does that), units, groups and the
    // player colours; without one, none of them and all colours black (the caller has the defaults).
    struct OriginalMap {
        sim::Terrain terrain;
        data::SavedTerrainLook look;
        std::vector<MissionHouse> houses;                 // in mission order
        std::array<data::Rgb8, kMaxPlayers> playerColors; // flag colour of each player
        std::vector<MissionUnit> units;                   // in mission order
        std::vector<MissionGroup> groups;                 // in mission order
        std::vector<MissionGroupOrder> groupOrders;       // in mission order
        std::vector<MissionAlliance> alliances;           // in mission order; a later one wins
        std::vector<MissionHouseLock> houseLocks;         // in mission order; a later one wins
        std::vector<MissionUnitLock> unitLocks = {};      // in mission order
        std::vector<MissionTradeLock> tradeLocks = {};    // in mission order
        std::vector<MissionField> fields = {};            // row-major by tile, one per tile
        // The rules of the campaign missions' unlock file (loadMapFile), in file order; its start locks
        // replace its hands' houseLocks (ADR-0026). Rules whose house script id names no type are dropped.
        std::vector<MissionUnlockRule> unlockRules = {};
        std::vector<MissionGoal> goals = {};       // ADD_GOAL and ADD_LOST_GOAL, in mission order
        std::vector<MissionClearUp> clearUps = {}; // in mission order
        // CENTER_SCREEN per hand: the tile the hand's camera opens on (KaM Remake's CenterScreen, the script
        // point as a 0-based tile); empty without the command or with a point off the map. The last command
        // of a hand wins.
        std::array<std::optional<sim::TilePos>, kMaxPlayers> centerScreens = {};
        DefaultGoals defaultGoals = DefaultGoals::None; // set by assembleMatch from the map's flags
        // A fighting mission (the request's flag or SET_TACTIC, set by assembleMatch): the charts sample
        // every 30 ticks instead of 150 (ADR-0025 G6).
        bool fightMode = false;
        // The mission's events file (loadMapFile) or a scenario's, in file order (ADR-0031); buildWorld turns
        // its group tiles into the ids populateWorld gives.
        data::MissionEvents events = {};
        // The mission's computer players (ADR-0030): buildWorld makes their hands HandController::Ai.
        MissionAiSetups aiSetups = {};
    };

    // Empty when every group tile of `file`'s actions is a member tile of one of `groups`, else the reason.
    // A tile that names no group is a load error, as the events were made from the same mission.
    [[nodiscard]] std::string checkEventGroups(const data::MissionEvents& file,
                                               std::span<const MissionGroup> groups);

    // Empty when every house key and unit key of the conditions resolves (house keys of `houses`, unit keys
    // "any_warrior" and "any_serf" through `units`), else the reason. An unresolved key is a load error.
    [[nodiscard]] std::string checkEventConditions(const data::MissionEvents& file,
                                                   const data::HouseTypeTable& houses,
                                                   const data::UnitTypeTable& units);

    // The rules of a parsed events file as World takes them: the `when` tree node for node with its keys as
    // type masks, and an action's group tile becomes the id of the first of `groups` with a member on it
    // (`groupIds`, one per entry of `groups`, as PopulatedIds::groups); an empty id where there is none,
    // which World skips.
    [[nodiscard]] std::vector<sim::MissionEvent>
    toSimEvents(const data::MissionEvents& file, std::span<const MissionGroup> groups,
                std::span<const sim::EntityId<sim::Group>> groupIds, const data::HouseTypeTable& houses,
                const data::UnitTypeTable& units);

    // What a mission script laid on the map, for diagnostics.
    struct MissionTerrainStats {
        std::size_t roads = 0;          // SET_STREET / SET_STOCK road tiles inside the map, repeats included
        std::size_t fields = 0;         // SET_FIELD* / SET_WINEFIELD* commands on tiles of the map
        std::size_t houses = 0;         // SET_HOUSE / SET_STOCK houses placed
        std::size_t housesRejected = 0; // SET_HOUSE commands KaM Remake refuses (also in `warnings`)
        std::size_t housesRejectedByUnits = 0; // of those, refused only because a unit stands on the plan
        std::size_t units = 0;                 // units placed, group members and animals included
        std::size_t animals = 0;               // of those, animals
        std::size_t groups = 0;                // warrior groups with at least one member
        std::size_t unitsRejected = 0;         // units that found no free tile and were left out
        std::vector<std::string> warnings;     // KaM Remake's minor mission errors; the mission still loads
    };

    struct OriginalMapResult {
        std::optional<OriginalMap> map;
        std::string error; // empty on success
        MissionTerrainStats mission;
        // Set for a map of the project's own format only (loadMapFile).
        std::optional<MapMeta> meta = {};

        [[nodiscard]] bool ok() const noexcept { return map.has_value(); }
    };

    // The import's height scaling is sim's, which the dig's flatten shares.
    using sim::scaleMapHeight;

    // The file's X x Y vertices become (X - 1) x (Y - 1) tiles. Vertex kinds come from the ADDN chunk; a map
    // without it is an error until the tile -> kind generation exists. The saved look's kind snapshot is the
    // vertex kinds the terrain starts with, so a tile keeps its file look until one of its corners changes.
    // Tile (x, y) gets the map object and the overlay (neutral roads, dig stages) of record (x, y); ids above
    // 255 (undefined in KaM Remake) become none. The terrain's ground and target equal its kinds and
    // heights, as the map has no deposits.
    // Many KaM Remake maps number the kinds from SnowOnGrass on one lower than sim::TerrainKind. With
    // `tiles` (KaM Remake tiles.json, indexed by tile id) such a vertex of a Remake-format map gets the
    // next kind when the pictures of the tiles around it show that one and not the file's, or, where no tile
    // shows either, when most decided neighbours of the same file kind did. A vertex the file gives no kind
    // (Custom) gets the kind most pictures around it show, and stays Custom where none shows any.
    // Deterministic. An empty `tiles` takes the file's kinds as they are.
    [[nodiscard]] OriginalMapResult loadOriginalMap(const data::MapFile& map,
                                                    const data::TerrainTransitions& transitions,
                                                    std::span<const data::TileDefinition> tiles = {});

    // Game rules a mission needs to change the terrain, all read from data files.
    struct MissionTerrainRules {
        const data::MapObjectRuleTable& objects;     // map_objects.json: KillByRoad, field stages
        const data::TerrainKindTable& kinds;         // terrain_kinds.json: factorable kinds, base tiles
        std::span<const data::TileDefinition> tiles; // KaM Remake tiles.json: corner kinds, corn / wine tiles
        std::span<const data::MapElement> elements;  // KaM Remake mapelem.dat: WineOrCorn objects
        const data::HouseTypeTable& houses;          // houses.json: plans, mines
        std::span<const data::Rgb8> playerColors;    // player_colors.json: colours before the mission's
        const data::Palette* palette;                // pal0.bbm for SET_MAP_COLOR; null = not available
        // units.json with unit.dat (sim::makeUnitDefinitions); null = unit and group commands are ignored.
        const sim::UnitDefinitions* units;
        // deposits.json: original tile id -> deposit byte; null = the map gets no deposits.
        const data::DepositTable* deposits = nullptr;
        // <dataDir>/unlocks: loadMapFile() looks for <campaign folder>/<map name>.unlock.json here
        // (ADR-0026); empty = no unlock files.
        std::filesystem::path unlocksDir = {};
        // <dataDir>/events: loadMapFile() looks for <campaign folder>/<map name>.events.json here
        // (ADR-0031); empty = no events files.
        std::filesystem::path eventsDir = {};
        // wares.json: which wares are arms, for ADD_WEAPON and a barracks' ADD_WARE_TO_LAST; null = none are.
        const data::WareTable* wares = nullptr;
        // The hands the match plays (a lobby start, KaM Remake's playerEnabled); none = every hand. A
        // SET_CURR_PLAYER of a disabled hand makes no player current, so its block places nothing but
        // animals, and a SET_ALLIANCE, ADD_GOAL or ADD_LOST_GOAL naming one is dropped.
        std::optional<std::array<bool, kMaxPlayers>> enabledHands = {};
    };

    // The same, then what `mission` (the map's .dat) lays on the terrain at mission start, as KaM Remake does
    // (tile-overlays.md, house-placement.md): fields (SET_FIELD, SET_WINEFIELD and their _STAGED forms)
    // replace the saved look's base tile and set the crop object; houses (SET_HOUSE if KaM Remake accepts
    // the place, SET_STOCK always) get a road at the entrance, clear the objects under them and flatten
    // their plan; roads (SET_STREET, three tiles below SET_STOCK) become Road overlays, remove WineOrCorn
    // objects and the objects marked KillByRoad, and flatten the terrain under them without moving vertices
    // of houses. SET_MAP_COLOR / SET_RGB_COLOR set the current player's colour. Other commands are ignored,
    // and so are coordinates outside the map. Tiles the tile definitions do not cover count as neither field
    // nor any terrain kind. Every other tile gets the passability base override of its final base tile
    // (sim::Terrain::tileBaseAt); the overload without a mission has no tile definitions and sets none.
    // Units, groups and animals (SET_UNIT, SET_GROUP, SET_UNIT_BY_STOCK, SET_UNIT_FOOD, SET_GROUP_FOOD) are
    // placed in the same pass, in file order, as KaM Remake does (ADR-0008 point 4): a unit placed earlier
    // makes a later SET_HOUSE on its tile fail, a later unit steps aside from an earlier house. SEND_GROUP
    // x y dir (dir 0..7, or -1 to keep the facing) becomes a march order of the last SET_GROUP's group to
    // tile (x, y), which populateWorld() gives; it is skipped with a warning without such a group, on the
    // vertex row or column past the last tile, or with another dir. SET_ALLIANCE p v sets how the current
    // player sees player p, one side only: Ally for v 1, Enemy for any other or no v (combat-alliances.md
    // §1); it is skipped for p the current player itself or out of 0..kMaxPlayers - 1. ADD_WARE w n and
    // ADD_WARE_TO_SECOND w n add n of ware id w to the current player's first / second storehouse placed so
    // far (economy-store.md 1.9): a negative or missing n, or one over 65535, is 65535, and the stock
    // saturates at 65535; without that storehouse or with w outside the wares the command is skipped.
    // Every tile without transition layers whose final base tile is in rules.deposits gets that deposit
    // (sim::Terrain::depositAt); a layered tile gets none (economy-g3-production.md D1). Last, the terrain's
    // ground and target are set from the resulting surface and deposits (sim::deriveGround).
    [[nodiscard]] OriginalMapResult loadOriginalMap(const data::MapFile& map,
                                                    const data::TerrainTransitions& transitions,
                                                    const data::MissionScript& mission,
                                                    const MissionTerrainRules& rules);

    // What populateWorld() could not insert; all zero for a map loaded by loadOriginalMap, unless its
    // SET_STOCK houses lie off the map or on another house's tiles.
    struct PopulateFailures {
        std::size_t houses = 0;
        std::size_t fields = 0;
        std::size_t units = 0;
        std::size_t groups = 0;
        std::size_t groupOrders = 0; // SEND_GROUP orders of a group not inserted, or refused

        friend bool operator==(const PopulateFailures&, const PopulateFailures&) = default;
    };

    // The entities populateWorld() made, one per entry of the map's list of the same name and in its order;
    // an id is empty where the insertion failed. For callers that must find a placed entity again.
    struct PopulatedIds {
        std::vector<sim::EntityId<sim::House>> houses;
        std::vector<sim::EntityId<sim::Unit>> units;
        std::vector<sim::EntityId<sim::Group>> groups;
    };

    // Gives the finished house `id`, just inserted for `house`, its damage, delivery mode, closed state and
    // flag point. A value the house's type has no use for is dropped, and damage stops 1 short of
    // destroying the house.
    void applyHouseStart(sim::World& world, sim::EntityId<sim::House> id, const MissionHouse& house);

    struct InsertedHouse {
        sim::EntityId<sim::House> id;     // empty when the world refused the house
        std::int32_t missingRecruits = 0; // recruits the barracks could not hold
    };

    // Inserts `house` finished, with its repair setting, start values (applyHouseStart), stock, input and
    // output wares and recruits. Wares the house type cannot hold are dropped. The plan is not checked
    // beyond what World::insertBuiltHouse does: the caller makes sure its tiles are on the map and free.
    InsertedHouse insertMissionHouse(sim::World& world, const MissionHouse& house);

    // Sets the map's alliances in `world` (World::setAlliance), then inserts its houses with their start
    // values (applyHouseStart), stock
    // (World::addStoreWares), input and output wares (addInputWares, addOutputWares) and recruits
    // (placeRecruit; one the barracks cannot hold counts in PopulateFailures::units), skipping one with a
    // plan tile off the map or already locked, then its fields (World::insertMissionField), then its units
    // and groups interleaved in mission order, so unit slots follow the order KaM Remake creates them in.
    // Then gives the SEND_GROUP orders in mission order (World::orderGroupWalk, OrderSource::Mission) as KaM
    // Remake's PostLoadMission does: before the first tick, so the members start marching in tick 1. `ids`,
    // if given, is overwritten with what was inserted.
    PopulateFailures populateWorld(sim::World& world, const OriginalMap& map, PopulatedIds* ids = nullptr);

    // The map file at `mapPath` with its mission, as the game starts it (--map): the mission script is the
    // .dat of the same name next to the map, laid on with `rules`. Without that file, with one that cannot be
    // read or without rules (null) the map loads without its mission and `missionNote` says why; otherwise
    // the note is empty. A map file that cannot be read or converted is an error.
    // A .krmap file (the project's own format, kr_map.hpp) holds its mission itself: it loads whole with
    // `meta` set and an empty note, or is an error; it needs `rules` with units and wares, reads no file but
    // its own pair and ignores rules.enabledHands.
    [[nodiscard]] OriginalMapResult loadMapFile(const std::filesystem::path& mapPath,
                                                const data::TerrainTransitions& transitions,
                                                const MissionTerrainRules* rules, std::string& missionNote);

}
