#include <kr/content/map_locations.hpp>
#include <kr/sim/house.hpp>

#include <algorithm>
#include <cstddef>
#include <string_view>

namespace kr::content {

    std::vector<data::Rgb8> colorsAwayFrom(std::span<const data::Rgb8> palette,
                                           std::span<const data::Rgb8> fixedColors) {
        // distance < 0.15 on a 0..1 scale, as integers: sum of squares / 255^2 < 0.0225.
        constexpr long kLimit = 225L * 255L * 255L;
        const auto close = [](const data::Rgb8& a, const data::Rgb8& b) {
            const long dr = a.r - b.r;
            const long dg = a.g - b.g;
            const long db = a.b - b.b;
            return (dr * dr + dg * dg + db * db) * 10000L < kLimit;
        };
        std::vector<data::Rgb8> result;
        for (const data::Rgb8& color : palette) {
            bool near = false;
            for (const data::Rgb8& fixed : fixedColors) {
                near = near || close(color, fixed);
            }
            if (!near) {
                result.push_back(color);
            }
        }
        return result;
    }

    data::Rgb8 locationColor(const LocationColor& color, std::size_t loc,
                             std::span<const data::Rgb8> defaults,
                             const std::optional<data::Palette>& palette) {
        switch (color.kind) {
        case LocationColor::Kind::Rgb:
            return color.rgb;
        case LocationColor::Kind::Palette:
            if (palette) {
                return (*palette)[static_cast<std::size_t>(color.paletteIndex) & 0xFF];
            }
            break;
        case LocationColor::Kind::Default:
            break;
        }
        return loc < defaults.size() ? defaults[loc] : data::Rgb8{};
    }

    std::vector<data::Rgb8> selectableColors(const MapLocations& map, std::span<const data::Rgb8> choices,
                                             std::span<const data::Rgb8> defaults,
                                             const std::optional<data::Palette>& palette) {
        std::vector<data::Rgb8> aiColors;
        for (std::size_t loc = 0; loc < map.locations.size(); ++loc) {
            const LocationInfo& info = map.locations[loc];
            if (!info.canBeHuman && (info.canBeClassicAI || info.canBeAdvancedAI)) {
                aiColors.push_back(locationColor(info.color, loc, defaults, palette));
            }
        }
        return colorsAwayFrom(choices, aiColors);
    }

    int declaredPlayerCount(std::span<const data::MissionCommand> commands) {
        for (const data::MissionCommand& command : commands) {
            if (command.name == "SET_MAX_PLAYER") {
                return std::clamp(command.param(0).value_or(0), 0, static_cast<int>(sim::kMaxPlayers));
            }
        }
        return 0;
    }

    MapLocations readMapLocations(std::span<const data::MissionCommand> commands, int locCount) {
        const auto count = static_cast<std::size_t>(locCount > 0 ? locCount : 0);
        MapLocations result;
        result.locations.resize(count);
        result.allied.assign(count, std::vector<bool>(count, false));

        const auto inRange = [locCount](std::int32_t index) { return index >= 0 && index < locCount; };
        int current = -1; // SET_CURR_PLAYER; per-player commands before it have no target

        // The location a command names; -1 stands for the current one, in range or not, and so does a missing
        // parameter, which Remake's parser reads as -1 (MP maps write a bare SET_USER_PLAYER).
        const auto target = [&](const data::MissionCommand& command) -> int {
            const std::int32_t value = command.param(0).value_or(-1);
            const int index = value == -1 ? current : value;
            return inRange(index) ? index : -1;
        };

        for (const data::MissionCommand& command : commands) {
            const std::string_view name = command.name;
            if (name == "SET_CURR_PLAYER") {
                current = command.param(0).value_or(-1);
            } else if (name == "SET_HUMAN_PLAYER") {
                // Remake takes the parameter literally here; -1 is not special.
                const auto index = command.param(0);
                if (index && inRange(*index)) {
                    result.defaultHuman = *index;
                    result.locations[static_cast<std::size_t>(*index)].canBeHuman = true;
                }
            } else if (name == "SET_USER_PLAYER") {
                if (const int index = target(command); index >= 0) {
                    result.locations[static_cast<std::size_t>(index)].canBeHuman = true;
                }
            } else if (name == "SET_AI_PLAYER") {
                if (const int index = target(command); index >= 0) {
                    result.locations[static_cast<std::size_t>(index)].canBeClassicAI = true;
                }
            } else if (name == "SET_ADVANCED_AI_PLAYER") {
                if (const int index = target(command); index >= 0) {
                    result.locations[static_cast<std::size_t>(index)].canBeAdvancedAI = true;
                }
            } else if (inRange(current)) {
                LocationInfo& location = result.locations[static_cast<std::size_t>(current)];
                const auto value = command.param(0);
                if (name == "SET_ALLIANCE" && value && inRange(*value) && *value != current) {
                    result.allied[static_cast<std::size_t>(current)][static_cast<std::size_t>(*value)] =
                        command.param(1) == 1;
                } else if (name == "SET_MAP_COLOR" && value) {
                    location.color = {.kind = LocationColor::Kind::Palette, .paletteIndex = *value & 0xFF};
                } else if (name == "SET_RGB_COLOR" && value) {
                    const auto bgr = static_cast<std::uint32_t>(*value);
                    location.color = {.kind = LocationColor::Kind::Rgb,
                                      .rgb = {.r = static_cast<std::uint8_t>(bgr & 0xFFU),
                                              .g = static_cast<std::uint8_t>((bgr >> 8U) & 0xFFU),
                                              .b = static_cast<std::uint8_t>((bgr >> 16U) & 0xFFU)}};
                }
            }
        }
        return result;
    }

}
