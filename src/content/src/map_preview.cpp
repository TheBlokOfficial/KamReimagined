#include <kr/content/map_preview.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/data/house_footprint.hpp>
#include <kr/sim/placement.hpp>

#include <algorithm>
#include <cstddef>
#include <string_view>
#include <utility>

namespace kr::content {

    namespace {

        // KaM Remake's script id of the storehouse SET_STOCK places.
        constexpr std::int32_t kStoreScriptId = 11;
        // CLEAR_UP with this x reveals the whole map.
        constexpr std::int32_t kClearUpAll = 255;
        constexpr std::int32_t kNoHand = -1;

        // Round to nearest of num / den for den > 0, half away from zero.
        [[nodiscard]] std::int32_t roundDiv(std::int32_t num, std::int32_t den) noexcept {
            return num >= 0 ? (num + den / 2) / den : -((-num + den / 2) / den);
        }

        // Round to nearest of num / den for num >= 0, den > 0, half to even (Delphi's Round).
        [[nodiscard]] std::int32_t roundDivEven(std::int64_t num, std::int64_t den) noexcept {
            std::int64_t quotient = num / den;
            const std::int64_t twice = (num % den) * 2;
            if (twice > den || (twice == den && quotient % 2 != 0)) {
                ++quotient;
            }
            return static_cast<std::int32_t>(quotient);
        }

        struct PreviewTile {
            std::int32_t owner = kNoHand;
            bool revealed = false;
        };

        // One pass over the commands, as KaM Remake's preview parser: owners and reveal per map vertex
        // (a vertex record is the tile whose top-left corner it is; the last column and row show nowhere).
        class PreviewPass {
        public:
            PreviewPass(const data::MapFile& map, const MapPreviewRules& rules, int revealFor,
                        std::size_t handCount)
                : m_map(map), m_rules(rules), m_revealFor(revealFor),
                  m_tiles(static_cast<std::size_t>(map.verticesX) * static_cast<std::size_t>(map.verticesY)),
                  m_starts(handCount) {}

            void apply(const data::MissionCommand& command) {
                const std::string_view name = command.name;
                const auto p = [&command](std::size_t index) { return command.param(index).value_or(-1); };
                if (name == "SET_CURR_PLAYER") {
                    m_hand = p(0); // taken literally, unlike the game's loader
                } else if (name == "SET_HOUSE") {
                    setHouse(p(0), p(1), p(2));
                } else if (name == "CENTER_SCREEN") {
                    if (inMap(p(0), p(1)) && m_hand >= 0 && std::cmp_less(m_hand, m_starts.size())) {
                        m_starts[static_cast<std::size_t>(m_hand)] = MapPreviewTile{p(0), p(1)};
                    }
                } else if (name == "SET_STREET" || name == "SET_FIELD" || name == "SET_WINEFIELD") {
                    setOwner(p(0), p(1));
                } else if (name == "SET_UNIT") {
                    setUnit(p(0), p(1), p(2));
                } else if (name == "SET_STOCK") {
                    // Remake checks the second and third parameters here and places the store one tile
                    // right and down of the game's; with the usual two parameters nothing is drawn.
                    if (inMap(p(1), p(2))) {
                        setHouse(kStoreScriptId, p(0) + 1, p(1) + 1);
                        setOwner(p(0) - 2, p(1) + 1);
                        setOwner(p(0) - 1, p(1) + 1);
                        setOwner(p(0), p(1) + 1);
                    }
                } else if (name == "SET_GROUP") {
                    setGroup(command);
                } else if (name == "CLEAR_UP") {
                    if (p(0) == kClearUpAll) {
                        if (m_hand == m_revealFor) {
                            for (PreviewTile& tile : m_tiles) {
                                tile.revealed = true;
                            }
                        }
                    } else if (inMap(p(0), p(1))) {
                        revealCircle(p(0), p(1), p(2));
                    }
                }
            }

            [[nodiscard]] const PreviewTile& at(std::int32_t x, std::int32_t y) const {
                return m_tiles[index(x, y)];
            }

            [[nodiscard]] std::vector<std::optional<MapPreviewTile>> takeStarts() {
                return std::move(m_starts);
            }

        private:
            [[nodiscard]] bool inMap(std::int32_t x, std::int32_t y) const noexcept {
                return x >= 0 && x < m_map.verticesX && y >= 0 && y < m_map.verticesY;
            }

            [[nodiscard]] std::size_t index(std::int32_t x, std::int32_t y) const noexcept {
                return static_cast<std::size_t>(y) * static_cast<std::size_t>(m_map.verticesX) +
                       static_cast<std::size_t>(x);
            }

            void setOwner(std::int32_t x, std::int32_t y) {
                if (inMap(x, y)) {
                    m_tiles[index(x, y)].owner = m_hand;
                }
            }

            // Remake passes the radius as a 16-bit word, so a negative one wraps to a huge disc.
            void revealCircle(std::int32_t x, std::int32_t y, std::int32_t radius) {
                if (m_hand != m_revealFor) {
                    return;
                }
                const std::int64_t r = static_cast<std::uint16_t>(radius);
                const std::int64_t top = std::max<std::int64_t>(y - r, 0);
                const std::int64_t bottom = std::min<std::int64_t>(y + r, m_map.verticesY - 1);
                const std::int64_t left = std::max<std::int64_t>(x - r, 0);
                const std::int64_t right = std::min<std::int64_t>(x + r, m_map.verticesX - 1);
                for (std::int64_t i = top; i <= bottom; ++i) {
                    for (std::int64_t k = left; k <= right; ++k) {
                        if ((x - k) * (x - k) + (y - i) * (y - i) <= r * r) {
                            m_tiles[index(static_cast<std::int32_t>(k), static_cast<std::int32_t>(i))]
                                .revealed = true;
                        }
                    }
                }
            }

            void setHouse(std::int32_t scriptId, std::int32_t x, std::int32_t y) {
                if (scriptId < 0 || std::cmp_greater_equal(scriptId, m_rules.houses.size()) || !inMap(x, y)) {
                    return;
                }
                const auto& house = m_rules.houses[static_cast<std::size_t>(scriptId)];
                if (!house) {
                    return;
                }
                revealCircle(x, y, house->sight);
                for (std::size_t row = 0; row < data::kHousePlanSize; ++row) {
                    for (std::size_t column = 0; column < data::kHousePlanSize; ++column) {
                        if (house->plan[row][column] != data::HousePlanTile::None) {
                            setOwner(x + static_cast<std::int32_t>(column) -
                                         static_cast<std::int32_t>(data::kHousePlanPositionColumn),
                                     y + static_cast<std::int32_t>(row) -
                                         static_cast<std::int32_t>(data::kHousePlanPositionRow));
                        }
                    }
                }
            }

            [[nodiscard]] const MapPreviewRules::Unit* unitOf(std::int32_t scriptId) const noexcept {
                if (scriptId < 0 || std::cmp_greater_equal(scriptId, m_rules.units.size())) {
                    return nullptr;
                }
                const auto& unit = m_rules.units[static_cast<std::size_t>(scriptId)];
                return unit ? &*unit : nullptr;
            }

            void setUnit(std::int32_t scriptId, std::int32_t x, std::int32_t y) {
                const MapPreviewRules::Unit* unit = unitOf(scriptId);
                if (unit == nullptr || unit->animal || !inMap(x, y)) {
                    return;
                }
                setOwner(x, y);
                revealCircle(x, y, unit->sight);
            }

            // Members on their formation tiles; every member on the map reveals around the origin with the
            // sight of the SET_UNIT type of the same id, as Remake reads it (the group's own type past that
            // table).
            void setGroup(const data::MissionCommand& command) {
                const auto p = [&command](std::size_t index) { return command.param(index).value_or(-1); };
                const std::int32_t scriptId = p(0);
                const std::int32_t x = p(1);
                const std::int32_t y = p(2);
                const std::int32_t direction = p(3);
                const std::int32_t unitsPerRow = std::min(p(4), sim::kMaxGroupParameter);
                const std::int32_t count = std::min(p(5), sim::kMaxGroupParameter);
                if (scriptId < 0 || std::cmp_greater_equal(scriptId, m_rules.groups.size()) || !inMap(x, y)) {
                    return;
                }
                const auto& group = m_rules.groups[static_cast<std::size_t>(scriptId)];
                // Remake asserts on a bad direction or row width; the preview skips the group instead.
                if (!group || direction < 0 || direction >= sim::kDirectionCount || unitsPerRow <= 0) {
                    return;
                }
                const MapPreviewRules::Unit* sightUnit = unitOf(scriptId);
                const std::int16_t sight = sightUnit != nullptr ? sightUnit->sight : group->sight;
                for (std::int32_t i = 0; i < count; ++i) {
                    const sim::GroupPosition position =
                        sim::positionInGroup({x, y}, static_cast<sim::Direction>(direction), i, unitsPerRow,
                                             m_map.verticesX - 1, m_map.verticesY - 1);
                    if (position.fits) {
                        setOwner(position.tile.x, position.tile.y);
                        revealCircle(x, y, sight);
                    }
                }
            }

            const data::MapFile& m_map;
            const MapPreviewRules& m_rules;
            std::int32_t m_revealFor;
            std::int32_t m_hand = kNoHand;
            std::vector<PreviewTile> m_tiles;
            std::vector<std::optional<MapPreviewTile>> m_starts;
        };

        // Remake's sepia: the classic sepia matrix, then 40 % of it mixed with 60 % of the original.
        [[nodiscard]] data::Rgb8 sepia(data::Rgb8 c) noexcept {
            const auto tone = [&c](std::int32_t kr, std::int32_t kg, std::int32_t kb, std::uint8_t original) {
                const std::int32_t toned = std::min((kr * c.r + kg * c.g + kb * c.b + 500) / 1000, 255);
                return static_cast<std::uint8_t>((4 * toned + 6 * original + 5) / 10);
            };
            return {
                .r = tone(393, 769, 189, c.r), .g = tone(349, 686, 168, c.g), .b = tone(272, 534, 131, c.b)};
        }

        // KaM Remake's terrain lighting: the slope against the west and south neighbours, +-64 at most.
        // `height` is the map's height in tiles: the south neighbour of the last row is the row itself.
        [[nodiscard]] std::int32_t light(const data::MapFile& map, std::int32_t x, std::int32_t y,
                                         std::int32_t height) noexcept {
            const std::int32_t west = map.tileAt(std::max(x - 1, 0), y).height;
            const std::int32_t south = map.tileAt(x, std::min(y + 1, height - 1)).height;
            // (h - (south + west) / 2) / 22 clamped to -1..1, times 64; the quotient never ends in .5.
            const std::int32_t slope = 2 * map.tileAt(x, y).height - south - west;
            return std::clamp(roundDiv(slope * 16, 11), -64, 64);
        }

        [[nodiscard]] std::uint8_t lit(std::uint8_t channel, std::int32_t amount) noexcept {
            return static_cast<std::uint8_t>(std::clamp(channel + amount, 0, 255));
        }

    }

    MapPreviewRules makeMapPreviewRules(const SimData& data, std::vector<data::Rgb8> tileColors) {
        MapPreviewRules rules;
        rules.tileColors = std::move(tileColors);
        const sim::UnitDefinitions& units = data.unitDefinitions;
        rules.houses.resize(data::kHouseScriptIdCount);
        for (std::uint8_t id = 0; id < data::kHouseScriptIdCount; ++id) {
            if (const auto type = data.houseTypes.typeOfScriptId(id)) {
                rules.houses[id] = MapPreviewRules::House{
                    .plan = data.houseTypes.types[*type].plan,
                    .sight = *type < units.houseSight.size() ? units.houseSight[*type] : std::int16_t{0}};
            }
        }
        const auto unitOf =
            [&units](std::optional<std::size_t> type) -> std::optional<MapPreviewRules::Unit> {
            if (!type || *type >= units.types.types.size()) {
                return std::nullopt;
            }
            return MapPreviewRules::Unit{.animal = units.types.types[*type].kind == data::UnitKind::Animal,
                                         .sight = *type < units.stats.size() ? units.stats[*type].sight
                                                                             : std::int16_t{0}};
        };
        rules.units.resize(data::kUnitScriptUnitIdCount);
        for (std::uint8_t id = 0; id < data::kUnitScriptUnitIdCount; ++id) {
            rules.units[id] = unitOf(units.types.typeOfScriptUnitId(id));
        }
        rules.groups.resize(data::kUnitScriptGroupIdCount);
        for (std::uint8_t id = 0; id < data::kUnitScriptGroupIdCount; ++id) {
            rules.groups[id] = unitOf(units.types.typeOfScriptGroupId(id));
        }
        return rules;
    }

    MapPreview renderMapPreview(const data::MapFile& map, std::span<const data::MissionCommand> commands,
                                const MapPreviewRules& rules, int revealFor,
                                std::span<const data::Rgb8> handColors) {
        MapPreview preview;
        const std::int32_t width = map.verticesX - 1;
        const std::int32_t height = map.verticesY - 1;
        if (width <= 0 || height <= 0 ||
            map.tiles.size() !=
                static_cast<std::size_t>(map.verticesX) * static_cast<std::size_t>(map.verticesY)) {
            preview.starts.resize(handColors.size());
            return preview;
        }
        PreviewPass pass(map, rules, revealFor, handColors.size());
        for (const data::MissionCommand& command : commands) {
            pass.apply(command);
        }
        preview.starts = pass.takeStarts();

        MapPreviewImage& image = preview.image;
        image.width = width;
        image.height = height;
        image.rgba.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4);
        std::size_t out = 0;
        for (std::int32_t y = 0; y < height; ++y) {
            for (std::int32_t x = 0; x < width; ++x) {
                const PreviewTile& tile = pass.at(x, y);
                // An unrevealed tile stays black: Remake's 88 % black turns opaque in the sepia pass.
                data::Rgb8 color{};
                if (tile.revealed && tile.owner >= 0 && std::cmp_less(tile.owner, handColors.size())) {
                    color = handColors[static_cast<std::size_t>(tile.owner)];
                } else if (tile.revealed) {
                    const std::uint16_t terrain = map.tileAt(x, y).terrain;
                    const data::Rgb8 base =
                        terrain < rules.tileColors.size() ? rules.tileColors[terrain] : data::Rgb8{};
                    const std::int32_t amount = light(map, x, y, height);
                    color = {.r = lit(base.r, amount), .g = lit(base.g, amount), .b = lit(base.b, amount)};
                }
                const data::Rgb8 toned = sepia(color);
                image.rgba[out++] = toned.r;
                image.rgba[out++] = toned.g;
                image.rgba[out++] = toned.b;
                image.rgba[out++] = 255;
            }
        }
        return preview;
    }

    MapPreviewImage fitMapPreview(const MapPreviewImage& image, int side) {
        MapPreviewImage result;
        if (side < 1 || image.width < 1 || image.height < 1 ||
            image.rgba.size() !=
                static_cast<std::size_t>(image.width) * static_cast<std::size_t>(image.height) * 4) {
            return result;
        }
        int paintWidth = side;
        int paintHeight = side;
        if (image.width > image.height) {
            paintHeight = roundDivEven(std::int64_t{side} * image.height, image.width);
        } else {
            paintWidth = roundDivEven(std::int64_t{side} * image.width, image.height);
        }
        const int left = (side - paintWidth) / 2;
        const int top = (side - paintHeight) / 2;
        result.width = side;
        result.height = side;
        result.rgba.assign(static_cast<std::size_t>(side) * static_cast<std::size_t>(side) * 4, 0);
        for (int py = 0; py < paintHeight; ++py) {
            // The source pixel under the centre of the destination pixel.
            const auto sy =
                static_cast<std::size_t>((std::int64_t{2} * py + 1) * image.height / (2 * paintHeight));
            for (int px = 0; px < paintWidth; ++px) {
                const auto sx =
                    static_cast<std::size_t>((std::int64_t{2} * px + 1) * image.width / (2 * paintWidth));
                const std::size_t from = (sy * static_cast<std::size_t>(image.width) + sx) * 4;
                const std::size_t to = (static_cast<std::size_t>(top + py) * static_cast<std::size_t>(side) +
                                        static_cast<std::size_t>(left + px)) *
                                       4;
                std::copy_n(image.rgba.begin() + static_cast<std::ptrdiff_t>(from), 4,
                            result.rgba.begin() + static_cast<std::ptrdiff_t>(to));
            }
        }
        return result;
    }

}
