#pragma once

#include <kr/data/rxx_file.hpp>
#include <kr/render/terrain_renderer.hpp>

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

        [[nodiscard]] constexpr bool present() const noexcept { return width > 0 && height > 0; }
    };

    // Geometry of every slot of an archive, indexed like `sprites` (sprite number - 1).
    [[nodiscard]] std::vector<SpriteGeometry> spriteGeometry(std::span<const data::RxxSprite> sprites);

    // One sprite to draw. The layout is the GPU buffer's (std430 ivec4).
    struct SpriteInstance {
        // Top-left corner in sprite pixels from map vertex (0, 0) at height 0, y down; the terrain lift is
        // already subtracted from y.
        std::int32_t x = 0;
        std::int32_t y = 0;
        std::uint32_t sprite = 0; // archive slot, sprite number - 1
        std::int32_t sortKey = 0; // draw order (smaller first); map objects use the foot y in sprite pixels

        friend bool operator==(const SpriteInstance&, const SpriteInstance&) = default;
    };
    static_assert(sizeof(SpriteInstance) == 16, "SpriteInstance is uploaded as an ivec4");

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

    struct SpriteRendererCreateResult;

    // Draws sprites of one archive over the terrain: the archive packed into RGBA8 pages of one texture
    // array, nearest texels, straight alpha blended SRC_ALPHA / ONE_MINUS_SRC_ALPHA, no depth test, no tint
    // and no terrain light. One draw call per batch in the given order, so callers sort instances first.
    // Needs a current GL context for its whole lifetime.
    class SpriteRenderer {
    public:
        // Fails when the pages exceed GL_MAX_ARRAY_TEXTURE_LAYERS or a shader does not build. `pageSize` is
        // capped at GL_MAX_TEXTURE_SIZE.
        [[nodiscard]] static SpriteRendererCreateResult create(std::span<const data::RxxSprite> sprites,
                                                               std::int32_t pageSize = 2048);

        SpriteRenderer(SpriteRenderer&& other) noexcept;
        SpriteRenderer& operator=(SpriteRenderer&& other) noexcept;
        SpriteRenderer(const SpriteRenderer&) = delete;
        SpriteRenderer& operator=(const SpriteRenderer&) = delete;
        ~SpriteRenderer();

        [[nodiscard]] std::uint32_t pageCount() const noexcept;

        // Draws `instances` in order into the current framebuffer with the terrain's camera transform; the
        // caller sets glViewport to `viewport`. Instances of slots not in the atlas draw nothing.
        void draw(std::span<const SpriteInstance> instances, const TerrainCamera& camera,
                  Viewport viewport) const;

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
