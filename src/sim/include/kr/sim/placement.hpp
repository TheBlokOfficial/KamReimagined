#pragma once

#include <kr/sim/direction.hpp>

#include <concepts>
#include <cstdint>
#include <optional>

// Unit placement rules (ADR-0008 point 3), shared by the mission import, recruitment and orders. Pure
// functions: what counts as a free tile is the caller's predicate, so these rules do not depend on
// passability or occupancy.
namespace kr::sim {

    // Number of spiral candidates KaM Remake tries around a requested tile (MAX_UNITS_AROUND_HOUSE + 1):
    // the tile itself, the full rings of radius 1..3 and the first two tiles of radius 4.
    inline constexpr std::int32_t kSpiralSize = 51;
    // Bound of positionFromIndex: the rings of radius 0..kMaxSpiralRadius, far beyond any search depth
    // (GetClosestTile searches 256, movement.json walk.closestTileDepth at most 4096).
    inline constexpr std::int32_t kMaxSpiralRadius = 1024;
    inline constexpr std::int32_t kMaxSpiralIndex =
        (2 * kMaxSpiralRadius + 1) * (2 * kMaxSpiralRadius + 1) - 1;

    // Largest SET_GROUP count and units-per-row: KaM Remake passes both as Word.
    inline constexpr std::int32_t kMaxGroupParameter = 65535;

    // Candidate `index` of the search spiral around `origin`. Rings go clockwise from the top middle tile:
    // (0,-r), right to (r,-r), down to (r,r), left to (-r,r), up to (-r,-r), right to (-1,-r).
    // Precondition: 0 <= index <= kMaxSpiralIndex.
    [[nodiscard]] TilePos positionFromIndex(TilePos origin, std::int32_t index) noexcept;

    // KaM Remake's TileInMapCoords. Its tiles 1..MapX - 1 are all of ours, 0..width - 1, since our tile
    // width is MapX - 1 (the Remake's MapX counts vertices). `mapWidth` and `mapHeight` are in tiles.
    [[nodiscard]] constexpr bool isPlaceableTile(TilePos tile, std::int32_t mapWidth,
                                                 std::int32_t mapHeight) noexcept {
        return tile.x >= 0 && tile.x < mapWidth && tile.y >= 0 && tile.y < mapHeight;
    }

    // Offset of member `index` from the group origin. The leader (index 0) stands on the origin, the rest
    // fill rows of `unitsPerRow` from the left, the front row around the leader; rows stack behind it. Equal
    // to KaM Remake's GetPositionInGroup2, with the rotation done by an integer matrix instead of sin/cos.
    // Precondition: 0 <= index <= kMaxGroupParameter, 1 <= unitsPerRow <= kMaxGroupParameter.
    [[nodiscard]] TilePos groupOffset(Direction dir, std::int32_t index, std::int32_t unitsPerRow) noexcept;

    struct GroupPosition {
        TilePos tile;      // clamped to the placeable tiles
        bool fits = false; // false: the unclamped tile is not placeable and the member is skipped
    };

    // Tile of member `index` of a group at `origin`. Precondition: as groupOffset, origin within the map.
    [[nodiscard]] GroupPosition positionInGroup(TilePos origin, Direction dir, std::int32_t index,
                                                std::int32_t unitsPerRow, std::int32_t mapWidth,
                                                std::int32_t mapHeight) noexcept;

    // First of the `depth` spiral candidates around `desired` that is placeable and accepted by `isFree`, or
    // none. Off-map candidates are skipped without calling `isFree` and without shifting later indices. The
    // caller's predicate combines passability for the unit type, a free tile and the WalkConnect area of
    // `desired`. The default depth is the placement around a house or mission tile; orders search
    // walk.closestTileDepth (256, KaM Remake GetClosestTile, ADR-0009 pkt 6). Precondition:
    // 0 <= depth <= kMaxSpiralIndex + 1.
    template <class Predicate>
        requires std::predicate<Predicate&, TilePos>
    [[nodiscard]] std::optional<TilePos> findPlace(TilePos desired, std::int32_t mapWidth,
                                                   std::int32_t mapHeight, Predicate&& isFree,
                                                   std::int32_t depth = kSpiralSize) {
        for (std::int32_t index = 0; index < depth; ++index) {
            const TilePos candidate = positionFromIndex(desired, index);
            if (isPlaceableTile(candidate, mapWidth, mapHeight) && isFree(candidate)) {
                return candidate;
            }
        }
        return std::nullopt;
    }

}
