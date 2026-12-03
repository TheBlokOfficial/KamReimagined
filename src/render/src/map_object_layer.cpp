#include <kr/render/map_object_layer.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <utility>

namespace kr::render {

    namespace {

        constexpr std::int32_t kTile = kSpritePixelsPerTile;
        // Lift of one height step: kLiftTexelsPerHeight texels of kTileTexels per tile, in sprite pixels.
        constexpr std::int32_t kLiftNum = kLiftTexelsPerHeightNum * kSpritePixelsPerTile;
        constexpr std::int32_t kLiftDen = kLiftTexelsPerHeightDen * kTileTexels;

        // KaM Remake's grape ids (RenderMapElement): two sprites side by side instead of four.
        constexpr std::uint8_t kFirstGrape = 54;
        constexpr std::uint8_t kLastGrape = 57;

        // Sub-sprite of a WineOrCorn tile: anchor inside the tile in sprite pixels and animation offset.
        struct SubSprite {
            std::int32_t x;
            std::int32_t y;
            std::uint32_t frameOffset;
        };
        // KaM Remake anchors at (X - 0.75, Y - 0.6) and so on from the 1-based tile, i.e. inside the tile.
        constexpr std::array<SubSprite, 2> kGrapeSprites{{{10, 16, 0}, {30, 16, 1}}};
        constexpr std::array<SubSprite, 4> kCornSprites{{{10, 10, 0}, {30, 10, 1}, {10, 30, 1}, {30, 30, 0}}};
        constexpr std::array<SubSprite, 1> kSingleSprite{{{0, 0, 0}}};

        struct ObjectContext {
            const sim::TerrainView& view;
            std::span<const SpriteGeometry> sprites;
            std::vector<SpriteInstance>& out;
            std::span<const data::MapObjectRules> rules;
        };

        FogFoot fogFootOf(const ObjectContext& context, std::uint8_t id) {
            return id < context.rules.size() && context.rules[id].tree ? FogFoot::Tree : FogFoot::Ground;
        }

        const SpriteGeometry* geometryOf(std::span<const SpriteGeometry> sprites, std::int16_t step) {
            if (step < 0 || static_cast<std::size_t>(step) >= sprites.size() ||
                !sprites[static_cast<std::size_t>(step)].present()) {
                return nullptr;
            }
            return &sprites[static_cast<std::size_t>(step)];
        }

        // RenderMapElement1 / AddSpriteBy: the height is taken once at the foot of the first frame, so a
        // sprite does not bob while frames of different sizes play.
        void addSprite(const ObjectContext& context, const data::MapElement& element, std::int32_t anchorX,
                       std::int32_t anchorY, std::uint32_t frame, std::int32_t tileX, std::int32_t tileY,
                       FogFoot fogFoot) {
            const std::int16_t step = element.steps[frame];
            const SpriteGeometry* current = geometryOf(context.sprites, step);
            const SpriteGeometry* first = geometryOf(context.sprites, element.steps[0]);
            if (current == nullptr || first == nullptr) {
                return;
            }
            const std::int32_t footHalfX = 2 * (anchorX + first->pivotX) + first->width;
            const std::int32_t footY = anchorY + first->pivotY + first->height;
            const std::int32_t lift = spriteLiftAt(context.view, footHalfX, footY);
            // The object's foot is its tile's top-left vertex, corn sub-sprites included.
            context.out.push_back({anchorX + current->pivotX, anchorY - lift + current->pivotY,
                                   static_cast<std::uint32_t>(step), footY * kSortKeyScale, kRevealFull,
                                   fogFootCode(fogFoot, tileY), fogFootSpan(tileX, tileX),
                                   static_cast<std::uint32_t>(lift)});
        }

        void addObject(const ObjectContext& context, std::uint8_t id, const data::MapElement& element,
                       std::int32_t tileX, std::int32_t tileY, std::uint32_t tick) {
            const std::span<const SubSprite> layout =
                !element.wineOrCorn                     ? std::span<const SubSprite>(kSingleSprite)
                : id >= kFirstGrape && id <= kLastGrape ? std::span<const SubSprite>(kGrapeSprites)
                                                        : std::span<const SubSprite>(kCornSprites);
            const std::uint32_t count = element.frameCount;
            for (const SubSprite& sub : layout) {
                const std::uint32_t frame = (tick % count + sub.frameOffset) % count;
                addSprite(context, element, tileX * kTile + sub.x, tileY * kTile + sub.y, frame, tileX, tileY,
                          fogFootOf(context, id));
            }
        }

        std::int32_t floorToInt(float value) noexcept {
            return static_cast<std::int32_t>(std::floor(value));
        }

        std::int32_t ceilToInt(float value) noexcept {
            return static_cast<std::int32_t>(std::ceil(value));
        }

    }

    std::int32_t spriteLiftAt(const sim::TerrainView& view, std::int32_t halfX, std::int32_t y) {
        if (view.width <= 0 || view.height <= 0) {
            return 0;
        }
        const std::int32_t px = std::clamp(halfX, 0, view.width * kTile * 2);
        const std::int32_t py = std::clamp(y, 0, view.height * kTile);
        const std::int32_t tileX = std::min(px / (kTile * 2), view.width - 1);
        const std::int32_t tileY = std::min(py / kTile, view.height - 1);
        const std::int32_t fx = px - tileX * kTile * 2; // 0..80
        const std::int32_t fy = py - tileY * kTile;     // 0..40
        const auto heightAt = [&view](std::int32_t vertexX, std::int32_t vertexY) {
            return std::int64_t{view.heights[view.vertexIndex(vertexX, vertexY)]};
        };
        const std::int64_t mixed = heightAt(tileX, tileY) * (2 * kTile - fx) * (kTile - fy) +
                                   heightAt(tileX + 1, tileY) * fx * (kTile - fy) +
                                   heightAt(tileX, tileY + 1) * (2 * kTile - fx) * fy +
                                   heightAt(tileX + 1, tileY + 1) * fx * fy;
        // mixed / (2 * kTile * kTile) is the height; scaled to sprite pixels and rounded half up.
        const std::int64_t den = std::int64_t{2} * kTile * kTile * kLiftDen;
        return static_cast<std::int32_t>((2 * mixed * kLiftNum + den) / (2 * den));
    }

    std::int32_t mapObjectSpriteExtent(const MapElementTable& elements,
                                       std::span<const SpriteGeometry> sprites) {
        std::int32_t extent = 0;
        for (const data::MapElement& element : elements) {
            for (std::size_t frame = 0; frame < element.frameCount; ++frame) {
                if (const SpriteGeometry* sprite = geometryOf(sprites, element.steps[frame])) {
                    extent = std::max({extent, std::int32_t{sprite->height}, -std::int32_t{sprite->pivotY}});
                }
            }
        }
        return extent;
    }

    TileRect mapObjectClip(const TerrainCamera& camera, Viewport viewport, std::int32_t mapWidth,
                           std::int32_t mapHeight, std::int32_t spriteExtent) {
        if (!(camera.pixelsPerTile > 0.0F) || viewport.width <= 0 || viewport.height <= 0) {
            return {};
        }
        const ScreenPoint origin = terrainOrigin(camera, viewport);
        const float left = -origin.x / camera.pixelsPerTile;
        const float top = -origin.y / camera.pixelsPerTile;
        const float right = left + static_cast<float>(viewport.width) / camera.pixelsPerTile;
        const float bottom = top + static_cast<float>(viewport.height) / camera.pixelsPerTile;
        // A tile below the view shows when its lift plus its sprite reach up into it.
        const std::int32_t maxLift =
            (std::int32_t{sim::Terrain::kMaxHeight} * kLiftNum + kLiftDen / 2) / kLiftDen;
        const std::int32_t rowsBelow = (maxLift + std::max(spriteExtent, 0) + kTile - 1) / kTile;
        return {std::clamp(floorToInt(left), 0, mapWidth), std::clamp(floorToInt(top) - 1, 0, mapHeight),
                std::clamp(ceilToInt(right), 0, mapWidth),
                std::clamp(ceilToInt(bottom) + rowsBelow, 0, mapHeight)};
    }

    void collectMapObjects(const sim::TerrainView& view, const MapElementTable& elements,
                           std::span<const SpriteGeometry> sprites, const TileRect& clip, std::uint32_t tick,
                           std::vector<SpriteInstance>& out,
                           std::span<const data::MapObjectRules> objectRules) {
        const ObjectContext context{view, sprites, out, objectRules};
        const std::int32_t x1 = std::min(clip.x1, view.width);
        const std::int32_t y1 = std::min(clip.y1, view.height);
        for (std::int32_t y = std::max(clip.y0, 0); y < y1; ++y) {
            for (std::int32_t x = std::max(clip.x0, 0); x < x1; ++x) {
                const std::uint8_t id = view.objects[view.tileIndex(x, y)];
                const data::MapElement& element = elements[id];
                if (id == sim::Terrain::kNoObject || id == data::kMapElementBlock ||
                    element.frameCount == 0) {
                    continue;
                }
                addObject(context, id, element, x, y, tick);
            }
        }
    }

    std::int32_t fallFrame(std::uint32_t startTick, std::uint32_t tick, std::uint32_t frameCount) noexcept {
        const std::uint32_t age = tick - startTick;
        if (tick < startTick || frameCount == 0 || age >= frameCount - 1) {
            return -1;
        }
        return static_cast<std::int32_t>(age);
    }

    void collectFallingTrees(const sim::TerrainView& view, const MapElementTable& elements,
                             std::span<const SpriteGeometry> sprites, std::uint32_t tick,
                             std::vector<FallingTree>& trees, std::vector<SpriteInstance>& out,
                             std::span<const data::MapObjectRules> objectRules) {
        const ObjectContext context{view, sprites, out, objectRules};
        std::erase_if(trees, [&](const FallingTree& tree) {
            const data::MapElement& element = elements[tree.element];
            const std::int32_t frame = fallFrame(tree.startTick, tick, element.frameCount);
            if (frame >= 0) {
                addSprite(context, element, tree.tileX * kTile, tree.tileY * kTile,
                          static_cast<std::uint32_t>(frame), tree.tileX, tree.tileY,
                          fogFootOf(context, tree.element));
            }
            return frame < 0;
        });
    }

}
