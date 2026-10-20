#include <kr/render/terrain_atlas.hpp>

#include <algorithm>
#include <cassert>
#include <map>
#include <optional>
#include <set>

namespace kr::render {

    namespace {

        // Every kind number the 5-bit layer field can hold; unknown kinds fall back in TerrainStyle.
        constexpr std::uint8_t kPackedKindCount = kLookKindMask + 1;

        std::uint16_t animIdToTile(std::uint16_t animId) noexcept {
            return animId == 0 ? std::uint16_t{0} : static_cast<std::uint16_t>(animId - 1);
        }

        bool hasAnimations(std::span<const data::TileDefinition> tiles, std::uint16_t tileId) noexcept {
            return tileId < tiles.size() && !tiles[tileId].animLayers.empty();
        }

        std::uint16_t chooseBaseTileCount(std::size_t tilesetSize, const TerrainStyle& style,
                                          const TerrainTileInputs& inputs) {
            std::size_t count = inputs.tiles.empty() ? tilesetSize : inputs.tiles.size();
            for (std::uint8_t kind = 0; kind < kPackedKindCount; ++kind) {
                count = std::max<std::size_t>(count, std::size_t{style.baseTile(kind)} + 1);
            }
            return static_cast<std::uint16_t>(std::min<std::size_t>(count, std::size_t{kLookTileIdMask} + 1));
        }

        // Tile ids that need a layer of their own: masks, animation frames and overlays past the base tiles.
        std::set<std::uint16_t> extraTiles(std::uint16_t baseTileCount, const TerrainTileInputs& inputs,
                                           bool masksPresent) {
            std::set<std::uint16_t> extra;
            const auto add = [&](std::uint16_t tileId) {
                if (tileId >= baseTileCount) {
                    extra.insert(tileId);
                }
            };
            if (masksPresent) {
                std::for_each(inputs.maskTiles.begin(), inputs.maskTiles.end(), add);
            }
            if (inputs.overlays != nullptr) {
                for (const data::OverlayTile& entry : overlayEntries(*inputs.overlays)) {
                    add(entry.tile);
                }
            }
            for (std::size_t id = 0; id < std::min<std::size_t>(inputs.tiles.size(), baseTileCount); ++id) {
                for (const data::TileAnimLayer& layer : inputs.tiles[id].animLayers) {
                    for (const std::uint16_t anim : layer.anims) {
                        add(animIdToTile(anim));
                    }
                }
            }
            return extra;
        }

        // Appends the tile's animation layers to the extra words; returns how many.
        std::uint32_t appendAnimations(const data::TileDefinition& tile, TileAtlas& atlas,
                                       const std::map<std::uint16_t, std::uint32_t>& extraLayers) {
            const auto layerOf = [&](std::uint16_t frameTile) -> std::uint32_t {
                return frameTile < atlas.baseTileCount ? std::uint32_t{frameTile} : extraLayers.at(frameTile);
            };
            const auto count = static_cast<std::uint32_t>(
                std::min<std::size_t>(tile.animLayers.size(), kTileInfoMaxAnimLayers));
            for (std::uint32_t i = 0; i < count; ++i) {
                const data::TileAnimLayer& layer = tile.animLayers[i];
                atlas.tileInfo.push_back(std::uint32_t{layer.frames} |
                                         (static_cast<std::uint32_t>(layer.anims.size()) << 8U));
                for (const std::uint16_t anim : layer.anims) {
                    atlas.tileInfo.push_back(layerOf(animIdToTile(anim)));
                }
            }
            return count;
        }

    }

    std::uint16_t animFrameTile(const data::TileAnimLayer& layer, std::uint32_t tick) noexcept {
        if (layer.anims.empty()) {
            return 0;
        }
        const std::uint32_t frames = std::max<std::uint32_t>(layer.frames, 1);
        const std::size_t frame = (tick / frames) % layer.anims.size();
        return animIdToTile(layer.anims[frame]);
    }

    std::optional<AnimationSource> animationSource(const data::TileLook& look, const TerrainStyle& style,
                                                   std::span<const data::TileDefinition> tiles) noexcept {
        if (hasAnimations(tiles, look.baseTile)) {
            return AnimationSource{look.baseTile, look.rotation};
        }
        for (const data::TileLayerLook& layer : look.layers) {
            if (layer.kind == 0) {
                continue;
            }
            const std::uint16_t tileId = style.baseTile(layer.kind);
            if (hasAnimations(tiles, tileId)) {
                return AnimationSource{tileId, layer.rotation};
            }
        }
        return std::nullopt;
    }

    TileAtlas buildTileAtlas(std::size_t tilesetSize, const TerrainStyle& style,
                             const TerrainTileInputs& inputs) {
        assert(inputs.maskTiles.empty() || inputs.maskTiles.size() == data::kMaskImageCount);
        TileAtlas atlas;
        atlas.baseTileCount = chooseBaseTileCount(tilesetSize, style, inputs);
        atlas.masksPresent = inputs.maskTiles.size() == data::kMaskImageCount;

        atlas.layerTiles.resize(atlas.baseTileCount);
        for (std::uint16_t id = 0; id < atlas.baseTileCount; ++id) {
            atlas.layerTiles[id] = id;
        }
        std::map<std::uint16_t, std::uint32_t> extraLayers;
        for (const std::uint16_t tileId : extraTiles(atlas.baseTileCount, inputs, atlas.masksPresent)) {
            extraLayers.emplace(tileId, static_cast<std::uint32_t>(atlas.layerTiles.size()));
            atlas.layerTiles.push_back(tileId);
        }
        const auto layerOf = [&](std::uint16_t tileId) -> std::uint32_t {
            return tileId < atlas.baseTileCount ? std::uint32_t{tileId} : extraLayers.at(tileId);
        };
        if (atlas.masksPresent) {
            for (std::size_t image = 0; image < atlas.maskLayers.size(); ++image) {
                atlas.maskLayers[image] = layerOf(inputs.maskTiles[image]);
            }
        }
        atlas.overlaysPresent = inputs.overlays != nullptr;
        if (atlas.overlaysPresent) {
            const auto entries = overlayEntries(*inputs.overlays);
            for (std::size_t entry = 0; entry < entries.size(); ++entry) {
                atlas.overlayLayers[entry] = layerOf(entries[entry].tile);
            }
        }

        atlas.tileInfo.assign(atlas.baseTileCount, 0);
        for (std::size_t id = 0; id < std::min<std::size_t>(inputs.tiles.size(), atlas.baseTileCount); ++id) {
            const data::TileDefinition& tile = inputs.tiles[id];
            assert(tile.id == id);
            if (tile.water) {
                atlas.tileInfo[id] |= kTileInfoWaterBit;
            }
            const auto offset = static_cast<std::uint32_t>(atlas.tileInfo.size());
            const std::uint32_t animLayers = appendAnimations(tile, atlas, extraLayers);
            if (animLayers != 0) {
                atlas.tileInfo[id] |=
                    (animLayers << kTileInfoAnimCountShift) | (offset << kTileInfoOffsetShift);
            }
        }
        return atlas;
    }

}
