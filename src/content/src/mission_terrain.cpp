#include "mission_terrain.hpp"

#include "mission_units.hpp"

#include <kr/content/mine_sites.hpp>
#include <kr/data/goal_sets.hpp>
#include <kr/data/house_footprint.hpp>

#include <algorithm>
#include <array>
#include <cassert>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace kr::content {

    std::uint8_t mineSiteFromCorners(std::array<sim::TerrainKind, 4> corners,
                                     const data::TerrainKindTable& kinds,
                                     std::span<const data::TileDefinition> tiles) {
        const auto isRoadable = [&kinds, tiles](sim::TerrainKind kind) {
            const auto number = static_cast<std::size_t>(kind);
            if (number >= kinds.kinds.size()) {
                return false;
            }
            const std::size_t baseTile = kinds.kinds[number].base.tileId;
            return baseTile < tiles.size() && tiles[baseTile].roadable;
        };
        // The mine is entered from below, so the ground there must take a road.
        if (!isRoadable(corners[2]) || !isRoadable(corners[3])) {
            return 0;
        }
        const auto oreOnTop = [&corners](sim::TerrainKind plain, sim::TerrainKind mount) {
            return (corners[0] == plain || corners[0] == mount) &&
                   (corners[1] == plain || corners[1] == mount);
        };
        return static_cast<std::uint8_t>(
            (oreOnTop(sim::TerrainKind::Iron, sim::TerrainKind::IronMount) ? sim::kMineSiteIron : 0U) |
            (oreOnTop(sim::TerrainKind::Gold, sim::TerrainKind::GoldMount) ? sim::kMineSiteGold : 0U));
    }

}

namespace kr::content::detail {

    namespace {

        constexpr auto kMaxHands = static_cast<std::int32_t>(kMaxPlayers);
        constexpr std::uint8_t kCustomKind = 0;
        constexpr std::uint8_t kStoreScriptId = 11;
        constexpr std::int32_t kNoHouseScriptId = 26; // a hole in KaM Remake HOUSE_ID_TO_TYPE (htNone)
        constexpr std::uint8_t kAllCorners = 0b1111;

        enum class FieldType : std::uint8_t { Corn, Wine };

        // Offsets of a tile's 4 corner vertices; also of the 4 tiles whose NW vertex is one of those corners.
        constexpr std::array<std::array<std::int32_t, 2>, 4> kTileCorners{{{0, 0}, {1, 0}, {0, 1}, {1, 1}}};

        struct TilePos {
            std::int32_t x = 0;
            std::int32_t y = 0;
        };

        struct PlanTile {
            TilePos tile;
            data::HousePlanTile kind = data::HousePlanTile::None;
        };

        constexpr std::uint8_t kindNumber(sim::TerrainKind kind) noexcept {
            return static_cast<std::uint8_t>(kind);
        }

        // The tiles of a house plan at house position `position`, rows from the top, each row from the left
        // (KaM Remake SetHouse order); tiles outside the map included.
        std::vector<PlanTile> planTiles(const data::HousePlan& plan, TilePos position) {
            std::vector<PlanTile> tiles;
            for (std::size_t row = 0; row < data::kHousePlanSize; ++row) {
                for (std::size_t column = 0; column < data::kHousePlanSize; ++column) {
                    if (plan[row][column] == data::HousePlanTile::None) {
                        continue;
                    }
                    const TilePos tile{position.x + static_cast<std::int32_t>(column) -
                                           static_cast<std::int32_t>(data::kHousePlanPositionColumn),
                                       position.y + static_cast<std::int32_t>(row) -
                                           static_cast<std::int32_t>(data::kHousePlanPositionRow)};
                    tiles.push_back({tile, plan[row][column]});
                }
            }
            return tiles;
        }

        // KaM Remake Round(): halves go to the even neighbour. Precondition: numerator >= 0, denominator > 0.
        std::int32_t roundHalfEven(std::int32_t numerator, std::int32_t denominator) noexcept {
            const std::int32_t quotient = numerator / denominator;
            const std::int32_t twiceRemainder = 2 * (numerator % denominator);
            if (twiceRemainder > denominator || (twiceRemainder == denominator && quotient % 2 != 0)) {
                return quotient + 1;
            }
            return quotient;
        }

        class MissionTerrain {
        public:
            MissionTerrain(const MissionTerrainRules& rules, sim::Terrain& terrain,
                           std::span<data::TileLook> looks, std::span<std::uint8_t> heights)
                : m_rules(rules), m_terrain(terrain), m_looks(looks), m_heights(heights),
                  m_houseTiles(looks.size(), 0), m_canElevate(heights.size(), 1),
                  m_fieldTiles(looks.size(), 0),
                  m_units(rules,
                          {.terrain = terrain,
                           .remakeHeights = heights,
                           .houseTiles = m_houseTiles,
                           .looks = looks,
                           .tiles = rules.tiles,
                           .cropField =
                               [this](sim::TilePos t) {
                                   const std::size_t index = m_terrain.tileIndex(t.x, t.y);
                                   return m_fieldTiles[index] != 0 && m_houseTiles[index] == 0;
                               }},
                          m_result.stats) {
                assert(looks.size() == static_cast<std::size_t>(terrain.width()) * terrain.height());
                assert(heights.size() == terrain.heights().size());
                std::copy_n(rules.playerColors.begin(), std::min(rules.playerColors.size(), kMaxPlayers),
                            m_result.playerColors.begin());
                // KaM Remake keeps the base layer's corners when a field drops the layers, so the corners the
                // layers owned have no kind afterwards (TileCornerTerKind gives tkCustom).
                m_baseCorners.reserve(looks.size());
                for (const data::TileLook& look : looks) {
                    std::uint8_t layerCorners = 0;
                    for (const data::TileLayerLook& layer : look.layers) {
                        layerCorners |= layer.kind != kCustomKind ? layer.corners : 0;
                    }
                    m_baseCorners.push_back(static_cast<std::uint8_t>(kAllCorners & ~layerCorners));
                }
            }

            void run(const data::MissionScript& script) {
                for (std::size_t number = 0; number < script.commands.size(); ++number) {
                    apply(script.commands[number], static_cast<std::uint32_t>(number));
                }
                for (std::size_t hand = 0; hand < m_roadsByHand.size(); ++hand) {
                    const std::vector<TilePos>& roads = m_roadsByHand[hand];
                    layRoads(roads, static_cast<std::uint8_t>(hand));
                    for (const TilePos tile : roads) {
                        flatten(tile);
                    }
                }
                keepStandingFields();
                dropUnfitHouses();
                m_units.leaveHouses();
            }

            [[nodiscard]] MissionTerrainResult takeResult() {
                m_result.units = m_units.takeUnits();
                m_result.groups = m_units.takeGroups();
                m_result.groupOrders = m_units.takeGroupOrders();
                m_result.mineSites.reserve(m_looks.size());
                for (std::int32_t y = 0; y < m_terrain.height(); ++y) {
                    for (std::int32_t x = 0; x < m_terrain.width(); ++x) {
                        m_result.mineSites.push_back(static_cast<std::uint8_t>(
                            (isGoodForMine({x, y}, data::MineKind::Iron) ? sim::kMineSiteIron : 0U) |
                            (isGoodForMine({x, y}, data::MineKind::Gold) ? sim::kMineSiteGold : 0U)));
                    }
                }
                return std::move(m_result);
            }

        private:
            const MissionTerrainRules& m_rules;
            sim::Terrain& m_terrain;
            std::span<data::TileLook> m_looks;
            std::span<std::uint8_t> m_heights;
            std::vector<std::uint8_t> m_baseCorners; // per tile: corners the base tile owns
            std::optional<std::int32_t> m_hand;      // SET_CURR_PLAYER; commands before it are ignored
            // Index in m_result.houses of the current player's last house, for the commands on that house;
            // empty before the first one and after a rejected SET_HOUSE.
            std::optional<std::size_t> m_lastHouse;
            std::array<std::vector<TilePos>, kMaxHands> m_roadsByHand;
            // Per tile: 1 = under a house (KaM Remake TileLock House). Stays here; World gets the houses.
            std::vector<std::uint8_t> m_houseTiles;
            // Per vertex: KaM Remake tpElevate as last refreshed, which during a house's flattening lags
            // behind its locks on purpose (house-placement.md §6.1).
            std::vector<std::uint8_t> m_canElevate;
            // Per tile: 1 = a field command put an entry in m_result.fields (ADR-0019 §11: the registry, not
            // the tile look, says what is a crop field).
            std::vector<std::uint8_t> m_fieldTiles;
            MissionTerrainResult m_result;
            MissionUnits m_units; // after m_result: writes its stats

            data::TileLook& look(TilePos t) { return m_looks[m_terrain.tileIndex(t.x, t.y)]; }
            [[nodiscard]] const data::TileLook& look(TilePos t) const {
                return m_looks[m_terrain.tileIndex(t.x, t.y)];
            }

            [[nodiscard]] bool handEnabled(std::int32_t hand) const noexcept {
                return !m_rules.enabledHands || (*m_rules.enabledHands)[static_cast<std::size_t>(hand)];
            }

            // nullptr for a tile id tiles.json does not define.
            [[nodiscard]] const data::TileDefinition* tileDefinition(std::uint16_t id) const noexcept {
                return id < m_rules.tiles.size() ? &m_rules.tiles[id] : nullptr;
            }

            void apply(const data::MissionCommand& command, std::uint32_t number) {
                const std::string_view name = command.name;
                if (name == "SET_CURR_PLAYER") {
                    // KaM Remake ignores a number out of range: the previous player stays current.
                    if (const auto hand = command.param(0); hand && *hand >= 0 && *hand < kMaxHands) {
                        // A disabled hand makes no player current, as Remake's HAND_NONE: its block lays
                        // nothing but animals.
                        m_hand = handEnabled(*hand) ? std::optional<std::int32_t>(*hand) : std::nullopt;
                        m_lastHouse.reset();
                        m_units.playerChanged();
                    }
                    return;
                }
                if (name == "SET_UNIT") { // animals need no player
                    m_units.addUnit(command, number, m_hand);
                    return;
                }
                if (!m_hand) {
                    return;
                }
                if (applyUnitCommand(command, number)) {
                    return;
                }
                if (name == "SET_HOUSE") {
                    addScriptHouse(command);
                    return;
                }
                if (name == "SET_MAP_COLOR") {
                    setMapColor(command);
                    return;
                }
                if (name == "SET_RGB_COLOR") {
                    setRgbColor(command);
                    return;
                }
                if (name == "ADD_GOAL" || name == "ADD_LOST_GOAL") {
                    addGoal(command, name == "ADD_LOST_GOAL");
                    return;
                }
                if (name == "SET_ALLIANCE") {
                    addAlliance(command);
                    return;
                }
                if (name == "CENTER_SCREEN") {
                    const auto x = command.param(0);
                    const auto y = command.param(1);
                    if (x && y && isPointInMap(*x, *y)) {
                        m_result.centerScreens[static_cast<std::size_t>(*m_hand)] = sim::TilePos{*x, *y};
                    }
                    return;
                }
                if (name == "CLEAR_UP") { // before the shared map filter: x = 255 is not on the map
                    addClearUp(command);
                    return;
                }
                if (name == "BLOCK_HOUSE" || name == "RELEASE_HOUSE" || name == "RELEASE_ALL_HOUSES") {
                    addHouseLock(command);
                    return;
                }
                if (name == "BLOCK_UNIT") {
                    addUnitLock(command);
                    return;
                }
                if (name == "BLOCK_TRADE") {
                    addTradeLock(command);
                    return;
                }
                if (name == "ADD_WARE" || name == "ADD_WARE_TO_SECOND") {
                    addStoreWare(command, name == "ADD_WARE" ? 0 : 1);
                    return;
                }
                if (name == "ADD_WARE_TO_LAST") {
                    addWareToLast(command);
                    return;
                }
                if (name == "ADD_UNIT_TO_LAST") {
                    addUnitToLast(command);
                    return;
                }
                if (name == "ADD_WEAPON") {
                    addWeapon(command);
                    return;
                }
                if (name == "SET_HOUSE_REPAIR_MODE") {
                    if (m_lastHouse) {
                        m_result.houses[*m_lastHouse].repair = true;
                    }
                    return;
                }
                if (name == "SET_HOUSE_DAMAGE") {
                    addHouseDamage(command);
                    return;
                }
                if (name == "SET_HOUSE_DELIVERY_MODE") {
                    setDeliveryMode(command);
                    return;
                }
                if (name == "SET_HOUSE_CLOSED_FOR_WORKER") {
                    // Kept only for a house with a worker's post; any other has nothing to close.
                    if (m_lastHouse) {
                        MissionHouse& house = m_result.houses[*m_lastHouse];
                        house.closedForWorker = m_rules.houses.types[house.type].closableForWorker();
                    }
                    return;
                }
                if (name == "SET_RALLY_POINT") {
                    setRallyPoint(command);
                    return;
                }
                const auto x = command.param(0);
                const auto y = command.param(1);
                if (!x || !y || !isPointInMap(*x, *y)) {
                    return;
                }
                if (name == "SET_STREET") {
                    addRoad({*x, *y});
                } else if (name == "SET_STOCK") {
                    addStore({*x, *y});
                } else if (name == "SET_FIELD") {
                    addField({*x, *y}, FieldType::Corn, 0, true);
                } else if (name == "SET_FIELD_STAGED") {
                    addField({*x, *y}, FieldType::Corn, stageParam(command), false);
                } else if (name == "SET_WINEFIELD") {
                    addField({*x, *y}, FieldType::Wine, 0, true);
                } else if (name == "SET_WINEFIELD_STAGED") {
                    addField({*x, *y}, FieldType::Wine, stageParam(command), false);
                }
            }

            // KaM Remake PointInMap on the script's 0-based (x, y) + 1: its map is our vertex grid, one
            // column and row larger than the tiles.
            [[nodiscard]] bool isPointInMap(std::int32_t x, std::int32_t y) const noexcept {
                return m_terrain.containsVertex(x, y);
            }

            // The unit commands that need a current player; false for any other command.
            bool applyUnitCommand(const data::MissionCommand& command, std::uint32_t number) {
                const std::string_view name = command.name;
                if (name == "SET_GROUP") {
                    m_units.addGroup(command, number, *m_hand);
                } else if (name == "SET_UNIT_BY_STOCK") {
                    m_units.addUnitByStock(command, number, *m_hand, firstStoreEntrance());
                } else if (name == "SET_UNIT_FOOD") {
                    m_units.setUnitFood(command, *m_hand);
                } else if (name == "SET_GROUP_FOOD") {
                    m_units.setGroupFood(command, *m_hand);
                } else if (name == "SEND_GROUP") {
                    m_units.sendGroup(command, *m_hand);
                } else {
                    return false;
                }
                return true;
            }

            // Entrance of the current player's first storehouse (KaM Remake FindHouse(htStore, 1)).
            [[nodiscard]] std::optional<sim::TilePos> firstStoreEntrance() const {
                const auto store = m_rules.houses.typeOfScriptId(kStoreScriptId);
                if (!store) {
                    return std::nullopt;
                }
                for (const MissionHouse& house : m_result.houses) {
                    if (house.type != *store || house.owner != *m_hand) {
                        continue;
                    }
                    for (const PlanTile& p :
                         planTiles(m_rules.houses.types[*store].plan, {house.x, house.y})) {
                        if (p.kind == data::HousePlanTile::Entrance) {
                            return sim::TilePos{p.tile.x, p.tile.y};
                        }
                    }
                }
                return std::nullopt;
            }

            // Damage adds up. A house the script leaves without health would be gone as the mission
            // starts; a map holds standing houses only, so it keeps 1 hit point.
            void addHouseDamage(const data::MissionCommand& command) {
                const std::int32_t amount = command.param(0).value_or(0);
                if (!m_lastHouse || amount <= 0) {
                    return;
                }
                MissionHouse& house = m_result.houses[*m_lastHouse];
                std::int32_t most = 0xFFFF;
                if (m_rules.units != nullptr && house.type < m_rules.units->houseMaxHealth.size()) {
                    most = std::min(most, m_rules.units->houseMaxHealth[house.type] - 1);
                }
                const std::int64_t total = std::int64_t{house.damage} + amount;
                if (total > most) {
                    warn(command, "the house would have no health left; it keeps 1");
                }
                house.damage = static_cast<std::uint16_t>(std::min<std::int64_t>(total, most));
            }

            // The script's values: 0 closed, 1 delivery, 2 take out.
            void setDeliveryMode(const data::MissionCommand& command) {
                const auto mode = command.param(0);
                if (!m_lastHouse) {
                    return;
                }
                MissionHouse& house = m_result.houses[*m_lastHouse];
                if (!mode || *mode < 0 || *mode > 2 || !m_rules.houses.types[house.type].acceptsWares()) {
                    warn(command, "no such delivery mode for this house");
                    return;
                }
                constexpr std::array kModes{sim::DeliveryMode::Closed, sim::DeliveryMode::Delivery,
                                            sim::DeliveryMode::TakeOut};
                house.deliveryMode = kModes[static_cast<std::size_t>(*mode)];
            }

            // Only a barracks' flag point is kept: a town hall or a woodcutter has none in the simulation.
            void setRallyPoint(const data::MissionCommand& command) {
                const auto x = command.param(0);
                const auto y = command.param(1);
                if (!m_lastHouse || !x || !y || !m_terrain.containsTile(*x, *y)) {
                    return;
                }
                MissionHouse& house = m_result.houses[*m_lastHouse];
                const data::HouseTypeDefinition& type = m_rules.houses.types[house.type];
                if (type.accepts != data::HouseAccepts::Arms) {
                    return;
                }
                const auto door = data::tileBelowEntrance(type, house.x, house.y);
                house.rallyPoint =
                    *x == door.x && *y == door.y ? std::nullopt : std::optional{sim::TilePos{*x, *y}};
            }

            // KaM Remake ADD_WARE (FindHouse(htStore, 1)) / ADD_WARE_TO_SECOND (2): the current player's
            // storehouse number `ordinal` (0-based) among those placed so far. Remake turns the amount into
            // EnsureRange(n, -1, 65535) with -1 meaning 65535; a missing parameter reads as -1.
            void addStoreWare(const data::MissionCommand& command, std::size_t ordinal) {
                constexpr std::int32_t kMaxStock = 0xFFFF;
                const auto ware = command.param(0);
                const auto store = m_rules.houses.typeOfScriptId(kStoreScriptId);
                if (!ware || *ware < 0 || static_cast<std::size_t>(*ware) >= sim::kWareCount || !store) {
                    return;
                }
                const std::int32_t amount = command.param(1).value_or(-1);
                const std::int32_t count = amount < 0 ? kMaxStock : std::min(amount, kMaxStock);
                for (MissionHouse& house : m_result.houses) {
                    if (house.type != *store || house.owner != *m_hand) {
                        continue;
                    }
                    if (ordinal-- == 0) {
                        std::uint16_t& stock = house.stock[static_cast<std::size_t>(*ware)];
                        stock = static_cast<std::uint16_t>(std::min(stock + count, kMaxStock));
                        return;
                    }
                }
            }

            // KaM Remake ADD_WARE_TO_LAST: wares into the last SET_HOUSE house, with the amount rule of
            // ADD_WARE. A storehouse (any ware) and a barracks (arms wares) keep them as stock. Any other
            // house takes a ware it lists as input into that input slot, even when it is also an output;
            // otherwise a listed output into that output slot. A script never fills an input slot past
            // 5 (65535 for a market or town hall) nor an output slot past 5; a ware the house does not list
            // is skipped.
            void addWareToLast(const data::MissionCommand& command) {
                const auto ware = command.param(0);
                if (!m_lastHouse || !ware || *ware < 0 ||
                    static_cast<std::size_t>(*ware) >= sim::kWareCount) {
                    return;
                }
                MissionHouse& house = m_result.houses[*m_lastHouse];
                const data::HouseTypeDefinition& type = m_rules.houses.types[house.type];
                const auto id = static_cast<std::size_t>(*ware);
                const std::int32_t amount = command.param(1).value_or(-1);
                if (type.accepts == data::HouseAccepts::Any ||
                    (type.accepts == data::HouseAccepts::Arms && isArmsWare(*ware))) {
                    addStock(house, id, amount);
                    return;
                }
                if (m_rules.wares == nullptr) {
                    return;
                }
                constexpr std::int32_t kMaxWare = 0xFFFF;
                constexpr std::int32_t kSlotWares = 5;
                const std::int32_t count = amount < 0 ? kMaxWare : std::min(amount, kMaxWare);
                const auto lists = [&](const std::vector<std::string>& keys) {
                    return std::any_of(keys.begin(), keys.end(), [&](const std::string& key) {
                        return m_rules.wares->idOfKey(key) == id;
                    });
                };
                if (lists(type.inputs)) {
                    const std::int32_t cap = type.market || type.maxGold ? kMaxWare : kSlotWares;
                    std::uint16_t& input = house.input[id];
                    input = static_cast<std::uint16_t>(std::min(input + count, cap));
                } else if (lists(type.outputs) && house.output[id] < kSlotWares) {
                    std::uint16_t& output = house.output[id];
                    output = static_cast<std::uint16_t>(output + std::min(count, kSlotWares - output));
                }
            }

            // KaM Remake ADD_UNIT_TO_LAST: one recruit inside the last SET_HOUSE house, which must be a
            // barracks; Remake reports any other house or unit as a script error and places nothing.
            void addUnitToLast(const data::MissionCommand& command) {
                const auto unit = command.param(0);
                if (!m_lastHouse) {
                    warn(command, "ADD_UNIT_TO_LAST without a prior SET_HOUSE");
                    return;
                }
                MissionHouse& house = m_result.houses[*m_lastHouse];
                std::optional<std::size_t> type;
                if (unit && *unit >= 0 && *unit <= 255 && m_rules.units != nullptr) {
                    type = m_rules.units->types.typeOfScriptUnitId(static_cast<std::uint8_t>(*unit));
                }
                if (m_rules.houses.types[house.type].accepts != data::HouseAccepts::Arms || !type ||
                    m_rules.units->types.types[*type].key != "recruit") {
                    warn(command, "ADD_UNIT_TO_LAST only supports a recruit in a barracks");
                    return;
                }
                if (house.recruits < 255) {
                    ++house.recruits;
                }
            }

            // KaM Remake ADD_WEAPON: arms wares into the current player's first barracks
            // (FindHouse(htBarracks, 1)), with the amount rule of ADD_WARE; any other ware is skipped.
            void addWeapon(const data::MissionCommand& command) {
                const auto ware = command.param(0);
                if (!ware || *ware < 0 || static_cast<std::size_t>(*ware) >= sim::kWareCount ||
                    !isArmsWare(*ware)) {
                    return;
                }
                for (MissionHouse& house : m_result.houses) {
                    if (house.owner == *m_hand &&
                        m_rules.houses.types[house.type].accepts == data::HouseAccepts::Arms) {
                        addStock(house, static_cast<std::size_t>(*ware), command.param(1).value_or(-1));
                        return;
                    }
                }
            }

            // The ware group is data (wares.json); rules without a ware table know no arms ware.
            [[nodiscard]] bool isArmsWare(std::int32_t ware) const noexcept {
                return m_rules.wares != nullptr &&
                       static_cast<std::size_t>(ware) < m_rules.wares->types.size() &&
                       m_rules.wares->types[static_cast<std::size_t>(ware)].group == data::WareGroup::Arms;
            }

            // Remake turns the amount into EnsureRange(n, -1, 65535) with -1 meaning 65535; stock saturates.
            static void addStock(MissionHouse& house, std::size_t ware, std::int32_t amount) {
                constexpr std::int32_t kMaxStock = 0xFFFF;
                const std::int32_t count = amount < 0 ? kMaxStock : std::min(amount, kMaxStock);
                std::uint16_t& stock = house.stock[ware];
                stock = static_cast<std::uint16_t>(std::min(stock + count, kMaxStock));
            }

            void warn(const data::MissionCommand& command, std::string_view problem) {
                m_result.stats.warnings.push_back(missionWarning(command, m_hand, problem));
            }

            // KaM Remake HOUSE_ID_TO_TYPE: nullopt for ids without a type we can place. Precondition:
            // scriptId in 0..kHouseScriptIdCount - 1.
            [[nodiscard]] std::optional<std::size_t> houseTypeOf(std::int32_t scriptId) const noexcept {
                if (scriptId == kNoHouseScriptId) {
                    return std::nullopt;
                }
                return m_rules.houses.typeOfScriptId(static_cast<std::uint8_t>(scriptId));
            }

            // SET_HOUSE: a finished house at its KaM Remake position, if CanPlaceHouseFromScript agrees;
            // otherwise only a warning, as KaM Remake's minor mission errors (house-placement.md §1).
            void addScriptHouse(const data::MissionCommand& command) {
                const auto scriptId = command.param(0);
                const auto x = command.param(1);
                const auto y = command.param(2);
                // KaM Remake skips these without a word, an id outside its table included.
                if (!scriptId || !x || !y || !isPointInMap(*x, *y) || *scriptId < 0 ||
                    *scriptId >= data::kHouseScriptIdCount) {
                    return;
                }
                std::string_view problem;
                const std::optional<std::size_t> type = houseTypeOf(*scriptId);
                if (!type) {
                    problem = "no such house type";
                } else {
                    problem = placeProblem(m_rules.houses.types[*type], {*x, *y});
                    if (problem.empty() && unitOnPlan(m_rules.houses.types[*type], {*x, *y})) {
                        problem = "a unit stands on a plan tile";
                        ++m_result.stats.housesRejectedByUnits;
                    }
                }
                if (!problem.empty()) {
                    ++m_result.stats.housesRejected;
                    m_lastHouse.reset();
                    warn(command, std::string(problem) + "; the house is left out");
                    return;
                }
                placeHouse(*type, {*x, *y});
            }

            // SET_STOCK: a storehouse without any check (house-placement.md §6.6). (x, y) is the house
            // position, so the entrance is (x - 1, y); its roads are the row below, centred on the entrance.
            void addStore(TilePos position) {
                if (const auto store = m_rules.houses.typeOfScriptId(kStoreScriptId)) {
                    placeHouse(*store, position);
                }
                for (const std::int32_t dx : {0, -1, -2}) {
                    addRoad({position.x + dx, position.y + 1});
                }
            }

            // The "no unit on the tile" part of CanPlaceHouseFromScript: a unit placed earlier in the file.
            [[nodiscard]] bool unitOnPlan(const data::HouseTypeDefinition& type, TilePos position) const {
                return std::ranges::any_of(planTiles(type.plan, position), [this](const PlanTile& p) {
                    return m_units.hasUnit({p.tile.x, p.tile.y});
                });
            }

            // KaM Remake CanPlaceHouseFromScript for every plan tile, units aside (unitOnPlan); empty when
            // the house fits.
            [[nodiscard]] std::string_view placeProblem(const data::HouseTypeDefinition& type,
                                                        TilePos position) const {
                for (const PlanTile& planTile : planTiles(type.plan, position)) {
                    const TilePos t = planTile.tile;
                    // TileInMapCoords(x, y, 1) in KaM Remake's 1-based tiles: 2..MapX - 2 = our 1..W - 2.
                    if (t.x < 1 || t.y < 1 || t.x > m_terrain.width() - 2 || t.y > m_terrain.height() - 2) {
                        return "too close to the map edge";
                    }
                    if (!isWalkable(t)) {
                        return "a plan tile is not walkable";
                    }
                    if (isField(t, FieldType::Corn) || isField(t, FieldType::Wine)) {
                        return "a plan tile is a field";
                    }
                    if (type.mine != data::MineKind::None && !isGoodForMine(t, type.mine)) {
                        return "a plan tile has no deposit for this mine";
                    }
                    if (touchesHouse(t)) {
                        return "a plan tile is on or next to another house";
                    }
                }
                return {};
            }

            // TKMTerrain.SetHouse in game (not editor) mode, house-placement.md §3.
            void placeHouse(std::size_t type, TilePos position) {
                std::vector<PlanTile> tiles = planTiles(m_rules.houses.types[type].plan, position);
                std::erase_if(
                    tiles, [this](const PlanTile& p) { return !m_terrain.containsTile(p.tile.x, p.tile.y); });
                // Every lock is in place before the first flattening, as in KaM Remake.
                for (const PlanTile& p : tiles) {
                    m_houseTiles[m_terrain.tileIndex(p.tile.x, p.tile.y)] = 1;
                }
                for (const PlanTile& p : tiles) {
                    if (p.kind == data::HousePlanTile::Entrance) {
                        m_terrain.setTileOverlay(p.tile.x, p.tile.y, sim::TileOverlay::Road);
                        m_terrain.setRoadOwner(p.tile.x, p.tile.y, static_cast<std::uint8_t>(*m_hand));
                    }
                    removeObject(p.tile.x, p.tile.y); // every object, trees too
                }
                for (const PlanTile& p : tiles) {
                    flatten(p.tile);
                }
                // Flattening moves the plan tiles' corners, which the tiles around the plan share.
                const std::int32_t x0 =
                    position.x - static_cast<std::int32_t>(data::kHousePlanPositionColumn);
                const std::int32_t y0 = position.y - static_cast<std::int32_t>(data::kHousePlanPositionRow);
                constexpr auto kPlanSize = static_cast<std::int32_t>(data::kHousePlanSize);
                m_units.terrainChanged({x0 - 1, y0 - 1, x0 + kPlanSize + 1, y0 + kPlanSize + 1});
                m_result.houses.push_back({.type = static_cast<std::uint8_t>(type),
                                           .owner = static_cast<std::uint8_t>(*m_hand),
                                           .x = position.x,
                                           .y = position.y});
                ++m_result.stats.houses;
                m_lastHouse = m_result.houses.size() - 1;
            }

            // SET_MAP_COLOR: colour `index` of pal0.bbm. KaM Remake passes the integer as a Byte.
            void setMapColor(const data::MissionCommand& command) {
                const auto index = command.param(0);
                if (!index) {
                    return;
                }
                if (m_rules.palette == nullptr) {
                    warn(command, "no palette (pal0.bbm) to take the colour from; ignored");
                    return;
                }
                m_result.playerColors[static_cast<std::size_t>(*m_hand)] =
                    (*m_rules.palette)[static_cast<std::size_t>(*index & 0xFF)];
            }

            // SET_RGB_COLOR: the integer is $BBGGRR, as KaM Remake's FlagColor without alpha.
            void setRgbColor(const data::MissionCommand& command) {
                const auto value = command.param(0);
                if (!value) {
                    return;
                }
                const auto bgr = static_cast<std::uint32_t>(*value);
                m_result.playerColors[static_cast<std::size_t>(*m_hand)] = {
                    .r = static_cast<std::uint8_t>(bgr & 0xFFU),
                    .g = static_cast<std::uint8_t>((bgr >> 8U) & 0xFFU),
                    .b = static_cast<std::uint8_t>((bgr >> 16U) & 0xFFU)};
            }

            // ADD_GOAL / ADD_LOST_GOAL condition status message player (mission-goals.md P0..P3): the status
            // is ignored; a message id drops an ADD_GOAL but keeps an ADD_LOST_GOAL, as Remake does. A
            // condition the goals do not support is dropped with a warning, a target out of the hands or
            // disabled silently.
            void addGoal(const data::MissionCommand& command, bool survive) {
                const auto condition = command.param(0);
                const auto target = command.param(3);
                if (!condition || !target || *target < 0 || *target >= kMaxHands || !handEnabled(*target)) {
                    return;
                }
                if (!data::isSupportedGoalCondition(*condition)) {
                    m_result.stats.warnings.push_back(
                        missionWarning(command, m_hand,
                                       "goal condition " + std::to_string(*condition) + " is not supported"));
                    return;
                }
                if (!survive && command.param(2).value_or(0) != 0) {
                    return;
                }
                m_result.goals.push_back(
                    {.hand = static_cast<std::uint8_t>(*m_hand),
                     .kind = survive ? MissionGoalKind::Survive : MissionGoalKind::Victory,
                     .condition = static_cast<std::uint8_t>(*condition),
                     .target = static_cast<std::uint8_t>(*target)});
            }

            // SET_ALLIANCE: one side of the relation, combat-alliances.md §1. A hand is always its own ally;
            // a disabled hand is neither ally nor enemy of anyone, as in Remake.
            void addAlliance(const data::MissionCommand& command) {
                const auto other = command.param(0);
                if (!other || *other < 0 || *other >= kMaxHands || *other == *m_hand ||
                    !handEnabled(*other)) {
                    return;
                }
                m_result.alliances.push_back(
                    {.hand = static_cast<std::uint8_t>(*m_hand),
                     .other = static_cast<std::uint8_t>(*other),
                     .alliance = command.param(1) == 1 ? sim::Alliance::Ally : sim::Alliance::Enemy});
            }

            // SET_STOCK places without any check, so a storehouse may reach off the map or lie over an
            // earlier house. A match cannot hold it: it would lose its tiles' locks when the other house is
            // destroyed. It leaves the house list here, its marks on the ground stay, and `m_houseTiles`
            // then holds the tiles of the houses that stand.
            void dropUnfitHouses() {
                std::ranges::fill(m_houseTiles, std::uint8_t{0});
                const std::size_t dropped = std::erase_if(m_result.houses, [this](const MissionHouse& house) {
                    const std::vector<PlanTile> tiles =
                        planTiles(m_rules.houses.types[house.type].plan, {house.x, house.y});
                    const bool fits = std::ranges::all_of(tiles, [this](const PlanTile& p) {
                        return m_terrain.containsTile(p.tile.x, p.tile.y) &&
                               m_houseTiles[m_terrain.tileIndex(p.tile.x, p.tile.y)] == 0;
                    });
                    if (fits) {
                        for (const PlanTile& p : tiles) {
                            m_houseTiles[m_terrain.tileIndex(p.tile.x, p.tile.y)] = 1;
                        }
                    }
                    return !fits;
                });
                if (dropped != 0) {
                    m_result.stats.houses -= dropped;
                    m_result.stats.housesRejected += dropped;
                    m_result.stats.warnings.push_back(
                        std::to_string(dropped) +
                        " storehouses of SET_STOCK reach off the map or over a house; they are left out");
                }
            }

            // CLEAR_UP x y r: x = 255 explores the whole map whatever y and r are; otherwise a disc, dropped
            // when its centre is off the map. A negative radius lights nothing in a match, so it adds
            // nothing; one past twice the longest edge already covers any map.
            void addClearUp(const data::MissionCommand& command) {
                const auto x = command.param(0);
                const auto hand = static_cast<std::uint8_t>(*m_hand);
                if (x == 255) {
                    m_result.clearUps.push_back({.hand = hand, .all = true, .at = {}, .radius = 0});
                    return;
                }
                const auto y = command.param(1);
                const std::int32_t radius = command.param(2).value_or(0);
                if (!x || !y || !isPointInMap(*x, *y) || radius < 0) {
                    return;
                }
                m_result.clearUps.push_back({.hand = hand,
                                             .all = false,
                                             .at = {*x, *y},
                                             .radius = std::min(radius, 2 * sim::Terrain::kMaxEdge)});
            }

            // BLOCK_HOUSE / RELEASE_HOUSE take a house script id as SET_HOUSE does, RELEASE_ALL_HOUSES none;
            // KaM Remake ignores an id out of range or without a type.
            void addHouseLock(const data::MissionCommand& command) {
                MissionHouseLock lock{.hand = static_cast<std::uint8_t>(*m_hand)};
                if (command.name == "RELEASE_ALL_HOUSES") {
                    lock.mode = sim::HouseLock::Granted;
                    lock.all = true;
                } else {
                    const auto scriptId = command.param(0);
                    if (!scriptId || *scriptId < 0 || *scriptId >= data::kHouseScriptIdCount) {
                        return;
                    }
                    const std::optional<std::size_t> type = houseTypeOf(*scriptId);
                    if (!type) {
                        return;
                    }
                    lock.type = static_cast<std::uint8_t>(*type);
                    lock.mode =
                        command.name == "BLOCK_HOUSE" ? sim::HouseLock::Blocked : sim::HouseLock::Granted;
                }
                m_result.houseLocks.push_back(lock);
            }

            // BLOCK_UNIT id [flag] takes a unit id as SET_GROUP numbers them, of a citizen or warrior. Flag 1
            // on the militia names its town hall hire, yet the original game keeps one lock per type, so the
            // militia is then locked in the barracks too.
            void addUnitLock(const data::MissionCommand& command) {
                const auto scriptId = command.param(0);
                if (m_rules.units == nullptr || !scriptId || *scriptId < 0 ||
                    *scriptId >= data::kUnitScriptGroupIdCount) {
                    return;
                }
                const data::UnitTypeTable& units = m_rules.units->types;
                const auto type = units.typeOfScriptGroupId(static_cast<std::uint8_t>(*scriptId));
                if (!type || units.types[*type].kind == data::UnitKind::Animal) {
                    return;
                }
                MissionUnitLock lock{.hand = static_cast<std::uint8_t>(*m_hand),
                                     .type = static_cast<std::uint8_t>(*type)};
                m_result.unitLocks.push_back(lock);
                if (command.param(1) == 1 && units.types[*type].key == "militia") {
                    lock.townHall = true;
                    m_result.unitLocks.push_back(lock);
                }
            }

            // BLOCK_TRADE ware: the ware id as ADD_WARE takes it.
            void addTradeLock(const data::MissionCommand& command) {
                const auto ware = command.param(0);
                if (ware && *ware >= 0 && static_cast<std::size_t>(*ware) < sim::kWareCount) {
                    m_result.tradeLocks.push_back({.hand = static_cast<std::uint8_t>(*m_hand),
                                                   .ware = static_cast<std::uint8_t>(*ware)});
                }
            }

            // KaM Remake passes the integer to a Byte parameter: it keeps the low 8 bits, and a missing
            // parameter (-1) becomes 255, which is no stage.
            static std::uint8_t stageParam(const data::MissionCommand& command) noexcept {
                return static_cast<std::uint8_t>(command.param(2).value_or(-1) & 0xFF);
            }

            void addRoad(TilePos tile) {
                if (m_terrain.containsTile(tile.x, tile.y)) {
                    m_roadsByHand[static_cast<std::size_t>(*m_hand)].push_back(tile);
                    ++m_result.stats.roads;
                }
            }

            [[nodiscard]] const std::vector<data::FieldStage>& stages(FieldType type) const noexcept {
                return type == FieldType::Corn ? m_rules.objects.fields.corn : m_rules.objects.fields.wine;
            }

            // The stage whose crop object is `object` (KaM Remake: ObjectIsCorn / ObjectIsWine, stage = id -
            // 54).
            [[nodiscard]] std::optional<std::uint8_t> stageOfObject(FieldType type,
                                                                    std::uint8_t object) const {
                const std::vector<data::FieldStage>& list = stages(type);
                for (std::size_t stage = 0; stage < list.size(); ++stage) {
                    if (!list[stage].keepObject && list[stage].object == object &&
                        object != sim::Terrain::kNoObject) {
                        return static_cast<std::uint8_t>(stage);
                    }
                }
                return std::nullopt;
            }

            // KaM Remake TileIsCornField / TileIsWineField; a vineyard also needs its crop object.
            [[nodiscard]] bool isField(TilePos tile, FieldType type) const {
                const data::TileDefinition* definition = tileDefinition(look(tile).baseTile);
                if (definition == nullptr || m_terrain.overlayAt(tile.x, tile.y) != sim::TileOverlay::None) {
                    return false;
                }
                if (type == FieldType::Corn) {
                    return definition->corn;
                }
                return definition->wine &&
                       stageOfObject(type, m_terrain.objectAt(tile.x, tile.y)).has_value();
            }

            // TKMHand.AddField: a tile that is not yet a field of this type but holds one of its crop objects
            // starts at the stage of that object, whatever the script says.
            void addField(TilePos tile, FieldType type, std::uint8_t stage, bool keepOldObject) {
                // A KaM Remake field on the last record column / row has no tile here, and nothing visible.
                if (!m_terrain.containsTile(tile.x, tile.y)) {
                    return;
                }
                ++m_result.stats.fields;
                if (!isField(tile, type)) {
                    stage = stageOfObject(type, m_terrain.objectAt(tile.x, tile.y)).value_or(stage);
                }
                setField(tile, type, stage, keepOldObject);
            }

            // TKMTerrain.SetField as called from scripts: the overlay stays, the age (random in KaM Remake)
            // is not modelled; the visible stage never depends on it. A stage out of range changes nothing
            // visible. The field look lives in the saved look; the registry entry goes to the result.
            void setField(TilePos tile, FieldType type, std::uint8_t stage, bool keepOldObject) {
                const std::vector<data::FieldStage>& list = stages(type);
                if (stage >= list.size()) {
                    return;
                }
                m_result.fields.push_back(
                    {.tile = {tile.x, tile.y},
                     .kind = type == FieldType::Corn ? sim::FieldKind::Corn : sim::FieldKind::Wine,
                     .stage = stage});
                m_fieldTiles[m_terrain.tileIndex(tile.x, tile.y)] = 1;
                const data::FieldStage& rule = list[stage];
                // The field covers the tile's transitions: KaM Remake drops the layers and the rotation.
                data::TileLook& tileLook = look(tile);
                tileLook.baseTile = rule.tile;
                tileLook.rotation = 0;
                tileLook.layers = {};
                if (!rule.keepObject) {
                    m_terrain.setTileObject(tile.x, tile.y, rule.object);
                } else if (!keepOldObject && stageOfObject(type, m_terrain.objectAt(tile.x, tile.y))) {
                    m_terrain.setTileObject(tile.x, tile.y, sim::Terrain::kNoObject);
                }
                m_units.terrainChanged({tile.x, tile.y, tile.x + 1, tile.y + 1});
            }

            // The registry entries once the roads are laid: the last command on a tile wins, and a field a
            // road or a later house removed is dropped.
            void keepStandingFields() {
                std::vector<MissionField>& fields = m_result.fields;
                std::ranges::stable_sort(fields, {}, [this](const MissionField& field) {
                    return m_terrain.tileIndex(field.tile.x, field.tile.y);
                });
                std::vector<MissionField> kept;
                for (std::size_t i = 0; i < fields.size(); ++i) {
                    const MissionField& field = fields[i];
                    if (i + 1 < fields.size() && fields[i + 1].tile == field.tile) {
                        continue;
                    }
                    const TilePos tile{field.tile.x, field.tile.y};
                    const FieldType type =
                        field.kind == sim::FieldKind::Corn ? FieldType::Corn : FieldType::Wine;
                    if (m_houseTiles[m_terrain.tileIndex(tile.x, tile.y)] == 0 && isField(tile, type)) {
                        kept.push_back(field);
                    }
                }
                fields = std::move(kept);
            }

            [[nodiscard]] bool hasRoad(std::int32_t x, std::int32_t y) const noexcept {
                return m_terrain.containsTile(x, y) && m_terrain.overlayAt(x, y) == sim::TileOverlay::Road;
            }

            [[nodiscard]] data::KillByRoad killRule(std::int32_t x, std::int32_t y) const noexcept {
                return m_rules.objects.at(m_terrain.objectAt(x, y)).killByRoad;
            }

            [[nodiscard]] bool isWineOrCorn(std::uint8_t object) const noexcept {
                return object < m_rules.elements.size() && m_rules.elements[object].wineOrCorn;
            }

            void removeObject(std::int32_t x, std::int32_t y) {
                m_terrain.setTileObject(x, y, sim::Terrain::kNoObject);
            }

            // TKMTerrain.SetRoads + RemoveObjectsKilledByRoad, tile by tile in list order.
            void layRoads(const std::vector<TilePos>& roads, std::uint8_t owner) {
                for (const TilePos t : roads) {
                    m_terrain.setTileOverlay(t.x, t.y, sim::TileOverlay::Road);
                    m_terrain.setRoadOwner(t.x, t.y, owner);
                    if (isWineOrCorn(m_terrain.objectAt(t.x, t.y))) {
                        removeObject(t.x, t.y); // the field's base tile stays under the road
                    }
                    // This road can complete the road square around the NW vertex of 4 tiles.
                    for (const auto [dx, dy] : kTileCorners) {
                        killIfCornerRoads(t.x + dx, t.y + dy);
                    }
                    if (hasRoad(t.x - 1, t.y)) {
                        killIfWest(t.x, t.y);
                    }
                    if (hasRoad(t.x + 1, t.y)) {
                        killIfWest(t.x + 1, t.y);
                    }
                }
            }

            void killIfCornerRoads(std::int32_t x, std::int32_t y) {
                if (m_terrain.containsTile(x, y) && killRule(x, y) == data::KillByRoad::NwCorner &&
                    hasRoad(x - 1, y) && hasRoad(x - 1, y - 1) && hasRoad(x, y - 1) && hasRoad(x, y)) {
                    removeObject(x, y);
                }
            }

            void killIfWest(std::int32_t x, std::int32_t y) {
                if (m_terrain.containsTile(x, y) && killRule(x, y) == data::KillByRoad::West) {
                    removeObject(x, y);
                }
            }

            // KaM Remake TileCornerTerKind: corner c (0 NW, 1 NE, 2 SE, 3 SW) of tile (x, y) has the base
            // tile's kind when the base owns it, else the kind of the first layer owning it, else none
            // (Custom).
            [[nodiscard]] std::uint8_t cornerKind(std::int32_t x, std::int32_t y, std::uint8_t corner) const {
                const std::size_t index = m_terrain.tileIndex(x, y);
                const data::TileLook& tileLook = m_looks[index];
                const auto bit = static_cast<std::uint8_t>(1U << corner);
                if ((m_baseCorners[index] & bit) != 0) {
                    const data::TileDefinition* definition = tileDefinition(tileLook.baseTile);
                    return definition == nullptr
                               ? kCustomKind
                               : definition->cornerKinds[(corner + 4U - tileLook.rotation) % 4U];
                }
                for (const data::TileLayerLook& layer : tileLook.layers) {
                    if (layer.kind != kCustomKind && (layer.corners & bit) != 0) {
                        return layer.kind;
                    }
                }
                return kCustomKind;
            }

            // KaM Remake VerticeIsFactorable (tpFactor): the 4 tiles around the vertex exist and none of
            // their corners at it has a kind marked not factorable (keeps mines from flattening strangely).
            [[nodiscard]] bool factorable(std::int32_t x, std::int32_t y) const {
                if (x < 1 || y < 1 || x >= m_terrain.width() || y >= m_terrain.height()) {
                    return false;
                }
                const std::array<std::uint8_t, 4> kinds{cornerKind(x - 1, y - 1, 2), cornerKind(x, y - 1, 3),
                                                        cornerKind(x, y, 0), cornerKind(x - 1, y, 1)};
                for (const std::uint8_t kind : kinds) {
                    if (kind >= m_rules.kinds.kinds.size() || !m_rules.kinds.kinds[kind].factorable) {
                        return false;
                    }
                }
                return true;
            }

            // Kind of the base tile of terrain kind `kind` (KaM Remake BASE_TERRAIN); nullptr when unknown.
            [[nodiscard]] const data::TileDefinition* kindBaseTile(std::uint8_t kind) const noexcept {
                return kind < m_rules.kinds.kinds.size()
                           ? tileDefinition(m_rules.kinds.kinds[kind].base.tileId)
                           : nullptr;
            }

            // KaM Remake TileIsWalkable (TileHasParameter with 2 corners allowed, not strict),
            // house-placement.md §6.2. Precondition: the tile is in the map.
            [[nodiscard]] bool isWalkable(TilePos t) const {
                const data::TileLook& tileLook = look(t);
                const data::TileDefinition* base = tileDefinition(tileLook.baseTile);
                const bool baseWalkable = base != nullptr && base->walkable;
                if (tileLook.layers[0].kind == kCustomKind) {
                    return baseWalkable;
                }
                int walkableCorners = 0;
                for (std::uint8_t corner = 0; corner < 4; ++corner) {
                    const std::uint8_t kind = cornerKind(t.x, t.y, corner);
                    if (kind == kindNumber(sim::TerrainKind::Lava) ||
                        kind == kindNumber(sim::TerrainKind::Abyss)) {
                        return false;
                    }
                    const data::TileDefinition* kindBase = kindBaseTile(kind);
                    walkableCorners += kindBase != nullptr && kindBase->walkable ? 1 : 0;
                }
                return walkableCorners >= 3 || (walkableCorners == 2 && baseWalkable);
            }

            // A mine may stand on a tile whose unrotated picture is drawn as a mine site, whatever its
            // corners say, or on a mountain foot by its corners.
            [[nodiscard]] bool isGoodForMine(TilePos t, data::MineKind mine) const {
                const data::TileLook& tileLook = look(t);
                const data::TileDefinition* base = tileDefinition(tileLook.baseTile);
                const bool iron = mine == data::MineKind::Iron;
                if (base != nullptr && (iron ? base->ironMinable : base->goldMinable) &&
                    tileLook.rotation % 4 == 0) {
                    return true;
                }
                const auto corner = [this, t](std::uint8_t c) {
                    return static_cast<sim::TerrainKind>(cornerKind(t.x, t.y, c));
                };
                const std::uint8_t sites = mineSiteFromCorners({corner(0), corner(1), corner(2), corner(3)},
                                                               m_rules.kinds, m_rules.tiles);
                return (sites & (iron ? sim::kMineSiteIron : sim::kMineSiteGold)) != 0;
            }

            // A house on the tile or one of its 8 neighbours (KaM Remake: no TileLock House in the 3 x 3).
            [[nodiscard]] bool touchesHouse(TilePos t) const noexcept {
                for (std::int32_t y = t.y - 1; y <= t.y + 1; ++y) {
                    for (std::int32_t x = t.x - 1; x <= t.x + 1; ++x) {
                        if (m_terrain.containsTile(x, y) && m_houseTiles[m_terrain.tileIndex(x, y)] != 0) {
                            return true;
                        }
                    }
                }
                return false;
            }

            // KaM Remake tpElevate as UpdatePassability sets it: none of the vertex's 4 tiles is a house.
            // Vertices on the last column / row never get the bit, but CanElevateAt allows them anyway.
            [[nodiscard]] bool computeCanElevate(std::int32_t x, std::int32_t y) const noexcept {
                if (x == m_terrain.width() || y == m_terrain.height()) {
                    return true;
                }
                for (const auto [dx, dy] : kTileCorners) {
                    const std::int32_t tileX = x + dx - 1;
                    const std::int32_t tileY = y + dy - 1;
                    if (m_terrain.containsTile(tileX, tileY) &&
                        m_houseTiles[m_terrain.tileIndex(tileX, tileY)] != 0) {
                        return false;
                    }
                }
                return true;
            }

            // UpdatePassability(KMRectGrow(tile, 1)) after DoFlattenTerrain: the vertices x - 1..x + 1,
            // y - 1..y + 1, which include the tile's own 4 corners.
            void refreshCanElevate(TilePos t) {
                for (std::int32_t y = t.y - 1; y <= t.y + 1; ++y) {
                    for (std::int32_t x = t.x - 1; x <= t.x + 1; ++x) {
                        if (m_terrain.containsVertex(x, y)) {
                            m_canElevate[m_terrain.vertexIndex(x, y)] = computeCanElevate(x, y) ? 1 : 0;
                        }
                    }
                }
            }

            std::uint8_t& heightRef(std::int32_t x, std::int32_t y) {
                return m_heights[m_terrain.vertexIndex(x, y)];
            }

            // TKMTerrain.DoFlattenTerrain at depth 1: the tile's 4 corners move halfway to the average of
            // themselves and their 8 factorable neighbours, each only while its tpElevate memory allows.
            // EnsureWalkable (recursive flattening of tiles that became too steep) is left out until measured
            // (ADR-0007 point 3).
            void flatten(TilePos t) {
                static constexpr std::array<std::array<std::int32_t, 2>, 8> kNeighbours{
                    {{0, -1}, {1, -1}, {-1, 0}, {2, 0}, {-1, 1}, {2, 1}, {0, 2}, {1, 2}}};
                std::int32_t sum = 0;
                std::int32_t count = 0;
                for (const auto [dx, dy] : kTileCorners) {
                    sum += heightRef(t.x + dx, t.y + dy);
                    ++count;
                }
                for (const auto [dx, dy] : kNeighbours) {
                    const std::int32_t x = t.x + dx;
                    const std::int32_t y = t.y + dy;
                    if (m_terrain.containsVertex(x, y) && factorable(x, y)) {
                        sum += heightRef(x, y);
                        ++count;
                    }
                }
                const std::int32_t average = roundHalfEven(sum, count);
                for (const auto [dx, dy] : kTileCorners) {
                    if (m_canElevate[m_terrain.vertexIndex(t.x + dx, t.y + dy)] == 0) {
                        continue;
                    }
                    std::uint8_t& height = heightRef(t.x + dx, t.y + dy);
                    height = static_cast<std::uint8_t>(roundHalfEven(average + height, 2));
                }
                refreshCanElevate(t);
            }
        };

    }

    MissionTerrainResult applyMissionTerrain(const data::MissionScript& script,
                                             const MissionTerrainRules& rules, sim::Terrain& terrain,
                                             std::span<data::TileLook> looks,
                                             std::span<std::uint8_t> remakeHeights) {
        MissionTerrain mission(rules, terrain, looks, remakeHeights);
        mission.run(script);
        return mission.takeResult();
    }

}
