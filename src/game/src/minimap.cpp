#include "minimap.hpp"

#include <kr/game/fog_texture.hpp>
#include <kr/render/terrain_shading.hpp>

#include <algorithm>
#include <bit>
#include <cmath>
#include <utility>

namespace kr::game {

    namespace {

        std::int32_t clampTo(std::int32_t value, std::int32_t low, std::int32_t high) noexcept {
            return std::max(low, std::min(value, high));
        }

        MinimapFrame wholeMapFrame(std::int32_t mapWidth, std::int32_t mapHeight) noexcept {
            return {0, 0, mapWidth, mapHeight};
        }

        // `length` tiles along one axis around [low, high], clamped into [0, mapSize).
        void centreAxis(std::int32_t low, std::int32_t high, std::int32_t length, std::int32_t mapSize,
                        std::int32_t& start) noexcept {
            start = clampTo((low + high + 1 - length) / 2, 0, mapSize - length);
        }

        MinimapFrame frameAround(const ExploredBox& box, std::int32_t mapWidth, std::int32_t mapHeight,
                                 const data::MinimapSettings& settings) noexcept {
            MinimapFrame frame;
            frame.width =
                std::min(std::max(box.x1 - box.x0 + 1 + 2 * settings.margin, settings.minimumSize), mapWidth);
            frame.height = std::min(std::max(box.y1 - box.y0 + 1 + 2 * settings.margin, settings.minimumSize),
                                    mapHeight);
            centreAxis(box.x0, box.x1, frame.width, mapWidth, frame.x);
            centreAxis(box.y0, box.y1, frame.height, mapHeight, frame.y);
            return frame;
        }

        bool contains(const MinimapFrame& frame, const ExploredBox& box) noexcept {
            return box.x0 >= frame.x && box.y0 >= frame.y && box.x1 < frame.x + frame.width &&
                   box.y1 < frame.y + frame.height;
        }

        MinimapFrame join(const MinimapFrame& a, const MinimapFrame& b) noexcept {
            const std::int32_t x0 = std::min(a.x, b.x);
            const std::int32_t y0 = std::min(a.y, b.y);
            return {x0, y0, std::max(a.x + a.width, b.x + b.width) - x0,
                    std::max(a.y + a.height, b.y + b.height) - y0};
        }

    }

    ExploredBox exploredBox(std::span<const std::uint8_t> bits, std::int32_t width, std::int32_t height) {
        ExploredBox box;
        if (width <= 0 || height <= 0) {
            return box;
        }
        for (std::int32_t y = 0; y < height; ++y) {
            const std::int64_t rowStart = static_cast<std::int64_t>(y) * width;
            const std::int64_t rowEnd = rowStart + width;
            for (std::int64_t byte = rowStart >> 3; byte <= (rowEnd - 1) >> 3; ++byte) {
                if (byte >= static_cast<std::int64_t>(bits.size()) ||
                    bits[static_cast<std::size_t>(byte)] == 0) {
                    continue;
                }
                const std::int64_t base = byte * 8;
                const auto low = static_cast<unsigned>(std::max(rowStart, base) - base);
                const auto high = static_cast<unsigned>(std::min(rowEnd, base + 8) - base);
                const unsigned inRow = ((1U << high) - 1U) & ~((1U << low) - 1U);
                const unsigned value = bits[static_cast<std::size_t>(byte)] & inRow;
                if (value == 0) {
                    continue;
                }
                const auto first = static_cast<std::int32_t>(base + std::countr_zero(value) - rowStart);
                const auto last = static_cast<std::int32_t>(base + (std::bit_width(value) - 1) - rowStart);
                if (box.empty) {
                    box = {false, first, y, last, y};
                } else {
                    box.x0 = std::min(box.x0, first);
                    box.x1 = std::max(box.x1, last);
                    box.y1 = y;
                }
            }
        }
        return box;
    }

    MinimapFrame nextFrame(const std::optional<MinimapFrame>& current, const ExploredBox& box,
                           std::int32_t mapWidth, std::int32_t mapHeight,
                           const data::MinimapSettings& settings, bool wholeMap) {
        if (wholeMap) {
            return wholeMapFrame(mapWidth, mapHeight);
        }
        if (box.empty) {
            if (current) {
                return *current;
            }
            const std::int32_t width = std::min(settings.minimumSize, mapWidth);
            const std::int32_t height = std::min(settings.minimumSize, mapHeight);
            return {(mapWidth - width) / 2, (mapHeight - height) / 2, width, height};
        }
        if (current && contains(*current, box)) {
            return *current;
        }
        const MinimapFrame grown = frameAround(box, mapWidth, mapHeight, settings);
        return current ? join(*current, grown) : grown;
    }

    MinimapFit fitFrame(const MinimapFrame& frame, std::int32_t imageSize) {
        MinimapFit fit;
        fit.frame = frame;
        fit.imageSize = imageSize;
        const std::int32_t side = std::max({frame.width, frame.height, 1});
        fit.drawWidth = std::max(1, imageSize * frame.width / side);
        fit.drawHeight = std::max(1, imageSize * frame.height / side);
        fit.offsetX = (imageSize - fit.drawWidth) / 2;
        fit.offsetY = (imageSize - fit.drawHeight) / 2;
        return fit;
    }

    MinimapPoint pixelToTile(const MinimapFit& fit, MinimapPoint pixel) noexcept {
        const std::int64_t width = std::max(fit.drawWidth, 1);
        const std::int64_t height = std::max(fit.drawHeight, 1);
        return {(static_cast<std::int64_t>(fit.frame.x) << kMinimapFractionBits) +
                    (pixel.x - (static_cast<std::int64_t>(fit.offsetX) << kMinimapFractionBits)) *
                        fit.frame.width / width,
                (static_cast<std::int64_t>(fit.frame.y) << kMinimapFractionBits) +
                    (pixel.y - (static_cast<std::int64_t>(fit.offsetY) << kMinimapFractionBits)) *
                        fit.frame.height / height};
    }

    MinimapPoint tileToPixel(const MinimapFit& fit, MinimapPoint tile) noexcept {
        const std::int64_t width = std::max(fit.frame.width, 1);
        const std::int64_t height = std::max(fit.frame.height, 1);
        return {(static_cast<std::int64_t>(fit.offsetX) << kMinimapFractionBits) +
                    (tile.x - (static_cast<std::int64_t>(fit.frame.x) << kMinimapFractionBits)) *
                        fit.drawWidth / width,
                (static_cast<std::int64_t>(fit.offsetY) << kMinimapFractionBits) +
                    (tile.y - (static_cast<std::int64_t>(fit.frame.y) << kMinimapFractionBits)) *
                        fit.drawHeight / height};
    }

    MinimapPoint minimapAimTile(const MinimapFit& fit, MinimapPoint pixel, std::int32_t mapWidth,
                                std::int32_t mapHeight) noexcept {
        const auto clampPixel = [](std::int64_t value, std::int32_t offset, std::int32_t length) {
            return std::clamp<std::int64_t>(
                value, static_cast<std::int64_t>(offset) << kMinimapFractionBits,
                (static_cast<std::int64_t>(offset + length) << kMinimapFractionBits) - 1);
        };
        const MinimapPoint tile = pixelToTile(fit, {clampPixel(pixel.x, fit.offsetX, fit.drawWidth),
                                                    clampPixel(pixel.y, fit.offsetY, fit.drawHeight)});
        return {
            std::clamp<std::int64_t>(tile.x, 0, static_cast<std::int64_t>(mapWidth) << kMinimapFractionBits),
            std::clamp<std::int64_t>(tile.y, 0,
                                     static_cast<std::int64_t>(mapHeight) << kMinimapFractionBits)};
    }

    MinimapViewEdges minimapViewEdges(const MinimapFit& fit, MinimapPoint min, MinimapPoint max) noexcept {
        MinimapViewEdges edges;
        if (fit.imageSize <= 0) {
            return edges;
        }
        const MinimapPoint low = tileToPixel(fit, min);
        const MinimapPoint high = tileToPixel(fit, max);
        // The rectangle covers the pixels [low, high); its edges are the first and last of them.
        const auto firstPixel = [](std::int64_t value) {
            return static_cast<std::int32_t>(value >> kMinimapFractionBits);
        };
        const auto lastPixel = [](std::int64_t value, std::int32_t first) {
            return std::max(first, static_cast<std::int32_t>((value - 1) >> kMinimapFractionBits));
        };
        const std::int32_t left = firstPixel(low.x);
        const std::int32_t top = firstPixel(low.y);
        const std::int32_t right = lastPixel(high.x, left);
        const std::int32_t bottom = lastPixel(high.y, top);
        const std::int32_t areaX1 = fit.offsetX + fit.drawWidth - 1;
        const std::int32_t areaY1 = fit.offsetY + fit.drawHeight - 1;
        const std::int32_t runX0 = std::max(left, fit.offsetX);
        const std::int32_t runX1 = std::min(right, areaX1);
        const std::int32_t runY0 = std::max(top, fit.offsetY);
        const std::int32_t runY1 = std::min(bottom, areaY1);
        const auto inX = [&](std::int32_t x) { return x >= fit.offsetX && x <= areaX1; };
        const auto inY = [&](std::int32_t y) { return y >= fit.offsetY && y <= areaY1; };
        if (runY0 <= runY1) {
            if (inX(left)) {
                edges[0] = MinimapSegment{left, runY0, left, runY1};
            }
            if (inX(right)) {
                edges[2] = MinimapSegment{right, runY0, right, runY1};
            }
        }
        if (runX0 <= runX1) {
            if (inY(top)) {
                edges[1] = MinimapSegment{runX0, top, runX1, top};
            }
            if (inY(bottom)) {
                edges[3] = MinimapSegment{runX0, bottom, runX1, bottom};
            }
        }
        return edges;
    }
    std::vector<data::Rgb8> meanTileColors(std::span<const data::RxxSprite> tileset) {
        std::vector<data::Rgb8> colors(tileset.size());
        for (const data::RxxSprite& sprite : tileset) {
            const std::size_t pixels = static_cast<std::size_t>(sprite.width) * sprite.height;
            if (!sprite.present || sprite.index < 1 ||
                static_cast<std::size_t>(sprite.index) > colors.size() || pixels == 0 ||
                sprite.rgba.size() < pixels * 4) {
                continue;
            }
            std::uint64_t sum[3] = {0, 0, 0};
            for (std::size_t i = 0; i < pixels; ++i) {
                for (std::size_t c = 0; c < 3; ++c) {
                    sum[c] += sprite.rgba[i * 4 + c];
                }
            }
            colors[static_cast<std::size_t>(sprite.index - 1)] =
                data::Rgb8{static_cast<std::uint8_t>((sum[0] + pixels / 2) / pixels),
                           static_cast<std::uint8_t>((sum[1] + pixels / 2) / pixels),
                           static_cast<std::uint8_t>((sum[2] + pixels / 2) / pixels)};
        }
        return colors;
    }

    std::vector<data::Rgb8> kindColors(std::span<const data::TerrainBaseTile> baseTiles,
                                       std::span<const data::Rgb8> tileColors) {
        std::vector<data::Rgb8> colors(baseTiles.size());
        for (std::size_t kind = 0; kind < baseTiles.size(); ++kind) {
            if (baseTiles[kind].tileId < tileColors.size()) {
                colors[kind] = tileColors[baseTiles[kind].tileId];
            }
        }
        return colors;
    }

    data::Rgb8 lightColour(data::Rgb8 colour, float light) noexcept {
        const auto add = static_cast<std::int32_t>(std::lround(light * 64.0F));
        const auto lit = [add](std::uint8_t channel) {
            return static_cast<std::uint8_t>(clampTo(channel + add, 0, 255));
        };
        return {lit(colour.r), lit(colour.g), lit(colour.b)};
    }

    data::Rgb8 shadeVertexColour(data::Rgb8 colour, float light, std::uint8_t fogLevel) noexcept {
        const data::Rgb8 lit = lightColour(colour, light);
        if (fogLevel == 255) {
            return lit;
        }
        const auto toUnit = [](std::uint8_t channel) { return static_cast<float>(channel) / 255.0F; };
        const auto toByte = [](float channel) {
            return static_cast<std::uint8_t>(
                clampTo(static_cast<std::int32_t>(std::lround(channel * 255.0F)), 0, 255));
        };
        // The grey level is explored and not visible; the main view's visible share of it is 0.
        const render::ShadeColour shaded =
            render::fogShade({toUnit(lit.r), toUnit(lit.g), toUnit(lit.b)}, fogLevel > 0 ? 1.0F : 0.0F, 0.0F);
        return {toByte(shaded.r), toByte(shaded.g), toByte(shaded.b)};
    }

    std::vector<std::uint8_t> renderMinimap(const sim::TerrainView& terrain,
                                            std::span<const data::Rgb8> colors, const MinimapShading& shading,
                                            const MinimapFit& fit) {
        const std::int32_t size = fit.imageSize;
        std::vector<std::uint8_t> image(static_cast<std::size_t>(size) * size * 4, 0);
        for (std::size_t i = 3; i < image.size(); i += 4) {
            image[i] = 255;
        }
        if (terrain.width <= 0 || terrain.height <= 0 || terrain.kinds.empty()) {
            return image;
        }
        const auto heightAt = [&](std::int32_t x, std::int32_t y) {
            return static_cast<float>(terrain.heights[terrain.vertexIndex(x, y)]);
        };
        // Light, then fog, per vertex; the bilinear mix below blends the shaded colours.
        const auto vertexColor = [&](std::int32_t x, std::int32_t y) {
            x = clampTo(x, 0, terrain.width);
            y = clampTo(y, 0, terrain.height);
            const std::size_t index = terrain.vertexIndex(x, y);
            const std::uint8_t kind = terrain.kinds[index];
            const bool edge = x == 0 || y == 0 || x == terrain.width || y == terrain.height;
            const bool water = kind < shading.kindWater.size() && shading.kindWater[kind] != 0;
            const float light = edge ? render::kEdgeLight
                                     : render::vertexLight(heightAt(x, y), heightAt(x, y + 1),
                                                           heightAt(x - 1, y), false, water);
            const data::Rgb8 colour = kind < colors.size() ? colors[kind] : data::Rgb8{};
            return shadeVertexColour(colour, light,
                                     index < shading.fogLevels.size() ? shading.fogLevels[index] : 255);
        };
        const std::int64_t maxX = static_cast<std::int64_t>(terrain.width) << kMinimapFractionBits;
        const std::int64_t maxY = static_cast<std::int64_t>(terrain.height) << kMinimapFractionBits;
        for (std::int32_t py = fit.offsetY; py < fit.offsetY + fit.drawHeight; ++py) {
            for (std::int32_t px = fit.offsetX; px < fit.offsetX + fit.drawWidth; ++px) {
                const MinimapPoint tile = pixelToTile(fit, {minimapPixelCentre(px), minimapPixelCentre(py)});
                const std::int64_t tx = std::clamp<std::int64_t>(tile.x, 0, maxX);
                const std::int64_t ty = std::clamp<std::int64_t>(tile.y, 0, maxY);
                const auto x0 = static_cast<std::int32_t>(tx >> kMinimapFractionBits);
                const auto y0 = static_cast<std::int32_t>(ty >> kMinimapFractionBits);
                const auto fx = static_cast<std::int32_t>((tx >> 8) & 255);
                const auto fy = static_cast<std::int32_t>((ty >> 8) & 255);
                const data::Rgb8 c00 = vertexColor(x0, y0);
                const data::Rgb8 c10 = vertexColor(x0 + 1, y0);
                const data::Rgb8 c01 = vertexColor(x0, y0 + 1);
                const data::Rgb8 c11 = vertexColor(x0 + 1, y0 + 1);
                const auto mix = [&](std::uint8_t a, std::uint8_t b, std::uint8_t c, std::uint8_t d) {
                    const std::int32_t sum =
                        a * (256 - fx) * (256 - fy) + b * fx * (256 - fy) + c * (256 - fx) * fy + d * fx * fy;
                    return static_cast<std::uint8_t>((sum + 32768) >> 16);
                };
                std::uint8_t* out = &image[(static_cast<std::size_t>(py) * size + px) * 4];
                out[0] = mix(c00.r, c10.r, c01.r, c11.r);
                out[1] = mix(c00.g, c10.g, c01.g, c11.g);
                out[2] = mix(c00.b, c10.b, c01.b, c11.b);
            }
        }
        return image;
    }

    Minimap::Minimap(data::MinimapSettings settings, std::vector<data::Rgb8> colors,
                     std::vector<std::uint8_t> kindWater)
        : m_settings(settings), m_kindColors(std::move(colors)), m_kindWater(std::move(kindWater)) {
    }

    bool Minimap::needsRebuild(const MinimapRebuildKey& key) const noexcept {
        return !m_key || *m_key != key;
    }

    void Minimap::rebuild(const sim::World& world, const sim::TerrainView& seen,
                          const MinimapRebuildKey& key) {
        if (!m_key || m_key->hand != key.hand || m_key->wholeMap != key.wholeMap) {
            m_frame.reset(); // another hand explored other tiles; a frame of the old one could be too large
        }
        const bool whole = key.wholeMap || key.hand >= sim::kMaxPlayers;
        const ExploredBox box =
            whole ? ExploredBox{} : exploredBox(world.fog().exploredBits(key.hand), seen.width, seen.height);
        m_frame = nextFrame(m_frame, box, seen.width, seen.height, m_settings, whole);
        m_fit = fitFrame(*m_frame, key.imageSize);
        // The target levels, not the main view's animated ones; a whole-map image has no fog.
        FogBuffers fog;
        if (!whole) {
            buildFogVertices(world.fog(), key.hand, seen.width, seen.height, fog);
        }
        std::vector<std::uint8_t> fogLevels(fog.vertices.size() / 2);
        for (std::size_t i = 0; i < fogLevels.size(); ++i) {
            fogLevels[i] = fog.vertices[i * 2];
        }
        m_image = renderMinimap(seen, m_kindColors, {m_kindWater, fogLevels}, m_fit);
        m_key = key;
    }

}
