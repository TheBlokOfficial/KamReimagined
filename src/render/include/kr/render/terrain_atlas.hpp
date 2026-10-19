#pragma once

#include <kr/data/kam_tiles.hpp>
#include <kr/data/rxx_file.hpp>
#include <kr/data/tile_look.hpp>
#include <kr/data/tile_overlays.hpp>
#include <kr/render/terrain_appearance.hpp>
#include <kr/render/tile_overlays.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace kr::render {

    // Tileset data beyond the kind table that the terrain pass needs (ADR-0006, points 5-8). Every part may
    // be empty: no mask images = transition layers are not drawn, no tile definitions = no animations and no
    // water light. Read only during TerrainRenderer::create().
    struct TerrainTileInputs {
        // Tile id of each mask image, indexed by mask image number (data::TileLook); empty or
        // data::kMaskImageCount entries.
        std::span<const std::uint16_t> maskTiles;
        // tiles.json definitions indexed by tile id (water flag, animation layers).
        std::span<const data::TileDefinition> tiles;
        // overlays.json: the pictures of roads and dig stages; null = overlays are not drawn. The renderer
        // keeps a copy.
        const data::TileOverlayRules* overlays = nullptr;
    };

    // Tile id of the frame `layer` shows at simulation tick `tick`: Anims[(tick div Frames) mod n] - 1, the
    // phase global to the map (ADR-0006, point 7). Frames 0 counts as 1; an empty layer or an id of 0 gives
    // tile 0. The shader computes the same.
    [[nodiscard]] std::uint16_t animFrameTile(const data::TileAnimLayer& layer, std::uint32_t tick) noexcept;

    struct AnimationSource {
        std::uint16_t tileId = 0; // tile whose AnimLayers are drawn
        std::uint8_t rotation = 0;

        friend bool operator==(const AnimationSource&, const AnimationSource&) = default;
    };

    // Whose animations a tile draws (ADR-0006, point 7, KaM Remake's VBO path): the base tile's, else those
    // of the first layer whose kind's base tile has any, each with its own rotation. The shader mirrors it.
    [[nodiscard]] std::optional<AnimationSource>
    animationSource(const data::TileLook& look, const TerrainStyle& style,
                    std::span<const data::TileDefinition> tiles) noexcept;

    // Water dither texels of one unrotated 32 x 32 tile: bit x of word y is set when texel (x, y) is part of
    // a water dither (docs/design/water-dither-notes.md, direction 1).
    inline constexpr std::size_t kDitherMaskRows = 32;
    using WaterDitherMask = std::array<std::uint32_t, kDitherMaskRows>;

    // Water dither masks of the land tiles that show water (shores), indexed by tile id, derived from the
    // tile data instead of a list of tile ids: the dither colour pairs are the 4-adjacent colour pairs of
    // every water kind's base tile (a kind whose BASE_TERRAIN tile is water in tiles.json) whose colours each
    // sit on one checkerboard parity only, and a texel of a tile that is not water itself but has water
    // (HasWater or a water corner kind) is dither when it makes such a pair with a horizontal and with a
    // vertical neighbour. That keeps sand or grass texels of a matching colour out. Water tiles get an empty
    // mask: they are averaged whole. Empty without tile definitions.
    [[nodiscard]] std::vector<WaterDitherMask> waterDitherMasks(std::span<const data::RxxSprite> tileset,
                                                                const TerrainStyle& style,
                                                                std::span<const data::TileDefinition> tiles);

    // Which Tileset.rxx sprite goes into which texture array layer, plus the per-tile table the shader reads.
    // Layers [0, baseTileCount) hold tile ids 0 .. baseTileCount - 1, so a base tile id is its own layer;
    // mask images and animation frames with larger ids follow, each id once, so ids above
    // GL_MAX_ARRAY_TEXTURE_LAYERS work.
    struct TileAtlas {
        std::vector<std::uint16_t> layerTiles; // tile id uploaded into each layer
        std::uint16_t baseTileCount = 0;       // <= kLookTileIdMask + 1
        bool masksPresent = false;             // false = transition layers are skipped
        std::array<std::uint32_t, data::kMaskImageCount> maskLayers{}; // layer of each mask image
        bool overlaysPresent = false;                                  // false = overlays are not drawn
        std::array<std::uint32_t, kOverlayEntryCount> overlayLayers{}; // layer of each overlayEntries() tile
        // R32UI words. Word t < baseTileCount describes tile id t: bit 0 water, bits 1..3 animation layer
        // count, bit 4 water dither mask, bits 5.. offset of the tile's extra words. There, a tile with the
        // mask bit starts with its WaterDitherMask (kDitherMaskRows words), then come its animation layers:
        // a header word (Frames | frame count << 8) followed by the texture layer of every frame.
        std::vector<std::uint32_t> tileInfo;
    };

    // Mask images of kind Gradient (the last of the 5 mask kinds, data::TileLook numbering) take their alpha
    // from the mask's alpha channel instead of red.
    inline constexpr std::uint8_t kFirstGradientMaskImage = 16;
    static_assert(kFirstGradientMaskImage + 4 == data::kMaskImageCount);

    inline constexpr std::uint32_t kTileInfoWaterBit = 1;
    inline constexpr unsigned kTileInfoAnimCountShift = 1;
    inline constexpr std::uint32_t kTileInfoMaxAnimLayers = 7;
    inline constexpr std::uint32_t kTileInfoDitherBit = 16;
    inline constexpr unsigned kTileInfoOffsetShift = 5;

    // `tilesetSize`: sprites in Tileset.rxx (tile ids 0 .. size - 1 exist). Base tiles cover every tile
    // definition and every kind's base tile, or the whole tileset without definitions, capped at the 10-bit
    // id range. Ids past the tileset still get a layer (it stays transparent black). `ditherMasks`
    // (waterDitherMasks(), indexed by tile id) go into tileInfo for the base tiles whose mask has a bit.
    [[nodiscard]] TileAtlas buildTileAtlas(std::size_t tilesetSize, const TerrainStyle& style,
                                           const TerrainTileInputs& inputs,
                                           std::span<const WaterDitherMask> ditherMasks = {});

}
