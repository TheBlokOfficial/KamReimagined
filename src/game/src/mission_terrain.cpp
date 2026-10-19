#include "mission_terrain.hpp"

#include <array>
#include <cassert>
#include <optional>
#include <string_view>
#include <vector>

namespace kr::game::detail {

    namespace {

        constexpr std::int32_t kMaxHands = 27; // KaM Remake MAX_HANDS: valid SET_CURR_PLAYER numbers
        constexpr std::uint8_t kCustomKind = 0;
        constexpr std::uint8_t kAllCorners = 0b1111;

        enum class FieldType : std::uint8_t { Corn, Wine };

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
            MissionTerrain(const MissionTerrainRules& rules, sim::Terrain& terrain,
                           std::span<data::TileLook> looks, std::span<std::uint8_t> heights)
                : m_rules(rules), m_terrain(terrain), m_looks(looks), m_heights(heights) {
                assert(looks.size() == static_cast<std::size_t>(terrain.width()) * terrain.height());
                assert(heights.size() == terrain.heights().size());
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
            const MissionTerrainRules& m_rules;
            sim::Terrain& m_terrain;
            std::span<data::TileLook> m_looks;
            std::span<std::uint8_t> m_heights;
            std::vector<std::uint8_t> m_baseCorners; // per tile: corners the base tile owns
            std::optional<std::int32_t> m_hand;      // SET_CURR_PLAYER; commands before it are ignored
            std::array<std::vector<TilePos>, kMaxHands> m_roadsByHand;
            MissionTerrainStats m_stats;

            data::TileLook& look(TilePos t) { return m_looks[m_terrain.tileIndex(t.x, t.y)]; }
            [[nodiscard]] const data::TileLook& look(TilePos t) const {
                return m_looks[m_terrain.tileIndex(t.x, t.y)];
            }

            // nullptr for a tile id tiles.json does not define.
            [[nodiscard]] const data::TileDefinition* tileDefinition(std::uint16_t id) const noexcept {
                return id < m_rules.tiles.size() ? &m_rules.tiles[id] : nullptr;
            }

            void apply(const data::MissionCommand& command) {
                const std::string_view name = command.name;
                if (name == "SET_CURR_PLAYER") {
                    // KaM Remake ignores a number out of range: the previous player stays current.
                    if (const auto hand = command.param(0); hand && *hand >= 0 && *hand < kMaxHands) {
                        m_hand = *hand;
                    }
                    return;
                }
                const auto x = command.param(0);
                const auto y = command.param(1);
                // KaM Remake PointInMap: its map is our vertex grid, one column and row larger than the
                // tiles.
                if (!m_hand || !x || !y || !m_terrain.containsVertex(*x, *y)) {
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
                ++m_stats.fields;
                if (!isField(tile, type)) {
                    stage = stageOfObject(type, m_terrain.objectAt(tile.x, tile.y)).value_or(stage);
                }
                setField(tile, type, stage, keepOldObject);
            }

            // TKMTerrain.SetField as called from scripts: the overlay stays, the age (random in KaM Remake)
            // is not modelled; the visible stage never depends on it. A stage out of range changes nothing
            // visible. The field look lives in the saved look until fields become simulation state.
            void setField(TilePos tile, FieldType type, std::uint8_t stage, bool keepOldObject) {
                const std::vector<data::FieldStage>& list = stages(type);
                if (stage >= list.size()) {
                    return;
                }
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
            void layRoads(const std::vector<TilePos>& roads) {
                for (const TilePos t : roads) {
                    m_terrain.setTileOverlay(t.x, t.y, sim::TileOverlay::Road);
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
                                            const MissionTerrainRules& rules, sim::Terrain& terrain,
                                            std::span<data::TileLook> looks,
                                            std::span<std::uint8_t> remakeHeights) {
        MissionTerrain mission(rules, terrain, looks, remakeHeights);
        mission.run(script);
        return mission.stats();
    }

}
