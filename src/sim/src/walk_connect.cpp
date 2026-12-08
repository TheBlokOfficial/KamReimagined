#include <kr/sim/walk_connect.hpp>

#include <algorithm>
#include <cassert>

namespace kr::sim {

    namespace {

        struct Step {
            std::int32_t dx;
            std::int32_t dy;
        };

        constexpr std::array<Step, 8> kNeighbours{
            {{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1}}};

        struct Grid {
            std::int32_t width;
            std::int32_t height;

            [[nodiscard]] std::size_t index(std::int32_t x, std::int32_t y) const noexcept {
                return static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                       static_cast<std::size_t>(x);
            }
        };

    }

    AreaId labelWalkConnect(std::int32_t width, std::int32_t height, std::span<const PassabilityMask> flags,
                            Passability passability, std::span<const std::uint8_t> diagonalBlocked,
                            std::span<AreaId> areas) {
        const Grid grid{width, height};
        [[maybe_unused]] const std::size_t tiles =
            static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
        assert(flags.size() == tiles && diagonalBlocked.size() == tiles && areas.size() == tiles);
        std::fill(areas.begin(), areas.end(), kNoArea);
        const PassabilityMask bit = passabilityBit(passability);
        const bool diagonals = passability != Passability::WalkRoad;
        const auto open = [&](std::size_t tile) {
            return (flags[tile] & bit) != 0 && areas[tile] == kNoArea;
        };

        AreaId count = 0;
        std::vector<std::size_t> stack;
        for (std::int32_t y = 0; y < height; ++y) {
            for (std::int32_t x = 0; x < width; ++x) {
                const std::size_t start = grid.index(x, y);
                if (!open(start)) {
                    continue;
                }
                const AreaId id = count + 1;
                areas[start] = id;
                stack.push_back(start);
                std::size_t size = 0;
                while (!stack.empty()) {
                    const std::size_t tile = stack.back();
                    stack.pop_back();
                    ++size;
                    const auto tx = static_cast<std::int32_t>(tile % static_cast<std::size_t>(width));
                    const auto ty = static_cast<std::int32_t>(tile / static_cast<std::size_t>(width));
                    for (const Step step : kNeighbours) {
                        if (!diagonals && step.dx != 0 && step.dy != 0) {
                            continue;
                        }
                        const std::int32_t nx = tx + step.dx;
                        const std::int32_t ny = ty + step.dy;
                        if (nx < 0 || ny < 0 || nx >= width || ny >= height || !open(grid.index(nx, ny))) {
                            continue;
                        }
                        if (!canStepDiagonal(diagonalBlocked, width, {tx, ty}, {nx, ny})) {
                            continue;
                        }
                        areas[grid.index(nx, ny)] = id;
                        stack.push_back(grid.index(nx, ny));
                    }
                }
                if (size > 1) {
                    count = id;
                } else {
                    areas[start] = kNoArea; // the Remake's flood fill drops single-tile islands
                }
            }
        }
        return count;
    }

    void PassabilityCache::rebuild(const Terrain& terrain, const PassabilityRules& rules, HeightScale scale,
                                   std::span<const std::uint32_t> cropTiles) {
        m_width = terrain.width();
        m_height = terrain.height();
        const std::size_t tiles = static_cast<std::size_t>(m_width) * static_cast<std::size_t>(m_height);
        m_flags.assign(tiles, 0);
        m_diagonalBlocked.assign(tiles, 0);
        m_cropField.assign(tiles, 0);
        for (const std::uint32_t tile : cropTiles) {
            assert(tile < tiles);
            m_cropField[tile] = 1;
        }
        for (std::int32_t y = 0; y < m_height; ++y) {
            for (std::int32_t x = 0; x < m_width; ++x) {
                recomputeTile(terrain, rules, x, y, scale);
            }
        }
        relabel();
    }

    bool PassabilityCache::update(const Terrain& terrain, const PassabilityRules& rules, TileRect rect,
                                  HeightScale scale) {
        assert(terrain.width() == m_width && terrain.height() == m_height);
        bool changed = false;
        for (std::int32_t y = std::max(rect.y0, 0); y < std::min(rect.y1, m_height); ++y) {
            for (std::int32_t x = std::max(rect.x0, 0); x < std::min(rect.x1, m_width); ++x) {
                changed = recomputeTile(terrain, rules, x, y, scale) || changed;
            }
        }
        // A local relabel (as the Remake tries) would save little on our map sizes and risk ids that differ
        // from a rebuild.
        if (changed) {
            relabel();
        }
        return changed;
    }

    bool PassabilityCache::recomputeTile(const Terrain& terrain, const PassabilityRules& rules,
                                         std::int32_t x, std::int32_t y, HeightScale scale) {
        const std::size_t tile = index(x, y);
        TileSurroundings surroundings = tileSurroundings(terrain, x, y, scale);
        surroundings.cropField = m_cropField[tile] != 0;
        const PassabilityMask flags = computePassability(surroundings, rules);
        const std::uint8_t diagonal = rules.diagonalBlocked(terrain.objectAt(x, y)) ? 1 : 0;
        const bool changed = flags != m_flags[tile] || diagonal != m_diagonalBlocked[tile];
        m_flags[tile] = flags;
        m_diagonalBlocked[tile] = diagonal;
        return changed;
    }

    void PassabilityCache::relabel() {
        for (std::size_t passability = 0; passability < kPassabilityCount; ++passability) {
            m_areas[passability].resize(m_flags.size());
            m_areaCounts[passability] =
                labelWalkConnect(m_width, m_height, m_flags, static_cast<Passability>(passability),
                                 m_diagonalBlocked, m_areas[passability]);
        }
    }

}
