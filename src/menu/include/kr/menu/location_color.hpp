#pragma once

#include <kr/content/map_locations.hpp>
#include <kr/data/palette.hpp>

#include <cstddef>
#include <optional>
#include <span>

namespace kr::menu {

    // A location's flag colour: its .dat colour, else the default of its index `loc` (black past the end of
    // `defaults`). A palette index is resolved through `palette` when the game loaded it.
    [[nodiscard]] data::Rgb8 locationColor(const content::LocationColor& color, std::size_t loc,
                                           std::span<const data::Rgb8> defaults,
                                           const std::optional<data::Palette>& palette);

}
