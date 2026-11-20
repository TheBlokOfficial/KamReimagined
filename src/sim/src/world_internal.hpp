#pragma once

#include <kr/sim/world.hpp>

#include <cstddef>
#include <cstdint>
#include <span>

namespace kr::sim {

    // Helpers shared by world.cpp, world_save.cpp and world_check.cpp.

    // Calls `visit(x, y)` for every tile of `plan` at house position (x, y) that lies inside `terrain`.
    template <class Visit>
    void forEachPlanTile(const Terrain& terrain, const data::HousePlan& plan, std::int32_t x, std::int32_t y,
                         Visit&& visit) {
        for (std::size_t row = 0; row < data::kHousePlanSize; ++row) {
            for (std::size_t column = 0; column < data::kHousePlanSize; ++column) {
                const std::int32_t tileX = x + static_cast<std::int32_t>(column) -
                                           static_cast<std::int32_t>(data::kHousePlanPositionColumn);
                const std::int32_t tileY = y + static_cast<std::int32_t>(row) -
                                           static_cast<std::int32_t>(data::kHousePlanPositionRow);
                if (plan[row][column] != data::HousePlanTile::None && terrain.containsTile(tileX, tileY)) {
                    visit(tileX, tileY);
                }
            }
        }
    }

    constexpr std::uint8_t lockBit(TileLock lock) noexcept {
        return static_cast<std::uint8_t>(1U << static_cast<unsigned>(lock));
    }

    // The locks a house's plan tiles may carry in `state` (ADR-0018 point 5), a lockBit each.
    constexpr std::uint8_t footprintLocks(BuildState state) noexcept {
        switch (state) {
        case BuildState::Fenced:
            return static_cast<std::uint8_t>(lockBit(TileLock::Fenced) | lockBit(TileLock::Digged));
        case BuildState::Wood:
            return lockBit(TileLock::Digged);
        case BuildState::Stone:
            // The tiles turn House at the first hit in Stone, not at the switch to Stone (S2, S15).
            return static_cast<std::uint8_t>(lockBit(TileLock::Digged) | lockBit(TileLock::House));
        case BuildState::Done:
            return lockBit(TileLock::House);
        }
        return 0;
    }

    inline constexpr std::uint8_t kFootprintLocks =
        footprintLocks(BuildState::Fenced) | lockBit(TileLock::House);

    // A bit per hand in a World::m_enemies row.
    inline constexpr std::uint32_t kAllHands = (1U << kMaxPlayers) - 1U;

    [[nodiscard]] inline bool isUnitOwner(std::uint8_t owner) noexcept {
        return owner < kMaxPlayers || owner == kNatureOwner;
    }

    // Load-time invariant checks of World::visitFields, defined in world_check.cpp.
    bool housesMatchTerrain(const Terrain& terrain, const Pool<House>& houses,
                            const data::HouseTypeTable& types, std::span<const data::HouseEconomy> economy);
    bool unitsMatchGroups(const Terrain& terrain, const Pool<Unit>& units, const Pool<Group>& groups,
                          const Pool<House>& houses, const UnitDefinitions& definitions);

}
