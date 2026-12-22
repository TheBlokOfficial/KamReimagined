#pragma once

#include <kr/content/map_document.hpp>

#include <cstdint>

// What a map locks for its players, as a world built from the document holds it. The lists are written by
// Stroke::setHouseLock, setUnitLock and setTradeLock. Unlock rules, which may open a locked house during a
// match, are not counted.
namespace kr::mapdoc {

    // The lock mode of house type `type` for `player`; a later entry wins and a release of all houses grants
    // every type. Default for a player or type the map says nothing about.
    [[nodiscard]] sim::HouseLock houseLock(const content::MapDocument& document, std::uint8_t player,
                                           std::uint8_t type) noexcept;

    // Whether `player` may not train or equip unit type `type`.
    [[nodiscard]] bool unitLocked(const content::MapDocument& document, std::uint8_t player,
                                  std::uint8_t type) noexcept;

    // Whether `player` may not trade ware id `ware`.
    [[nodiscard]] bool tradeLocked(const content::MapDocument& document, std::uint8_t player,
                                   std::uint8_t ware) noexcept;

}
