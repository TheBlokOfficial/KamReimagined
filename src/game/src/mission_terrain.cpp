#include "mission_terrain.hpp"

#include <kr/sim/terrain_kind.hpp>

#include <array>
#include <cassert>
#include <optional>
#include <string_view>
#include <vector>

namespace kr::game::detail {

    namespace {

        constexpr std::int32_t kMaxHands = 27; // KaM Remake MAX_HANDS: valid SET_CURR_PLAYER numbers

        // Field rules of KaM Remake TKMTerrain.SetField and TKMHand.AddField. They stay here, next to the
        // only code that uses them, until fields become simulation state with ages and growth; then the field
        // look moves out of the saved look into sim and these tables into data files.
        enum class FieldType : std::uint8_t { Corn, Wine };

        constexpr std::int32_t kKeepObject = -1; // the stage keeps the tile's object (see setField)
        struct FieldStage {
            std::uint16_t tile;
            std::int32_t object; // object id, kKeepObject, or sim::Terrain::kNoObject
        };
        constexpr std::array<FieldStage, 7> kCornStages{{
            {62, kKeepObject}, // empty field
            {61, kKeepObject}, // sown
            {59, sim::Terrain::kNoObject},
            {60, sim::Terrain::kNoObject},
            {60, 58},
            {60, 59},                      // ripe
            {63, sim::Terrain::kNoObject}, // cut
        }};
        constexpr std::uint16_t kWineTile = 55;
        constexpr std::size_t kWineStageCount = 4;
        // Wine objects are 54..57, corn 58..59; a field object's stage is its id - 54 (AddField).
        constexpr std::uint8_t kFirstFieldObject = 54;
        constexpr std::uint8_t kFirstCornObject = 58;
        constexpr std::uint8_t kLastFieldObject = 59;
        // Objects mapelem.dat marks WineOrCorn, which a road removes: the field objects plus 60 (the
        // real-data test checks this range against the file).
        constexpr std::uint8_t kLastWineOrCornObject = 60;

        bool isCornObject(std::uint8_t object) noexcept {
            return object >= kFirstCornObject && object <= kLastFieldObject;
        }
        bool isWineObject(std::uint8_t object) noexcept {
            return object >= kFirstFieldObject && object < kFirstCornObject;
        }

        // Offsets of a tile's 4 corner vertices; also of the 4 tiles whose NW vertex is one of those corners.
        constexpr std::array<std::array<std::int32_t, 2>, 4> kTileCorners{{{0, 0}, {1, 0}, {0, 1}, {1, 1}}};

        struct TilePos {
            std::int32_t x = 0;
            std::int32_t y = 0;
        };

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
            MissionTerrain(const data::MapObjectRuleTable& rules, sim::Terrain& terrain,
                           std::span<data::TileLook> looks, std::span<std::uint8_t> heights)
                : m_rules(rules), m_terrain(terrain), m_looks(looks), m_heights(heights) {
                assert(looks.size() == static_cast<std::size_t>(terrain.width()) * terrain.height());
                assert(heights.size() == terrain.heights().size());
            }

            void run(const data::MissionScript& script) {
                for (const data::MissionCommand& command : script.commands) {
                    apply(command);
                }
                for (const std::vector<TilePos>& roads : m_roadsByHand) {
                    layRoads(roads);
                    for (const TilePos tile : roads) {
                        flatten(tile);
                    }
                }
            }

            [[nodiscard]] MissionTerrainStats stats() const noexcept { return m_stats; }

        private:
            const data::MapObjectRuleTable& m_rules;
            sim::Terrain& m_terrain;
            std::span<data::TileLook> m_looks;
            std::span<std::uint8_t> m_heights;
            std::optional<std::int32_t> m_hand; // SET_CURR_PLAYER; commands before it are ignored
            std::array<std::vector<TilePos>, kMaxHands> m_roadsByHand;
            MissionTerrainStats m_stats;

            data::TileLook& look(TilePos t) { return m_looks[m_terrain.tileIndex(t.x, t.y)]; }

            // KaM Remake PointInMap: its map is our vertex grid, one column and row larger than the tiles.
            [[nodiscard]] bool pointInMap(std::int32_t x, std::int32_t y) const noexcept {
                return m_terrain.containsVertex(x, y);
            }

            void apply(const data::MissionCommand& command) {
                const std::string_view name = command.name;
                if (name == "SET_CURR_PLAYER") {
                    if (const auto hand = command.param(0); hand && *hand >= 0 && *hand < kMaxHands) {
                        m_hand = *hand;
                    }
                    return;
                }
                const auto x = command.param(0);
                const auto y = command.param(1);
                if (!m_hand || !x || !y || !pointInMap(*x, *y)) {
                    return;
                }
                if (name == "SET_STREET") {
                    addRoad({*x, *y});
                } else if (name == "SET_STOCK") {
                    // The storehouse entrance is at (x, y); KaM Remake lays the road row below it.
                    for (const std::int32_t dx : {0, -1, -2}) {
                        addRoad({*x + dx, *y + 1});
                    }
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

            // KaM Remake passes the integer to a Byte parameter: it keeps the low 8 bits, and a missing
            // parameter (-1) becomes 255, which is no stage.
            static std::uint8_t stageParam(const data::MissionCommand& command) noexcept {
                return static_cast<std::uint8_t>(command.param(2).value_or(-1) & 0xFF);
            }

            void addRoad(TilePos tile) {
                if (m_terrain.containsTile(tile.x, tile.y)) {
                    m_roadsByHand[static_cast<std::size_t>(*m_hand)].push_back(tile);
                    ++m_stats.roads;
                }
            }

            [[nodiscard]] bool hasOverlay(TilePos t) const noexcept {
                return m_terrain.overlayAt(t.x, t.y) != sim::TileOverlay::None;
            }

            // TKMHand.AddField: a tile that is not yet a field of this type but holds one of its objects
            // starts at the stage of that object, whatever the script says.
            void addField(TilePos tile, FieldType type, std::uint8_t stage, bool keepOldObject) {
                // A KaM Remake field on the last record column / row has no tile here, and nothing visible.
                if (!m_terrain.containsTile(tile.x, tile.y)) {
                    return;
                }
                ++m_stats.fields;
                const std::uint8_t object = m_terrain.objectAt(tile.x, tile.y);
                const std::uint16_t base = look(tile).baseTile;
                if (type == FieldType::Corn) {
                    const bool isCornField = base >= 59 && base <= 63 && !hasOverlay(tile);
                    if (!isCornField && isCornObject(object)) {
                        stage = static_cast<std::uint8_t>(object - kFirstFieldObject);
                    }
                } else {
                    const bool isWineField = base == kWineTile && !hasOverlay(tile) && isWineObject(object);
                    if (!isWineField && isWineObject(object)) {
                        stage = static_cast<std::uint8_t>(object - kFirstFieldObject);
                    }
                }
                setField(tile, type, stage, keepOldObject);
            }

            // TKMTerrain.SetField as called from scripts: the overlay stays, the age (random in KaM Remake)
            // is not modelled; the visible stage never depends on it. A stage out of range changes nothing
            // visible.
            void setField(TilePos tile, FieldType type, std::uint8_t stage, bool keepOldObject) {
                std::int32_t object = kKeepObject;
                std::uint16_t base = 0;
                if (type == FieldType::Corn && stage < kCornStages.size()) {
                    base = kCornStages[stage].tile;
                    object = kCornStages[stage].object;
                    if (object == kKeepObject && !keepOldObject &&
                        isCornObject(m_terrain.objectAt(tile.x, tile.y))) {
                        object = sim::Terrain::kNoObject;
                    }
                } else if (type == FieldType::Wine && stage < kWineStageCount) {
                    base = kWineTile;
                    object = kFirstFieldObject + stage;
                } else {
                    return;
                }
                // The field covers the tile's transitions: KaM Remake drops the layers and the rotation.
                data::TileLook& tileLook = look(tile);
                tileLook.baseTile = base;
                tileLook.rotation = 0;
                tileLook.layers = {};
                if (object != kKeepObject) {
                    m_terrain.setTileObject(tile.x, tile.y, static_cast<std::uint8_t>(object));
                }
            }

            [[nodiscard]] bool hasRoad(std::int32_t x, std::int32_t y) const noexcept {
                return m_terrain.containsTile(x, y) && m_terrain.overlayAt(x, y) == sim::TileOverlay::Road;
            }

            [[nodiscard]] data::KillByRoad killRule(std::int32_t x, std::int32_t y) const noexcept {
                return m_rules.at(m_terrain.objectAt(x, y)).killByRoad;
            }

            void removeObject(std::int32_t x, std::int32_t y) {
                m_terrain.setTileObject(x, y, sim::Terrain::kNoObject);
            }

            // TKMTerrain.SetRoads + RemoveObjectsKilledByRoad, tile by tile in list order.
            void layRoads(const std::vector<TilePos>& roads) {
                for (const TilePos t : roads) {
                    m_terrain.setTileOverlay(t.x, t.y, sim::TileOverlay::Road);
                    const std::uint8_t object = m_terrain.objectAt(t.x, t.y);
                    if (object >= kFirstFieldObject && object <= kLastWineOrCornObject) {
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

            // KaM Remake tpFactor: an inner vertex whose kind is not a mine, lava, abyss or custom kind may
            // pull the flattening average (keeps mines from flattening strangely next to hills).
            [[nodiscard]] bool factorable(std::int32_t x, std::int32_t y) const noexcept {
                if (x < 1 || y < 1 || x >= m_terrain.width() || y >= m_terrain.height()) {
                    return false;
                }
                using enum sim::TerrainKind;
                switch (m_terrain.kindAt(x, y)) {
                case Iron:
                case IronMount:
                case Gold:
                case GoldMount:
                case Lava:
                case Abyss:
                case Custom:
                    return false;
                default:
                    return true;
                }
            }

            std::uint8_t& heightRef(std::int32_t x, std::int32_t y) {
                return m_heights[m_terrain.vertexIndex(x, y)];
            }

            // TKMTerrain.DoFlattenTerrain at depth 1: the tile's 4 corners move halfway to the average of
            // themselves and their 8 factorable neighbours. Without houses every vertex may be elevated.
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
                    std::uint8_t& height = heightRef(t.x + dx, t.y + dy);
                    height = static_cast<std::uint8_t>(roundHalfEven(average + height, 2));
                }
            }
        };

    }

    MissionTerrainStats applyMissionTerrain(const data::MissionScript& script,
                                            const data::MapObjectRuleTable& objectRules,
                                            sim::Terrain& terrain, std::span<data::TileLook> looks,
                                            std::span<std::uint8_t> remakeHeights) {
        MissionTerrain mission(objectRules, terrain, looks, remakeHeights);
        mission.run(script);
        return mission.stats();
    }

}
