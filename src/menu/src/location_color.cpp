#include <kr/menu/location_color.hpp>

namespace kr::menu {

    data::Rgb8 locationColor(const content::LocationColor& color, std::size_t loc,
                             std::span<const data::Rgb8> defaults,
                             const std::optional<data::Palette>& palette) {
        switch (color.kind) {
        case content::LocationColor::Kind::Rgb:
            return color.rgb;
        case content::LocationColor::Kind::Palette:
            if (palette) {
                return (*palette)[static_cast<std::size_t>(color.paletteIndex) & 0xFF];
            }
            break;
        case content::LocationColor::Kind::Default:
            break;
        }
        return loc < defaults.size() ? defaults[loc] : data::Rgb8{};
    }

}
