#pragma once

#include <kr/data/color.hpp>
#include <kr/data/minimap_settings.hpp>
#include <kr/data/rxx_file.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/tile_look.hpp>
#include <kr/sim/fog.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/world.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace kr::game {

    // A rectangle of tiles: x..x+width-1, y..y+height-1.
    struct MinimapFrame {
        std::int32_t x = 0;
        std::int32_t y = 0;
        std::int32_t width = 0;
        std::int32_t height = 0;
        friend bool operator==(const MinimapFrame&, const MinimapFrame&) = default;
    };

    // Bounding box of the explored tiles, inclusive; empty when nothing is explored.
    struct ExploredBox {
        bool empty = true;
        std::int32_t x0 = 0;
        std::int32_t y0 = 0;
        std::int32_t x1 = 0;
        std::int32_t y1 = 0;
    };

    // Scans a fog explored plane (bit y * width + x). A row without a set bit costs one byte test per 8
    // tiles.
    [[nodiscard]] ExploredBox exploredBox(std::span<const std::uint8_t> bits, std::int32_t width,
                                          std::int32_t height);

    // The frame after the explored box changed. A frame always has the whole map's aspect, rounded up to
    // whole tiles (so within a tile of it), and stays inside the map. Kept while the box plus the margin
    // (cut at the map's edges) lies inside `current`; otherwise the smallest such frame that covers the box
    // plus the margin, at least the minimum size, and `current` (so it never shrinks), centred on that area
    // and shifted into the map, so an explored tile past the margin moves that edge out by the tile. The
    // whole map when `wholeMap` is set. With nothing explored: `current`, or the minimum frame centred on
    // the map. The camera's bound grows from it (reachFrame) but is never clamped to it alone.
    [[nodiscard]] MinimapFrame nextFrame(const std::optional<MinimapFrame>& current, const ExploredBox& box,
                                         std::int32_t mapWidth, std::int32_t mapHeight,
                                         const data::MinimapSettings& settings, bool wholeMap);

    // Positions in tiles or pixels in 1/65536 units; a pixel's centre is its index + 0.5.
    inline constexpr std::int32_t kMinimapFractionBits = 16;
    struct MinimapPoint {
        std::int64_t x = 0;
        std::int64_t y = 0;
    };
    [[nodiscard]] constexpr std::int64_t minimapPixelCentre(std::int32_t pixel) noexcept {
        return (static_cast<std::int64_t>(pixel) << kMinimapFractionBits) + (1 << (kMinimapFractionBits - 1));
    }

    // A tile or pixel coordinate to 1/65536 units, rounded to nearest. The one conversion for both the
    // pointer and the view rectangle, so the press and the drawing agree.
    [[nodiscard]] std::int64_t toMinimapFixed(float value) noexcept;

    // The frame fitted into a square image. The drawn area has the whole map's aspect, whatever the frame
    // (the frame is stretched to it, within a tile): the longer map side fills the image and the shorter is
    // rounded to the nearest pixel and centred (KaM Remake), the rest is band. So the bands are those of the
    // whole map and never change as the frame grows; none on a square map.
    struct MinimapFit {
        MinimapFrame frame; // the tiles the drawn area shows
        std::int32_t imageSize = 0;
        std::int32_t offsetX = 0; // the drawn area inside the image, in pixels; the rest is band
        std::int32_t offsetY = 0;
        std::int32_t drawWidth = 0;
        std::int32_t drawHeight = 0;
    };
    [[nodiscard]] MinimapFit fitFrame(const MinimapFrame& frame, std::int32_t imageSize,
                                      std::int32_t mapWidth, std::int32_t mapHeight);

    // Pixel position (continuous, 1/65536 pixel) to tile position, and back: the drawn area is the frame.
    // The only mapping between tiles and image pixels. Not clamped: a point on a band maps outside the
    // frame; the caller clamps.
    [[nodiscard]] MinimapPoint pixelToTile(const MinimapFit& fit, MinimapPoint pixel) noexcept;
    [[nodiscard]] MinimapPoint tileToPixel(const MinimapFit& fit, MinimapPoint tile) noexcept;

    // The tile a pointer over the image points at: a pixel on a band clamps to the drawn area first, then the
    // tile to the map [0, mapWidth] x [0, mapHeight]. The click and the view rectangle share the mapping.
    [[nodiscard]] MinimapPoint minimapAimTile(const MinimapFit& fit, MinimapPoint pixel,
                                              std::int32_t mapWidth, std::int32_t mapHeight) noexcept;

    // One edge of the view rectangle: an inclusive run of image pixels, one pixel thick.
    struct MinimapSegment {
        std::int32_t x0 = 0;
        std::int32_t y0 = 0;
        std::int32_t x1 = 0;
        std::int32_t y1 = 0;
    };
    // Left, top, right, bottom; all four, or none when the rectangle does not overlap the drawn area.
    using MinimapViewEdges = std::array<std::optional<MinimapSegment>, 4>;
    // The edges of the tile rectangle [min, max] (tile units, 1/65536) in the image, clamped to the drawn
    // area: always a closed rectangle, an edge past the area (the top pad, a view larger than the frame, a
    // view partly outside the frame) lies on its border. No pixel is ever emitted outside the drawn area.
    [[nodiscard]] MinimapViewEdges minimapViewEdges(const MinimapFit& fit, MinimapPoint min,
                                                    MinimapPoint max) noexcept;
    // Mean RGB of every present tileset sprite, indexed by tile id (sprite index - 1); black for an empty
    // slot.
    [[nodiscard]] std::vector<data::Rgb8> meanTileColors(std::span<const data::RxxSprite> tileset);

    // Colour of every terrain kind: the mean colour of its base tile; black when the tile has no sprite.
    [[nodiscard]] std::vector<data::Rgb8> kindColors(std::span<const data::TerrainBaseTile> baseTiles,
                                                     std::span<const data::Rgb8> tileColors);

    // The colour tables a tile's colour is composed from.
    struct MinimapColours {
        std::vector<data::Rgb8> tiles;          // mean colour by tile id
        std::vector<data::Rgb8> kinds;          // mean colour of each terrain kind's base tile
        std::vector<std::uint8_t> maskCoverage; // by mask image: mean mask alpha, 0..255
    };

    // Mean mask alpha of each mask image (tile ids `maskTiles`): the red channel, the alpha channel for a
    // Gradient mask, as the terrain shader reads them; 0 for a missing sprite.
    [[nodiscard]] std::vector<std::uint8_t> maskCoverage(std::span<const data::RxxSprite> tileset,
                                                         std::span<const std::uint16_t> maskTiles);

    // The tile as the main view draws it, in one colour: the base tile's mean with each layer's kind colour
    // mixed over it by its mask coverage, in layer order.
    [[nodiscard]] data::Rgb8 tileLookColour(const data::TileLook& look,
                                            const MinimapColours& colours) noexcept;

    // Per-tile shading of the image. Empty `fogLevels` means no fog. Empty `fogLevels` means no fog.
    struct MinimapShading {
        std::span<const std::uint8_t> kindWater; // per terrain kind: non-zero for water
        std::span<const std::uint8_t>
            fogLevels; // per vertex, row-major: 0 unexplored, grey level, 255 visible
    };

    // The colour of one vertex after light and fog. The light is added, `colour + round(light * 64)` per
    // channel (Remake), clamped; fog level 0 is black, the grey level the darkened look, 255 plain.
    [[nodiscard]] data::Rgb8 shadeVertexColour(data::Rgb8 colour, float light,
                                               std::uint8_t fogLevel) noexcept;
    // A tile's fog level is the brightest of its four corners (Remake CheckTileRev), so a tile touching
    // seen ground is never blacked or greyed by its unseen corners.
    [[nodiscard]] std::uint8_t tileFogLevel(std::uint8_t a, std::uint8_t b, std::uint8_t c,
                                            std::uint8_t d) noexcept;
    // The same without fog.
    [[nodiscard]] data::Rgb8 lightColour(data::Rgb8 colour, float light) noexcept;

    // Opaque RGBA, imageSize x imageSize, row-major: every tile a flat square of its look's colour (`looks`
    // by tile, row-major), lit and fogged by the mean of its four corners; the bands are opaque black until

    // // clearBands clears them.
    [[nodiscard]] std::vector<std::uint8_t>
    renderMinimap(const sim::TerrainView& terrain, std::span<const data::TileLook> looks,
                  const MinimapColours& colours, const MinimapShading& shading, const MinimapFit& fit);

    // What the object passes read. `unfiltered` (a whole-map or spectator image) shows every object, no fog.
    struct MinimapObjects {
        const sim::World& world;
        const sim::TerrainView& seen;
        const data::MinimapSettings& settings;
        const MinimapFit& fit;
        std::uint8_t hand;
        bool unfiltered;
        std::span<const data::Rgb8> playerColors; // by hand
    };

    // The layers, painted in this order, later over earlier; each can be switched off.
    inline constexpr std::uint8_t kMinimapAnimals = 1;
    inline constexpr std::uint8_t kMinimapRoads = 2;
    inline constexpr std::uint8_t kMinimapUnits = 4;
    inline constexpr std::uint8_t kMinimapHouses = 8;
    inline constexpr std::uint8_t kMinimapAllLayers = 15;

    // Each fills its tiles' pixels, at least one pixel per tile, in the RGBA `image` of the fit.
    void paintAnimals(std::vector<std::uint8_t>& image, const MinimapObjects& objects);
    void paintRoads(std::vector<std::uint8_t>& image, const MinimapObjects& objects);
    void paintUnits(std::vector<std::uint8_t>& image, const MinimapObjects& objects);
    void paintHouses(std::vector<std::uint8_t>& image, const MinimapObjects& objects);
    void paintObjects(std::vector<std::uint8_t>& image, const MinimapObjects& objects, std::uint8_t layers);

    // Sets the pixels outside the drawn area (the bands) to transparent black.
    void clearBands(std::vector<std::uint8_t>& image, const MinimapFit& fit);

    // What a rebuilt image depends on besides the 10-tick timer.
    struct MinimapRebuildKey {
        std::uint32_t tickBucket = 0; // tickCount() / 10
        std::uint8_t hand = 0;
        sim::FogMode fogMode = sim::FogMode::Classic;
        std::int32_t uiScale = 100;
        std::int32_t windowWidth = 0;
        std::int32_t windowHeight = 0;
        std::int32_t imageSize = 0;
        // The tiles to show (GameInput::minimapFrame, the camera's bounds too); a zero size is the whole map.
        MinimapFrame frame;
        friend bool operator==(const MinimapRebuildKey&, const MinimapRebuildKey&) = default;
    };

    class Minimap {
    public:
        Minimap(data::MinimapSettings settings, MinimapColours colours, std::vector<std::uint8_t> kindWater);

        // True when the image is missing or the key differs from the one it was built for. Several ticks may
        // run per frame, so the tick is compared by its bucket, not by a counter.
        [[nodiscard]] bool needsRebuild(const MinimapRebuildKey& key) const noexcept;

        // Rebuilds the fit of `key.frame` and the image; `seen` is the hand's view of the terrain, `looks`
        // the tile looks the main view draws for it, `playerColors` the flag colour by hand.
        void rebuild(const sim::World& world, const sim::TerrainView& seen,
                     std::span<const data::TileLook> looks, const MinimapRebuildKey& key,
                     std::span<const data::Rgb8> playerColors);

        // Which object layers the next rebuild paints (kMinimap* flags).
        void setLayers(std::uint8_t layers) noexcept { m_layers = layers; }

        [[nodiscard]] const MinimapFit& fit() const noexcept { return m_fit; }
        [[nodiscard]] std::span<const std::uint8_t> rgba() const noexcept { return m_image; }

    private:
        data::MinimapSettings m_settings;
        MinimapColours m_colours;
        std::vector<std::uint8_t> m_kindWater;
        std::optional<MinimapRebuildKey> m_key;
        std::uint8_t m_layers = kMinimapAllLayers & ~kMinimapAnimals; // animals off by default (owner)
        MinimapFit m_fit;
        std::vector<std::uint8_t> m_image;
    };

}
