#include <kr/sim/passability.hpp>

#include <cstdlib>

namespace kr::sim {

    namespace {

        // KaM Remake thresholds of CheckHeightPass(hpWalking), in Remake height units.
        constexpr std::int32_t kWalkStep = 25;
        constexpr std::int32_t kWalkStepWide = 50;

        [[nodiscard]] bool stepBelow(std::int32_t a, std::int32_t b, std::int32_t remakeThreshold,
                                     HeightScale scale) noexcept {
            const std::int32_t step = std::abs(a - b);
            switch (scale) {
            case HeightScale::Remake:
                return step < remakeThreshold;
            case HeightScale::Terrain:
                return step * 10 < remakeThreshold * 17;
            }
            return false;
        }

        [[nodiscard]] TileBase derivedBase(const TileSurroundings& tile,
                                           const PassabilityRules& rules) noexcept {
            std::uint8_t lowest = tile.cornerKinds[0];
            bool layered = false;
            for (const std::uint8_t kind : tile.cornerKinds) {
                layered = layered || kind != tile.cornerKinds[0];
                if (rules.kindOrder(kind) < rules.kindOrder(lowest)) {
                    lowest = kind;
                }
            }
            return {layered, rules.kindFlags(lowest)};
        }

        // KaM Remake TileHasParameter: a plain tile asks its base tile; a layered one needs the flag on 3 of
        // its 4 corners (2 suffice with allowTwoCorners when the base has it), and lava or abyss on any
        // corner takes everything.
        [[nodiscard]] bool tileHas(const TileSurroundings& tile, const TileBase& base, KindFlags flag,
                                   bool allowTwoCorners, const PassabilityRules& rules) noexcept {
            const bool baseHas = (base.flags & flag) != 0;
            if (!base.layered) {
                return baseHas;
            }
            int corners = 0;
            for (const std::uint8_t kind : tile.cornerKinds) {
                if (rules.impassableCorner(kind)) {
                    return false;
                }
                corners += (rules.kindFlags(kind) & flag) != 0 ? 1 : 0;
            }
            return corners >= 3 || (allowTwoCorners && corners == 2 && baseHas);
        }

        // KaM Remake gives the four flags only to tiles locked by nothing, a fence, field work or road work.
        [[nodiscard]] bool lockAllowsUnits(TileLock lock) noexcept {
            switch (lock) {
            case TileLock::None:
                return true;
            case TileLock::House:
                return false;
            }
            return false;
        }

    }

    PassabilityRules::PassabilityRules(const data::TerrainKindTable& kinds,
                                       std::span<const data::MapElement, data::kMapElementCount> objects) {
        m_kinds.reserve(kinds.kinds.size());
        for (const data::TerrainKindInfo& info : kinds.kinds) {
            const auto flags =
                static_cast<KindFlags>((info.walkable ? kKindWalkable : 0U) | (info.water ? kKindWater : 0U) |
                                       (info.sand ? kKindSand : 0U) | (info.soil ? kKindSoil : 0U));
            m_kinds.push_back({flags, info.impassableCorner, info.base.order});
        }
        for (std::size_t object = 0; object < data::kMapElementCount; ++object) {
            m_allBlocked[object] = objects[object].allBlocked;
            m_diagonalBlocked[object] = objects[object].diagonalBlocked;
        }
    }

    KindFlags PassabilityRules::kindFlags(std::uint8_t kind) const noexcept {
        return kind < m_kinds.size() ? m_kinds[kind].flags : KindFlags{0};
    }

    bool PassabilityRules::impassableCorner(std::uint8_t kind) const noexcept {
        return kind < m_kinds.size() && m_kinds[kind].impassableCorner;
    }

    std::int16_t PassabilityRules::kindOrder(std::uint8_t kind) const noexcept {
        return kind < m_kinds.size() ? m_kinds[kind].order : std::int16_t{0};
    }

    bool PassabilityRules::allBlocked(std::uint8_t object) const noexcept {
        return m_allBlocked[object];
    }

    bool PassabilityRules::diagonalBlocked(std::uint8_t object) const noexcept {
        return m_diagonalBlocked[object];
    }

    bool heightAllowsWalking(const std::array<std::int32_t, 4>& cornerHeights, HeightScale scale) noexcept {
        // The Remake's vertex names [1 2 / 3 4]; its two wide checks (right edge, NE-SW diagonal) are kept
        // as they are, asymmetric (unit-placement.md O1).
        const std::int32_t h1 = cornerHeights[0];
        const std::int32_t h2 = cornerHeights[1];
        const std::int32_t h4 = cornerHeights[2];
        const std::int32_t h3 = cornerHeights[3];
        return stepBelow(h1, h2, kWalkStep, scale) && stepBelow(h3, h4, kWalkStep, scale) &&
               stepBelow(h3, h1, kWalkStep, scale) && stepBelow(h4, h2, kWalkStepWide, scale) &&
               stepBelow(h1, h4, kWalkStep, scale) && stepBelow(h3, h2, kWalkStepWide, scale);
    }

    PassabilityMask computePassability(const TileSurroundings& tile, const PassabilityRules& rules) noexcept {
        if (!lockAllowsUnits(tile.lock)) {
            return 0;
        }
        const TileBase base = tile.base ? *tile.base : derivedBase(tile, rules);
        const bool open = !rules.allBlocked(tile.object);
        const bool gentle = heightAllowsWalking(tile.cornerHeights, tile.heightScale);
        // Wolves run over roads; crabs keep off them and off finished dig sites (ROAD_LIKE_OVERLAYS).
        const bool roadLike = tile.overlay == TileOverlay::Dig4 || tile.overlay == TileOverlay::Road;

        PassabilityMask mask = 0;
        if (open && gentle && tileHas(tile, base, kKindWalkable, true, rules)) {
            mask = static_cast<PassabilityMask>(mask | passabilityBit(Passability::Walk));
        }
        if (open && gentle && !tile.cropField && tileHas(tile, base, kKindSoil, false, rules)) {
            mask = static_cast<PassabilityMask>(mask | passabilityBit(Passability::Wolf));
        }
        // Fish swim under objects and ignore slopes.
        if (tileHas(tile, base, kKindWater, false, rules)) {
            mask = static_cast<PassabilityMask>(mask | passabilityBit(Passability::Fish));
        }
        if (open && gentle && !roadLike && !tile.cropField && tileHas(tile, base, kKindSand, false, rules)) {
            mask = static_cast<PassabilityMask>(mask | passabilityBit(Passability::Crab));
        }
        return mask;
    }

    TileSurroundings tileSurroundings(const Terrain& terrain, std::int32_t x, std::int32_t y,
                                      HeightScale scale) noexcept {
        static constexpr std::array<std::int32_t, 4> kCornerX{0, 1, 1, 0};
        static constexpr std::array<std::int32_t, 4> kCornerY{0, 0, 1, 1};
        TileSurroundings tile;
        for (std::size_t corner = 0; corner < 4; ++corner) {
            const std::int32_t vx = x + kCornerX[corner];
            const std::int32_t vy = y + kCornerY[corner];
            tile.cornerKinds[corner] = static_cast<std::uint8_t>(terrain.kindAt(vx, vy));
            tile.cornerHeights[corner] = terrain.heightAt(vx, vy);
        }
        tile.heightScale = scale;
        tile.object = terrain.objectAt(x, y);
        tile.overlay = terrain.overlayAt(x, y);
        tile.lock = terrain.lockAt(x, y);
        tile.base = decodeTileBase(terrain.tileBaseAt(x, y));
        return tile;
    }

}
