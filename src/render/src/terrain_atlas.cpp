#include <kr/render/terrain_atlas.hpp>

#include <algorithm>
#include <cassert>
#include <map>
#include <optional>
#include <set>
#include <utility>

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

        // ---- Water dither masks ----

        constexpr std::size_t kMaskTexels = kDitherMaskRows;

        using Colour = std::uint32_t; // opaque RGB, red in the low byte

        // A tileset sprite read as a tile: invalid unless it is a present 32 x 32 sprite. at() gives nullopt
        // for a see-through texel, which is never dither.
        class TileImage {
        public:
            explicit TileImage(const data::RxxSprite* sprite)
                : m_sprite(sprite != nullptr && sprite->present && sprite->width == kMaskTexels &&
                                   sprite->height == kMaskTexels &&
                                   sprite->rgba.size() == kMaskTexels * kMaskTexels * 4
                               ? sprite
                               : nullptr) {}

            [[nodiscard]] bool valid() const noexcept { return m_sprite != nullptr; }

            [[nodiscard]] std::optional<Colour> at(std::size_t x, std::size_t y) const noexcept {
                const std::uint8_t* p = &m_sprite->rgba[(y * kMaskTexels + x) * 4];
                if (p[3] != 255) {
                    return std::nullopt;
                }
                return Colour{p[0]} | (Colour{p[1]} << 8U) | (Colour{p[2]} << 16U);
            }

        private:
            const data::RxxSprite* m_sprite;
        };

        using ColourPair = std::pair<Colour, Colour>; // smaller first

        TileImage tileImage(std::span<const data::RxxSprite> tileset, std::size_t tileId) {
            return TileImage(tileId < tileset.size() ? &tileset[tileId] : nullptr);
        }

        // Kinds whose base tile is water, as a bit set over the packed kind numbers.
        std::uint32_t waterKinds(const TerrainStyle& style, std::span<const data::TileDefinition> tiles) {
            std::uint32_t kinds = 0;
            for (std::uint8_t kind = 0; kind < kPackedKindCount; ++kind) {
                const std::uint16_t tileId = style.baseTile(kind);
                if (tileId < tiles.size() && tiles[tileId].water) {
                    kinds |= 1U << kind;
                }
            }
            return kinds;
        }

        // Opaque colours of one tile by the parity of x + y they occur at: bit 0 even, bit 1 odd.
        std::map<Colour, unsigned> colourParities(const TileImage& image) {
            std::map<Colour, unsigned> parities;
            for (std::size_t y = 0; y < kMaskTexels; ++y) {
                for (std::size_t x = 0; x < kMaskTexels; ++x) {
                    if (const auto colour = image.at(x, y)) {
                        parities[*colour] |= 1U << ((x + y) % 2);
                    }
                }
            }
            return parities;
        }

        // The colour pairs the water dithers are made of. A dither is a checkerboard whose two cells each
        // take a few shades (tile 192: browns and teals), so a pair is two 4-adjacent colours of a water
        // kind's base tile that each occur on one checkerboard parity only. A tile with no such colours (a
        // plain or blotchy picture) contributes nothing. Parities are per tile, as tiles may be out of phase.
        std::set<ColourPair> ditherPairs(std::span<const data::RxxSprite> tileset, const TerrainStyle& style,
                                         std::uint32_t kinds) {
            std::set<ColourPair> pairs;
            for (std::uint8_t kind = 0; kind < kPackedKindCount; ++kind) {
                const TileImage image = tileImage(tileset, style.baseTile(kind));
                if ((kinds & (1U << kind)) == 0 || !image.valid()) {
                    continue;
                }
                const std::map<Colour, unsigned> parities = colourParities(image);
                const auto add = [&](std::optional<Colour> a, std::optional<Colour> b) {
                    if (a && b && parities.at(*a) != 3U && parities.at(*b) != 3U && *a != *b) {
                        pairs.insert(std::minmax(*a, *b));
                    }
                };
                for (std::size_t y = 0; y < kMaskTexels; ++y) {
                    for (std::size_t x = 0; x < kMaskTexels; ++x) {
                        if (x + 1 < kMaskTexels) {
                            add(image.at(x, y), image.at(x + 1, y));
                        }
                        if (y + 1 < kMaskTexels) {
                            add(image.at(x, y), image.at(x, y + 1));
                        }
                    }
                }
            }
            return pairs;
        }
        bool showsWater(const data::TileDefinition& tile, std::uint32_t kinds) noexcept {
            if (tile.water) {
                return false; // averaged whole, no mask needed
            }
            return tile.hasWater ||
                   std::any_of(tile.cornerKinds.begin(), tile.cornerKinds.end(), [&](std::uint8_t kind) {
                       return kind < kPackedKindCount && (kinds & (1U << kind)) != 0;
                   });
        }

        // A texel is dither when it makes a dither pair with a horizontal and with a vertical neighbour: a
        // piece of checkerboard. Shore edges keep their water texels; a lone texel of a water colour in sand
        // or grass has no such neighbours.
        WaterDitherMask checkerboardMask(const TileImage& image, const std::set<ColourPair>& pairs) {
            const auto isPair = [&](std::optional<Colour> a, std::size_t x, std::size_t y) {
                const auto b = image.at(x, y);
                return b && *a != *b && pairs.contains(std::minmax(*a, *b));
            };
            WaterDitherMask mask{};
            for (std::size_t y = 0; y < kMaskTexels; ++y) {
                for (std::size_t x = 0; x < kMaskTexels; ++x) {
                    const auto colour = image.at(x, y);
                    if (!colour) {
                        continue;
                    }
                    const bool horizontal = (x > 0 && isPair(colour, x - 1, y)) ||
                                            (x + 1 < kMaskTexels && isPair(colour, x + 1, y));
                    const bool vertical = (y > 0 && isPair(colour, x, y - 1)) ||
                                          (y + 1 < kMaskTexels && isPair(colour, x, y + 1));
                    if (horizontal && vertical) {
                        mask[y] |= 1U << x;
                    }
                }
            }
            return mask;
        }

    }
    std::vector<WaterDitherMask> waterDitherMasks(std::span<const data::RxxSprite> tileset,
                                                  const TerrainStyle& style,
                                                  std::span<const data::TileDefinition> tiles) {
        std::vector<WaterDitherMask> masks(tiles.size(), WaterDitherMask{});
        const std::uint32_t kinds = waterKinds(style, tiles);
        const std::set<ColourPair> pairs = ditherPairs(tileset, style, kinds);
        if (pairs.empty()) {
            return masks;
        }
        for (std::size_t id = 0; id < tiles.size(); ++id) {
            const TileImage image = tileImage(tileset, id);
            if (image.valid() && showsWater(tiles[id], kinds)) {
                masks[id] = checkerboardMask(image, pairs);
            }
        }
        return masks;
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
                             const TerrainTileInputs& inputs, std::span<const WaterDitherMask> ditherMasks) {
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
            const bool dither = id < ditherMasks.size() && std::any_of(
                                                               ditherMasks[id].begin(), ditherMasks[id].end(),
                                                               [](std::uint32_t row) { return row != 0; });
            if (dither) {
                atlas.tileInfo.insert(atlas.tileInfo.end(), ditherMasks[id].begin(), ditherMasks[id].end());
            }
            const std::uint32_t animLayers = appendAnimations(tile, atlas, extraLayers);
            if (dither || animLayers != 0) {
                atlas.tileInfo[id] |= (dither ? kTileInfoDitherBit : 0U) |
                                      (animLayers << kTileInfoAnimCountShift) |
                                      (offset << kTileInfoOffsetShift);
            }
        }
        return atlas;
    }

}
