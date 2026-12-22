#include "minimap.hpp"

#include <kr/data/house_footprint.hpp>
#include <kr/game/fog_texture.hpp>
#include <kr/game/panel_layout.hpp>
#include <kr/render/terrain_atlas.hpp>
#include <kr/render/terrain_shading.hpp>
#include <kr/sim/unit_kind.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace kr::game {

    namespace {

        std::int32_t clampTo(std::int32_t value, std::int32_t low, std::int32_t high) noexcept {
            return std::max(low, std::min(value, high));
        }

    }

    std::int64_t toMinimapFixed(float value) noexcept {
        return static_cast<std::int64_t>(std::llround(value * static_cast<float>(1 << kMinimapFractionBits)));
    }

    MinimapFit fitFrame(const MinimapFrame& frame, std::int32_t imageSize, std::int32_t mapWidth,
                        std::int32_t mapHeight) {
        MinimapFit fit;
        fit.frame = frame;
        fit.imageSize = imageSize;
        const std::int32_t side = std::max({mapWidth, mapHeight, 1});
        // Rounded to nearest, as KaM Remake's Round, so the bands match it to the pixel.
        fit.drawWidth = std::max(1, (imageSize * mapWidth + side / 2) / side);
        fit.drawHeight = std::max(1, (imageSize * mapHeight + side / 2) / side);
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

    MinimapPoint minimapControlTile(const MinimapFit& fit, float x, float y, std::int32_t mapWidth,
                                    std::int32_t mapHeight) noexcept {
        const float toImage = static_cast<float>(fit.imageSize) / static_cast<float>(kMinimapSize);
        return minimapAimTile(fit, {toMinimapFixed(x * toImage), toMinimapFixed(y * toImage)}, mapWidth,
                              mapHeight);
    }

    void aimCamera(Camera& camera, const MinimapFit& fit, platform::PointerPosition aim, const CameraMap& map,
                   render::Viewport view) noexcept {
        const MinimapPoint tile = minimapControlTile(fit, aim.x, aim.y, map.width, map.height);
        constexpr float kOne = static_cast<float>(1 << kMinimapFractionBits);
        const Camera before = camera;
        camera.centreX = static_cast<float>(tile.x) / kOne;
        camera.centreY = static_cast<float>(tile.y) / kOne;
        clampCamera(camera, before, map, view);
    }

    MinimapViewEdges minimapCameraEdges(const MinimapFit& fit, const Camera& camera,
                                        render::Viewport view) noexcept {
        const VisibleTiles tiles = visibleTiles(camera, view);
        return minimapViewEdges(fit, {toMinimapFixed(tiles.x0), toMinimapFixed(tiles.y0)},
                                {toMinimapFixed(tiles.x1), toMinimapFixed(tiles.y1)});
    }

    MinimapViewEdges minimapViewEdges(const MinimapFit& fit, MinimapPoint min, MinimapPoint max) noexcept {
        MinimapViewEdges edges;
        if (fit.imageSize <= 0 || fit.drawWidth <= 0 || fit.drawHeight <= 0) {
            return edges;
        }
        // Clamping the corners into the drawn area, rather than dropping the edges that leave it, keeps the
        // rectangle closed: a view at the top bound shows the pad above row 0, which KaM Remake counts as
        // map and draws on the top border; a view wider than the map is drawn along the area's sides; and
        // the camera's float edges, a few 1/65536 past a border at the zoom floor, cannot make an edge
        // flicker in and out.
        const auto clampAxis = [](std::int64_t value, std::int32_t offset, std::int32_t length) {
            return std::clamp(value, static_cast<std::int64_t>(offset) << kMinimapFractionBits,
                              static_cast<std::int64_t>(offset + length) << kMinimapFractionBits);
        };
        const MinimapPoint rawLow = tileToPixel(fit, min);
        const MinimapPoint rawHigh = tileToPixel(fit, max);
        const MinimapPoint low{clampAxis(rawLow.x, fit.offsetX, fit.drawWidth),
                               clampAxis(rawLow.y, fit.offsetY, fit.drawHeight)};
        const MinimapPoint high{clampAxis(rawHigh.x, fit.offsetX, fit.drawWidth),
                                clampAxis(rawHigh.y, fit.offsetY, fit.drawHeight)};
        if (low.x >= high.x || low.y >= high.y) {
            return edges; // the view does not overlap the drawn area
        }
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
        edges[0] = MinimapSegment{left, top, left, bottom};
        edges[1] = MinimapSegment{left, top, right, top};
        edges[2] = MinimapSegment{right, top, right, bottom};
        edges[3] = MinimapSegment{left, bottom, right, bottom};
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

    std::uint8_t tileFogLevel(std::uint8_t a, std::uint8_t b, std::uint8_t c, std::uint8_t d) noexcept {
        return std::max(std::max(a, b), std::max(c, d));
    }

    std::vector<std::uint8_t> maskCoverage(std::span<const data::RxxSprite> tileset,
                                           std::span<const std::uint16_t> maskTiles) {
        std::vector<std::uint8_t> coverage(maskTiles.size(), 0);
        for (std::size_t image = 0; image < maskTiles.size(); ++image) {
            const std::uint16_t tile = maskTiles[image];
            for (const data::RxxSprite& sprite : tileset) {
                const std::size_t pixels = static_cast<std::size_t>(sprite.width) * sprite.height;
                if (!sprite.present || sprite.index != tile + 1 || pixels == 0 ||
                    sprite.rgba.size() < pixels * 4) {
                    continue;
                }
                // The terrain shader reads a Gradient mask's alpha and the others' red.
                const std::size_t channel = image >= render::kFirstGradientMaskImage ? 3 : 0;
                std::uint64_t sum = 0;
                for (std::size_t i = 0; i < pixels; ++i) {
                    sum += sprite.rgba[i * 4 + channel];
                }
                coverage[image] = static_cast<std::uint8_t>((sum + pixels / 2) / pixels);
                break;
            }
        }
        return coverage;
    }

    data::Rgb8 tileLookColour(const data::TileLook& look, const MinimapColours& colours) noexcept {
        data::Rgb8 result =
            look.baseTile < colours.tiles.size() ? colours.tiles[look.baseTile] : data::Rgb8{};
        for (const data::TileLayerLook& layer : look.layers) {
            if (layer.kind == 0 || layer.kind >= colours.kinds.size() ||
                layer.maskImage >= colours.maskCoverage.size()) {
                continue;
            }
            const std::int32_t alpha = colours.maskCoverage[layer.maskImage];
            const data::Rgb8 over = colours.kinds[layer.kind];
            const auto mix = [alpha](std::uint8_t under, std::uint8_t top) {
                return static_cast<std::uint8_t>((under * (255 - alpha) + top * alpha + 127) / 255);
            };
            result = {mix(result.r, over.r), mix(result.g, over.g), mix(result.b, over.b)};
        }
        return result;
    }

    namespace {
        void fillTile(std::vector<std::uint8_t>& image, const MinimapFit& fit, std::int32_t x, std::int32_t y,
                      data::Rgb8 colour);
    }

    std::vector<std::uint8_t> renderMinimap(const sim::TerrainView& terrain,
                                            std::span<const data::TileLook> looks,
                                            const MinimapColours& colours, const MinimapShading& shading,
                                            const MinimapFit& fit) {
        const std::int32_t size = fit.imageSize;
        std::vector<std::uint8_t> image(static_cast<std::size_t>(size) * size * 4, 0);
        for (std::size_t i = 3; i < image.size(); i += 4) {
            image[i] = 255;
        }
        if (terrain.width <= 0 || terrain.height <= 0 || terrain.kinds.empty() || fit.drawWidth <= 0 ||
            fit.drawHeight <= 0) {
            return image;
        }
        const auto heightAt = [&](std::int32_t x, std::int32_t y) {
            return static_cast<float>(terrain.heights[terrain.vertexIndex(x, y)]);
        };
        const auto vertexLightAt = [&](std::int32_t x, std::int32_t y) {
            const std::size_t index = terrain.vertexIndex(x, y);
            const std::uint8_t kind = terrain.kinds[index];
            const bool edge = x == 0 || y == 0 || x == terrain.width || y == terrain.height;
            const bool water = kind < shading.kindWater.size() && shading.kindWater[kind] != 0;
            return edge ? render::kEdgeLight
                        : render::vertexLight(heightAt(x, y), heightAt(x, y + 1), heightAt(x - 1, y), false,
                                              water);
        };
        const auto fogAt = [&](std::int32_t x, std::int32_t y) {
            const std::size_t index = terrain.vertexIndex(x, y);
            return index < shading.fogLevels.size() ? shading.fogLevels[index] : std::uint8_t{255};
        };
        // Only the tiles under the drawn area; a pixel centre inside it lies in the tile that covers it.
        const auto tileAt = [&](std::int32_t px, std::int32_t py) {
            const MinimapPoint tile = pixelToTile(fit, {minimapPixelCentre(px), minimapPixelCentre(py)});
            return std::pair{static_cast<std::int32_t>(tile.x >> kMinimapFractionBits),
                             static_cast<std::int32_t>(tile.y >> kMinimapFractionBits)};
        };
        const auto first = tileAt(fit.offsetX, fit.offsetY);
        const auto last = tileAt(fit.offsetX + fit.drawWidth - 1, fit.offsetY + fit.drawHeight - 1);
        const std::int32_t x0 = clampTo(first.first, 0, terrain.width - 1);
        const std::int32_t y0 = clampTo(first.second, 0, terrain.height - 1);
        const std::int32_t x1 = clampTo(last.first, 0, terrain.width - 1);
        const std::int32_t y1 = clampTo(last.second, 0, terrain.height - 1);
        for (std::int32_t y = y0; y <= y1; ++y) {
            for (std::int32_t x = x0; x <= x1; ++x) {
                const std::size_t tile = static_cast<std::size_t>(y) * terrain.width + x;
                // Without a look (a renderer that holds none) the tile shows its north-west vertex's kind.
                const std::uint8_t kind = terrain.kinds[terrain.vertexIndex(x, y)];
                const data::Rgb8 base = tile < looks.size()           ? tileLookColour(looks[tile], colours)
                                        : kind < colours.kinds.size() ? colours.kinds[kind]
                                                                      : data::Rgb8{};
                // The mean of the four corners, as the main view blends them across the tile.
                const float light = (vertexLightAt(x, y) + vertexLightAt(x + 1, y) + vertexLightAt(x, y + 1) +
                                     vertexLightAt(x + 1, y + 1)) *
                                    0.25F;
                const std::uint8_t fog =
                    tileFogLevel(fogAt(x, y), fogAt(x + 1, y), fogAt(x, y + 1), fogAt(x + 1, y + 1));
                fillTile(image, fit, x, y, shadeVertexColour(base, light, fog));
            }
        }
        return image;
    }
    namespace {

        // Calls `paint` with the index of every pixel of tile (x, y):
        // [floor(start), max(first + 1, ceil(end))), clipped to the drawn area.
        template <typename Paint>
        void forEachTilePixel(const MinimapFit& fit, std::int32_t x, std::int32_t y, Paint paint) {
            const MinimapPoint low = tileToPixel(fit, {static_cast<std::int64_t>(x) << kMinimapFractionBits,
                                                       static_cast<std::int64_t>(y) << kMinimapFractionBits});
            const MinimapPoint high =
                tileToPixel(fit, {static_cast<std::int64_t>(x + 1) << kMinimapFractionBits,
                                  static_cast<std::int64_t>(y + 1) << kMinimapFractionBits});
            const auto first = [](std::int64_t value) {
                return static_cast<std::int32_t>(value >> kMinimapFractionBits);
            };
            const auto end = [&](std::int64_t value, std::int32_t begin) {
                const std::int64_t ceiled = (value + (1 << kMinimapFractionBits) - 1) >> kMinimapFractionBits;
                return static_cast<std::int32_t>(std::max<std::int64_t>(begin + 1, ceiled));
            };
            const std::int32_t px0 = first(low.x);
            const std::int32_t py0 = first(low.y);
            const std::int32_t xFrom = std::max(px0, fit.offsetX);
            const std::int32_t xTo = std::min(end(high.x, px0), fit.offsetX + fit.drawWidth);
            const std::int32_t yFrom = std::max(py0, fit.offsetY);
            const std::int32_t yTo = std::min(end(high.y, py0), fit.offsetY + fit.drawHeight);
            for (std::int32_t py = yFrom; py < yTo; ++py) {
                for (std::int32_t px = xFrom; px < xTo; ++px) {
                    paint(static_cast<std::size_t>(py) * fit.imageSize + px);
                }
            }
        }

        void fillTile(std::vector<std::uint8_t>& image, const MinimapFit& fit, std::int32_t x, std::int32_t y,
                      data::Rgb8 colour) {
            forEachTilePixel(fit, x, y, [&](std::size_t pixel) {
                std::uint8_t* out = &image[pixel * 4];
                out[0] = colour.r;
                out[1] = colour.g;
                out[2] = colour.b;
            });
        }

        data::Rgb8 ownerColour(const MinimapObjects& objects, std::uint8_t owner) noexcept {
            return owner < objects.playerColors.size() ? objects.playerColors[owner] : data::Rgb8{};
        }

        // The animal's colour by its unit key; none for a type the file does not list.
        const data::Rgb8* animalColour(const MinimapObjects& objects, const sim::Unit& unit) {
            const auto& types = objects.world.unitDefinitions().types.types;
            const auto index = static_cast<std::size_t>(unit.type);
            if (index >= types.size()) {
                return nullptr;
            }
            for (const data::MinimapAnimalColor& animal : objects.settings.animalColors) {
                if (animal.key == types[index].key) {
                    return &animal.color;
                }
            }
            return nullptr;
        }

    }

    void paintAnimals(std::vector<std::uint8_t>& image, const MinimapObjects& objects) {
        objects.world.units().forEachAlive([&](sim::EntityId<sim::Unit>, const sim::Unit& unit) {
            const sim::TilePos tile = unit.logicalTile();
            if (!sim::isAnimal(unit) ||
                !(objects.unfiltered || objects.world.fog().isVisible(objects.hand, tile))) {
                return;
            }
            if (const data::Rgb8* colour = animalColour(objects, unit)) {
                fillTile(image, objects.fit, tile.x, tile.y, *colour);
            }
        });
    }

    void paintRoads(std::vector<std::uint8_t>& image, const MinimapObjects& objects) {
        const sim::TerrainView& seen = objects.seen;
        for (std::int32_t y = 0; y < seen.height; ++y) {
            for (std::int32_t x = 0; x < seen.width; ++x) {
                const bool road =
                    seen.overlays[seen.tileIndex(x, y)] == static_cast<std::uint8_t>(sim::TileOverlay::Road);
                // The seen view shows the live overlay on an unexplored tile, so the check is explicit.
                if (road && (objects.unfiltered || objects.world.fog().isExplored(objects.hand, {x, y}))) {
                    const std::uint8_t owner = seen.roadOwners[seen.tileIndex(x, y)];
                    fillTile(image, objects.fit, x, y,
                             owner == sim::kRoadOwnerNone ? objects.settings.roadColor
                                                          : ownerColour(objects, owner));
                }
            }
        }
    }

    void paintUnits(std::vector<std::uint8_t>& image, const MinimapObjects& objects) {
        objects.world.units().forEachAlive([&](sim::EntityId<sim::Unit>, const sim::Unit& unit) {
            // Animals are a layer of their own.
            if (sim::isAnimal(unit) || unit.insideHouse) {
                return;
            }
            const sim::TilePos tile = unit.logicalTile();
            const bool shown = objects.unfiltered ||
                               objects.world.alliance(objects.hand, unit.owner) == sim::Alliance::Ally ||
                               objects.world.fog().isVisible(objects.hand, tile);
            if (shown) {
                fillTile(image, objects.fit, tile.x, tile.y, ownerColour(objects, unit.owner));
            }
        });
    }

    void paintHouses(std::vector<std::uint8_t>& image, const MinimapObjects& objects) {
        const sim::FogState& fog = objects.world.fog();
        const auto& types = objects.world.houseTypes().types;
        // The main view's lit test is a vertex of the view extent; the footprint tiles stand in for it here.
        const auto litFootprint = [&](const data::HouseTypeDefinition& type, std::int32_t x, std::int32_t y) {
            bool lit = false;
            data::forEachFootprintTile(type, x, y, [&](data::FootprintTile tile, data::HousePlanTile) {
                lit = lit || fog.isVisible(objects.hand, {tile.x, tile.y});
            });
            return lit;
        };
        const auto paint = [&](const data::HouseTypeDefinition& type, std::int32_t x, std::int32_t y,
                               std::uint8_t owner) {
            const data::Rgb8 colour = ownerColour(objects, owner);
            data::forEachFootprintTile(type, x, y, [&](data::FootprintTile tile, data::HousePlanTile) {
                fillTile(image, objects.fit, tile.x, tile.y, colour);
            });
        };
        // Live where the hand receives the owner's reveals or sees the house; else as last seen.
        objects.world.houses().forEachAlive([&](sim::EntityId<sim::House>, const sim::House& house) {
            if (house.type < types.size() &&
                (objects.unfiltered || fog.receivesFrom(objects.hand, house.owner) ||
                 litFootprint(types[house.type], house.x, house.y))) {
                paint(types[house.type], house.x, house.y, house.owner);
            }
        });
        if (objects.unfiltered) {
            return;
        }
        for (const sim::SeenHouse& look : fog.seenHouses(objects.hand)) {
            if (look.type < types.size() && !litFootprint(types[look.type], look.x, look.y)) {
                paint(types[look.type], look.x, look.y, look.owner);
            }
        }
    }

    void paintObjects(std::vector<std::uint8_t>& image, const MinimapObjects& objects, std::uint8_t layers) {
        if ((layers & kMinimapAnimals) != 0) {
            paintAnimals(image, objects);
        }
        if ((layers & kMinimapRoads) != 0) {
            paintRoads(image, objects);
        }
        if ((layers & kMinimapUnits) != 0) {
            paintUnits(image, objects);
        }
        if ((layers & kMinimapHouses) != 0) {
            paintHouses(image, objects);
        }
    }

    void clearBands(std::vector<std::uint8_t>& image, const MinimapFit& fit) {
        for (std::int32_t py = 0; py < fit.imageSize; ++py) {
            const bool rowDrawn = py >= fit.offsetY && py < fit.offsetY + fit.drawHeight;
            for (std::int32_t px = 0; px < fit.imageSize; ++px) {
                if (!rowDrawn || px < fit.offsetX || px >= fit.offsetX + fit.drawWidth) {
                    // Premultiplied, so every channel goes to zero with the alpha.
                    std::fill_n(&image[(static_cast<std::size_t>(py) * fit.imageSize + px) * 4], 4, 0);
                }
            }
        }
    }

    void paintTint(std::vector<std::uint8_t>& image, const MinimapFit& fit, std::int32_t mapWidth,
                   std::int32_t mapHeight, const MinimapTint& tint) {
        // Collected first, then blended: tiles may share pixels, which would add their alpha up.
        std::vector<render::Rgba8> colours(static_cast<std::size_t>(fit.imageSize) * fit.imageSize);
        for (std::int32_t y = 0; y < mapHeight; ++y) {
            for (std::int32_t x = 0; x < mapWidth; ++x) {
                const render::Rgba8 colour = tint({x, y});
                if (colour.a != 0) {
                    forEachTilePixel(fit, x, y, [&](std::size_t pixel) { colours[pixel] = colour; });
                }
            }
        }
        for (std::size_t pixel = 0; pixel < colours.size(); ++pixel) {
            const render::Rgba8 colour = colours[pixel];
            if (colour.a == 0) {
                continue;
            }
            const auto mix = [alpha = int{colour.a}](std::uint8_t under, std::uint8_t top) {
                return static_cast<std::uint8_t>((under * (255 - alpha) + top * alpha + 127) / 255);
            };
            std::uint8_t* out = &image[pixel * 4];
            out[0] = mix(out[0], colour.r);
            out[1] = mix(out[1], colour.g);
            out[2] = mix(out[2], colour.b);
        }
    }

    Minimap::Minimap(data::MinimapSettings settings, MinimapColours colours,
                     std::vector<std::uint8_t> kindWater)
        : m_settings(std::move(settings)), m_colours(std::move(colours)), m_kindWater(std::move(kindWater)) {
    }

    bool Minimap::needsRebuild(const MinimapRebuildKey& key) const noexcept {
        return !m_key || *m_key != key;
    }

    void Minimap::rebuild(const sim::World& world, const sim::TerrainView& seen,
                          std::span<const data::TileLook> looks, const MinimapRebuildKey& key,
                          std::span<const data::Rgb8> playerColors, const MinimapTint& tint) {
        // A spectator sees everything; a player's image keeps the fog and object filters.
        const bool unfiltered = key.hand >= sim::kMaxPlayers;
        m_fit = fitFrame({0, 0, seen.width, seen.height}, key.imageSize, seen.width, seen.height);
        // The target levels, not the main view's animated ones; an unfiltered image has no fog.
        FogBuffers fog;
        if (!unfiltered) {
            buildFogVertices(world.fog(), key.hand, seen.width, seen.height, fog);
        }
        std::vector<std::uint8_t> fogLevels(fog.vertices.size() / 2);
        for (std::size_t i = 0; i < fogLevels.size(); ++i) {
            fogLevels[i] = fog.vertices[i * 2];
        }
        m_image = renderMinimap(seen, looks, m_colours, {m_kindWater, fogLevels}, m_fit);
        clearBands(m_image, m_fit);
        paintObjects(m_image, {world, seen, m_settings, m_fit, key.hand, unfiltered, playerColors}, m_layers);
        if (tint) {
            paintTint(m_image, m_fit, seen.width, seen.height, tint);
        }
        m_key = key;
    }

}
