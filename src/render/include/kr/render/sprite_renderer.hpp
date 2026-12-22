#pragma once

#include <kr/data/color.hpp>
#include <kr/data/rxx_file.hpp>
#include <kr/render/terrain_renderer.hpp>

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace kr::render {

    // Sprites are positioned in sprite pixels: 1/40 of a tile edge, KaM's CELL_SIZE_PX. At zoom 1 (40 screen
    // pixels per tile, deviations #7) one sprite pixel is one screen pixel, so integer positions are the
    // "snap to a whole pixel" rule of KaM Remake at any zoom.
    inline constexpr std::int32_t kSpritePixelsPerTile = 40;

    // Size and anchor offset of one archive sprite; what placement needs without the pixels.
    struct SpriteGeometry {
        std::uint16_t width = 0; // 0: no sprite in this slot
        std::uint16_t height = 0;
        std::int16_t pivotX = 0; // offset of the top-left pixel from the anchor (RxxSprite::pivotX)
        std::int16_t pivotY = 0;
        // The body without its shadow in sprite pixels (RxxSprite::bodyBounds): set for unit archives only.
        std::optional<data::SpriteBounds> bodyBounds;

        // A constructor, so the four-value initializers of archives without body bounds stay complete.
        constexpr SpriteGeometry() noexcept = default;
        constexpr SpriteGeometry(std::uint16_t w, std::uint16_t h, std::int16_t px, std::int16_t py,
                                 std::optional<data::SpriteBounds> body = std::nullopt) noexcept
            : width(w), height(h), pivotX(px), pivotY(py), bodyBounds(body) {}

        [[nodiscard]] constexpr bool present() const noexcept { return width > 0 && height > 0; }
    };

    // Geometry of every slot of an archive, indexed like `sprites` (sprite number - 1).
    [[nodiscard]] std::vector<SpriteGeometry> spriteGeometry(std::span<const data::RxxSprite> sprites);

    // SpriteInstance::sprite packs the global slot (low 24 bits) with a team colour index (high 8 bits), so a
    // renderer holds at most kMaxSprites slots over all its archives.
    inline constexpr std::uint32_t kSpriteSlotBits = 24;
    inline constexpr std::uint32_t kMaxSprites = std::uint32_t{1} << kSpriteSlotBits;
    inline constexpr std::uint32_t kSpriteSlotMask = kMaxSprites - 1;

    // `slot` with team colour `team`: 0 draws the sprite as it is, k >= 1 paints its team mask with colour
    // k - 1 of SpriteRenderer::setTeamColors.
    [[nodiscard]] constexpr std::uint32_t spriteWithTeam(std::uint32_t slot, std::uint8_t team) noexcept {
        return (slot & kSpriteSlotMask) | (std::uint32_t{team} << kSpriteSlotBits);
    }

    // Colour of the selected group's flag: white, or 0x404040 when the player's colour is bright, its channel
    // sum above 0x240 (ADR-0010 pkt 9).
    inline constexpr std::int32_t kBrightFlagSum = 0x240;
    inline constexpr data::Rgb8 kSelectedFlagLight{0xFF, 0xFF, 0xFF};
    inline constexpr data::Rgb8 kSelectedFlagDark{0x40, 0x40, 0x40};
    [[nodiscard]] constexpr data::Rgb8 selectedFlagColor(data::Rgb8 playerColor) noexcept {
        const std::int32_t sum = playerColor.r + playerColor.g + playerColor.b;
        return sum > kBrightFlagSum ? kSelectedFlagDark : kSelectedFlagLight;
    }

    // Most player colours a table with the two selection colours can hold: a team index is a uint8 and the
    // dark colour sits at playerCount + 2.
    inline constexpr std::size_t kMaxSelectionPlayers = 253;

    // setTeamColors input with the two selection colours (light, dark) behind the player colours, so a
    // renderer can draw a selected flag with a team index of its own. Precondition: playerColors.size() <=
    // kMaxSelectionPlayers (the table is cut at 255 colours, which would drop the dark one).
    [[nodiscard]] std::vector<data::Rgb8> withSelectionColors(std::span<const data::Rgb8> playerColors);
    // Team index (spriteWithTeam) of a selected flag for a table made by withSelectionColors from
    // `playerCount` player colours. Precondition: playerCount <= kMaxSelectionPlayers.
    [[nodiscard]] constexpr std::uint8_t selectedFlagTeam(std::size_t playerCount,
                                                          data::Rgb8 playerColor) noexcept {
        assert(playerCount <= kMaxSelectionPlayers && "the selection team index would not fit a uint8");
        const bool dark = selectedFlagColor(playerColor) == kSelectedFlagDark;
        return static_cast<std::uint8_t>(playerCount + (dark ? 2 : 1));
    }

    // Sort keys count 1/5 of a sprite pixel: a group flag sits 0.01 tile (0.4 px) behind or in front of its
    // bearer, which whole pixels would turn into a tie (ADR-0008 pkt 5).
    inline constexpr std::int32_t kSortKeyScale = 5;

    // SpriteInstance::reveal of a sprite drawn whole (kBuildStepOne of house_build_steps.hpp).
    inline constexpr std::uint32_t kRevealFull = 65535;
    // SpriteInstance::reveal of a sprite drawn whole and half transparent.
    inline constexpr std::uint32_t kRevealGhost = kRevealFull + 1;
    // SpriteInstance::reveal of a sprite drawn whole in red, its team colour too: something about to be
    // removed.
    inline constexpr std::uint32_t kRevealDoomed = kRevealFull + 2;

    // SpriteInstance::reserved0 for a sprite standing on tile (x, y): the tile whose fog darkens it.
    [[nodiscard]] constexpr std::uint32_t fogTileCode(std::int32_t x, std::int32_t y) noexcept {
        return static_cast<std::uint32_t>(x + 1) | (static_cast<std::uint32_t>(y + 1) << 16U);
    }

    // How a sprite shaded per pixel (fogFootCode) takes the fog: every pixel takes the fog of the ground
    // under it, like the terrain beside it (the fog is a pure overlay); the foot row and span are unused.
    // Fade: the pixel is not greyed but faded out (colour and alpha) by the visible coverage of its ground.
    enum class FogFoot : std::uint32_t {
        Ground = 0,
        Fade = 1,
    };

    // SpriteInstance::reserved0 of a sprite shaded per pixel; reserved1 then holds fogFootSpan and reserved2
    // the terrain lift already subtracted from y (sprite pixels), to find the ground under each pixel.
    [[nodiscard]] constexpr std::uint32_t fogFootCode(FogFoot mode, std::int32_t footRow) noexcept {
        return 0x80000000U | (static_cast<std::uint32_t>(mode) << 29U) |
               (static_cast<std::uint32_t>(footRow) & 0xFFFFU);
    }
    [[nodiscard]] constexpr std::uint32_t fogFootSpan(std::int32_t x0, std::int32_t x1) noexcept {
        return (static_cast<std::uint32_t>(x0) & 0xFFFFU) | (static_cast<std::uint32_t>(x1) << 16U);
    }

    // One sprite to draw. The layout is the GPU buffer's (std430, two ivec4).
    struct SpriteInstance {
        // Top-left corner in sprite pixels from map vertex (0, 0) at height 0, y down; the terrain lift is
        // already subtracted from y.
        std::int32_t x = 0;
        std::int32_t y = 0;
        // Global slot (archive base + sprite number - 1) and team colour, see spriteWithTeam.
        std::uint32_t sprite = 0;
        // Draw order (smaller first) in kSortKeyScale units per sprite pixel; map objects use their foot y.
        std::int32_t sortKey = 0;
        // Below kRevealFull the sprite shows only the pixels whose body mask exceeds 1 - reveal / kRevealFull
        // (a house under construction); the mask is then no team colour. kRevealFull: drawn as it is.
        // kRevealGhost: drawn whole at half opacity. kRevealDoomed: drawn whole in red.
        std::uint32_t reveal = kRevealFull;
        // fogTileCode of the ground tile whose fog darkens the sprite; fogFootCode: per pixel; 0: not
        // darkened.
        std::uint32_t reserved0 = 0;
        // With fogFootCode only: fogFootSpan of the foot vertices and the terrain lift in sprite pixels.
        std::uint32_t reserved1 = 0;
        std::uint32_t reserved2 = 0;

        friend bool operator==(const SpriteInstance&, const SpriteInstance&) = default;
    };
    static_assert(sizeof(SpriteInstance) == 32, "SpriteInstance is uploaded as two ivec4");

    // Where one sprite lies in the atlas.
    struct SpriteAtlasEntry {
        std::uint16_t page = 0;
        std::uint16_t x = 0; // texel of the top-left pixel in the page
        std::uint16_t y = 0;
        std::uint16_t width = 0; // 0: not in the atlas (empty slot or larger than a page)
        std::uint16_t height = 0;

        friend bool operator==(const SpriteAtlasEntry&, const SpriteAtlasEntry&) = default;
    };

    struct SpriteAtlasLayout {
        std::int32_t pageSize = 0; // square pages, texels
        std::uint32_t pageCount = 0;
        std::vector<SpriteAtlasEntry> entries; // per archive slot
    };

    // Shelf-packs the present sprites into square pages, tallest first (ties by slot), with a one-texel gap
    // so no sprite edge touches another sprite.
    [[nodiscard]] SpriteAtlasLayout packSprites(std::span<const data::RxxSprite> sprites,
                                                std::int32_t pageSize);
    // The archives back to back in one layout; entries are indexed by global slot (ties by global slot).
    [[nodiscard]] SpriteAtlasLayout packSprites(std::span<const std::span<const data::RxxSprite>> archives,
                                                std::int32_t pageSize);
    // Global slot of each archive's first sprite when the archives lie back to back: 0, then the running
    // total of the earlier archives' slots (empty archives take none).
    [[nodiscard]] std::vector<std::uint32_t>
    spriteArchiveBases(std::span<const std::span<const data::RxxSprite>> archives);

    // What a ground decal draws: a flat GUI sprite that follows the terrain heights (plans and fences).
    // Markup: the X of two diagonal strips across the tile (field plans). The edges lie on one side of the
    // tile, the sprite's width being the strip's thickness: horizontal ones a little longer than the tile and
    // above its edge, vertical ones as tall as the edge with the sprite cropped, not stretched.
    enum class DecalShape : std::int32_t { Markup, EdgeNorth, EdgeSouth, EdgeWest, EdgeEast };

    // One decal on map tile (x, y), which must lie on the map. The layout is the GPU buffer's (std430 ivec4).
    struct GroundDecal {
        std::int32_t x = 0;
        std::int32_t y = 0;
        DecalShape shape = DecalShape::Markup;
        std::uint32_t slot = 0; // global slot of the sprite, like SpriteInstance::sprite without a team

        friend bool operator==(const GroundDecal&, const GroundDecal&) = default;
    };
    static_assert(sizeof(GroundDecal) == 16, "GroundDecal is uploaded as an ivec4");

    struct SpriteRendererCreateResult;

    // Draws sprites of one or more archives over the terrain: all archives packed together into RGBA8 pages
    // of one texture array (team masks in an R8 array of the same layout), nearest texels, no depth test, no
    // tint and no terrain light. One draw call per batch in the given order, so callers sort instances first.
    //
    // Blending is premultiplied (ONE / ONE_MINUS_SRC_ALPHA). The fragment is the base sprite blended with
    // straight alpha a, then the team colour over it with the mask m (0 without a team), folded into one:
    // rgb = base * a * (1 - m) + team * m, alpha = 1 - (1 - a)(1 - m); KaM Remake's two quads in one pass.
    // Needs a current GL context for its whole lifetime.
    class SpriteRenderer {
    public:
        // Archive i's sprite number n is global slot archiveBase(i) + n - 1. Fails when the archives hold
        // more than kMaxSprites slots, the pages exceed GL_MAX_ARRAY_TEXTURE_LAYERS or a shader does not
        // build. `pageSize` is capped at GL_MAX_TEXTURE_SIZE.
        [[nodiscard]] static SpriteRendererCreateResult
        create(std::span<const std::span<const data::RxxSprite>> archives, std::int32_t pageSize = 2048);
        // A single archive: global slot = sprite number - 1.
        [[nodiscard]] static SpriteRendererCreateResult create(std::span<const data::RxxSprite> sprites,
                                                               std::int32_t pageSize = 2048);

        SpriteRenderer(SpriteRenderer&& other) noexcept;
        SpriteRenderer& operator=(SpriteRenderer&& other) noexcept;
        SpriteRenderer(const SpriteRenderer&) = delete;
        SpriteRenderer& operator=(const SpriteRenderer&) = delete;
        ~SpriteRenderer();

        [[nodiscard]] std::uint32_t pageCount() const noexcept;
        // Number of archives the renderer was created from.
        [[nodiscard]] std::size_t archiveCount() const noexcept;
        // Global slot of archive `archive`'s first sprite; precondition: archive < number of archives.
        [[nodiscard]] std::uint32_t archiveBase(std::size_t archive) const noexcept;

        // Colours of team indices 1..colors.size(); an instance with a higher index draws without colour.
        void setTeamColors(std::span<const data::Rgb8> colors);

        // Draws `instances` in order into the current framebuffer with the terrain's camera transform; the
        // caller sets glViewport to `viewport`. Instances of slots not in the atlas draw nothing.
        // `fogTexture` is TerrainRenderer::fogTexture() (0: no fog): an instance whose reserved0 is not 0
        // (fogTileCode of its ground tile) is darkened by the fog level there, like the terrain.
        void draw(std::span<const SpriteInstance> instances, const TerrainCamera& camera, Viewport viewport,
                  std::uint32_t fogTexture = 0) const;

        // Draws `decals` in one instanced call over the terrain, in order, with straight alpha blending.
        // `heightsTexture` is TerrainRenderer::heightsTexture(), the vertex heights the terrain is lifted by.
        // `fogTexture` (0: no fog) shades each decal pixel by the fog of the ground under it, like the
        // terrain. Same viewport contract as draw().
        void drawDecals(std::span<const GroundDecal> decals, std::uint32_t heightsTexture,
                        const TerrainCamera& camera, Viewport viewport, std::uint32_t fogTexture = 0) const;

    private:
        struct Impl;
        explicit SpriteRenderer(std::unique_ptr<Impl> impl) noexcept;

        std::unique_ptr<Impl> m_impl;
    };

    struct SpriteRendererCreateResult {
        std::optional<SpriteRenderer> renderer;
        std::string error;

        [[nodiscard]] bool ok() const noexcept { return renderer.has_value(); }
    };

}
