#include <kr/sim/passability.hpp>
#include <kr/sim/world.hpp>

#include <cstdlib>

namespace kr::sim {

    namespace {

        // Tile corner offsets, clockwise from the top left (TileSurroundings order).
        constexpr std::array<std::int32_t, 4> kCornerX{0, 1, 1, 0};
        constexpr std::array<std::int32_t, 4> kCornerY{0, 0, 1, 1};

        // KaM Remake thresholds of CheckHeightPass(hpWalking), in Remake height units.
        constexpr std::int32_t kWalkStep = 25;

        [[nodiscard]] bool stepBelow(std::int32_t a, std::int32_t b, std::int32_t threshold) noexcept {
            return std::abs(a - b) < threshold;
        }

        [[nodiscard]] std::int32_t inRemakeUnits(std::int32_t height, HeightScale scale) noexcept {
            return scale == HeightScale::Terrain ? remakeHeightOf(height) : height;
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

        // A deposit tile has one look whatever its corners (economy-g3-production.md D1).
        [[nodiscard]] TileBase effectiveBase(const TileSurroundings& tile,
                                             const PassabilityRules& rules) noexcept {
            if (const std::optional<KindFlags> flags = rules.depositFlags(tile.deposit)) {
                return {false, *flags};
            }
            return tile.base ? *tile.base : derivedBase(tile, rules);
        }

        // KaM Remake TileHasParameter: a plain tile asks its base tile; a layered one needs the flag on 3 of
        // its 4 corners (2 suffice with allowTwoCorners when the base has it), lava or abyss on any corner
        // takes everything, and a noRoadCorner corner takes Roadable.
        [[nodiscard]] bool tileHas(const TileSurroundings& tile, const TileBase& base, KindFlags flag,
                                   bool allowTwoCorners, const PassabilityRules& rules) noexcept {
            const bool baseHas = (base.flags & flag) != 0;
            if (!base.layered) {
                return baseHas;
            }
            int corners = 0;
            for (const std::uint8_t kind : tile.cornerKinds) {
                if (rules.impassableCorner(kind) || (flag == kKindRoadable && rules.noRoadCorner(kind))) {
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
            case TileLock::Fenced:
            case TileLock::RoadWork:
            case TileLock::FieldWork:
                return true;
            case TileLock::House:
            case TileLock::Digged:
                return false;
            }
            return false;
        }

    }

    PassabilityRules::PassabilityRules(const data::TerrainKindTable& kinds,
                                       std::span<const data::MapElement, data::kMapElementCount> objects,
                                       const data::DepositTable& deposits) {
        m_kinds.reserve(kinds.kinds.size());
        for (const data::TerrainKindInfo& info : kinds.kinds) {
            const auto flags =
                static_cast<KindFlags>((info.walkable ? kKindWalkable : 0U) | (info.water ? kKindWater : 0U) |
                                       (info.sand ? kKindSand : 0U) | (info.soil ? kKindSoil : 0U) |
                                       (info.roadable ? kKindRoadable : 0U));
            m_kinds.push_back(
                {flags, info.impassableCorner, info.noRoadCorner, info.factorable, info.base.order});
        }
        for (std::size_t object = 0; object < data::kMapElementCount; ++object) {
            m_allBlocked[object] = objects[object].allBlocked;
            m_diagonalBlocked[object] = objects[object].diagonalBlocked;
            m_canBeRemoved[object] = objects[object].canBeRemoved;
        }
        for (const data::DepositEntry& entry : deposits.entries) {
            const std::uint8_t raw = encodeDeposit(entry.deposit);
            if (raw == kDepositNone || !isValidDeposit(raw)) {
                continue;
            }
            // Entries of one deposit differ only in look; flags() picks the deposit's flags.
            const data::DepositFlags info = deposits.flags(entry.deposit);
            m_depositFlags[raw] =
                static_cast<KindFlags>((info.walkable ? kKindWalkable : 0U) | (info.water ? kKindWater : 0U) |
                                       (info.sand ? kKindSand : 0U) | (info.soil ? kKindSoil : 0U) |
                                       (info.roadable ? kKindRoadable : 0U));
        }
    }

    KindFlags PassabilityRules::kindFlags(std::uint8_t kind) const noexcept {
        return kind < m_kinds.size() ? m_kinds[kind].flags : KindFlags{0};
    }

    std::optional<KindFlags> PassabilityRules::depositFlags(std::uint8_t deposit) const noexcept {
        return deposit < m_depositFlags.size() ? m_depositFlags[deposit] : std::nullopt;
    }

    bool PassabilityRules::impassableCorner(std::uint8_t kind) const noexcept {
        return kind < m_kinds.size() && m_kinds[kind].impassableCorner;
    }

    bool PassabilityRules::noRoadCorner(std::uint8_t kind) const noexcept {
        return kind < m_kinds.size() && m_kinds[kind].noRoadCorner;
    }

    bool PassabilityRules::factorable(std::uint8_t kind) const noexcept {
        return kind < m_kinds.size() && m_kinds[kind].factorable;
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

    bool PassabilityRules::canBeRemoved(std::uint8_t object) const noexcept {
        return m_canBeRemoved[object];
    }

    bool heightAllowsWalking(const std::array<std::int32_t, 4>& cornerHeights, HeightScale scale) noexcept {
        return slopeBelow(cornerHeights, scale, kWalkStep);
    }

    bool slopeBelow(const std::array<std::int32_t, 4>& cornerHeights, HeightScale scale,
                    std::int32_t limit) noexcept {
        // The Remake's vertex names [1 2 / 3 4]; its two wide checks (right edge, NE-SW diagonal) are kept
        // as they are, asymmetric (unit-placement.md O1).
        const std::int32_t h1 = inRemakeUnits(cornerHeights[0], scale);
        const std::int32_t h2 = inRemakeUnits(cornerHeights[1], scale);
        const std::int32_t h4 = inRemakeUnits(cornerHeights[2], scale);
        const std::int32_t h3 = inRemakeUnits(cornerHeights[3], scale);
        const std::int32_t wide = 2 * limit;
        return stepBelow(h1, h2, limit) && stepBelow(h3, h4, limit) && stepBelow(h3, h1, limit) &&
               stepBelow(h4, h2, wide) && stepBelow(h1, h4, limit) && stepBelow(h3, h2, wide);
    }

    PassabilityMask computePassability(const TileSurroundings& tile, const PassabilityRules& rules) noexcept {
        if (!lockAllowsUnits(tile.lock)) {
            return 0;
        }
        const TileBase base = effectiveBase(tile, rules);
        const bool open = !rules.allBlocked(tile.object);
        const bool gentle = heightAllowsWalking(tile.cornerHeights, tile.heightScale);
        // Wolves run over roads; crabs keep off them and off finished dig sites (ROAD_LIKE_OVERLAYS).
        const bool roadLike = tile.overlay == TileOverlay::Dig4 || tile.overlay == TileOverlay::Road;

        PassabilityMask mask = 0;
        if (open && gentle && tileHas(tile, base, kKindWalkable, true, rules)) {
            mask = static_cast<PassabilityMask>(mask | passabilityBit(Passability::Walk));
            if (tile.overlay == TileOverlay::Road) {
                mask = static_cast<PassabilityMask>(mask | passabilityBit(Passability::WalkRoad));
            }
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

    bool tileRoadable(const TileSurroundings& tile, const PassabilityRules& rules) noexcept {
        const TileBase base = effectiveBase(tile, rules);
        return tileHas(tile, base, kKindRoadable, false, rules);
    }

    bool tileIsSoil(const TileSurroundings& tile, const PassabilityRules& rules) noexcept {
        const TileBase base = effectiveBase(tile, rules);
        return tileHas(tile, base, kKindSoil, false, rules);
    }

    TileSurroundings tileSurroundings(const Terrain& terrain, std::int32_t x, std::int32_t y,
                                      HeightScale scale) noexcept {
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
        tile.deposit = terrain.depositAt(x, y);
        return tile;
    }

    TileSurroundings playerSurroundings(const World& world, std::uint8_t hand, TilePos tile) noexcept {
        TileSurroundings ground = tileSurroundings(world.terrain(), tile.x, tile.y, HeightScale::Terrain);
        const FogState& fog = world.fog();
        const bool explored = fog.isExplored(hand, tile);
        // Nothing remembered differs from live, so an explored tile reads live.
        if (explored && fog.seenTiles(hand).empty() && fog.seenVertices(hand).empty()) {
            return ground;
        }
        const SeenTile look = world.playerTile(hand, tile);
        ground.object = look.object;
        ground.overlay = look.overlay;
        ground.lock = look.lock;
        ground.deposit = look.deposit;
        if (explored) {
            for (std::size_t corner = 0; corner < 4; ++corner) {
                const SeenVertex vertex =
                    world.seenVertex(hand, {tile.x + kCornerX[corner], tile.y + kCornerY[corner]});
                ground.cornerKinds[corner] = static_cast<std::uint8_t>(vertex.kind);
                ground.cornerHeights[corner] = vertex.height;
            }
        }
        return ground;
    }

}
