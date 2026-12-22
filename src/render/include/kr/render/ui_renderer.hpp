#pragma once

#include <kr/data/rxx_file.hpp>
#include <kr/render/terrain_renderer.hpp>
#include <kr/render/ui_atlas.hpp>
#include <kr/render/ui_draw_list.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>

namespace kr::render {

    // One page of a font's glyph atlas as raw pixels: `rgba` holds width * height pixels, row-major, 4 bytes
    // each (straight alpha). Its page id in UiDrawList glyphs is its index in the setFontPages span.
    struct UiFontPageImage {
        std::int32_t width = 0;
        std::int32_t height = 0;
        std::span<const std::uint8_t> rgba;
    };

    struct UiRendererCreateResult;

    // The screen pass of the UI (ADR-0010 pkt 3), drawn after the world: an orthographic projection over the
    // whole framebuffer, one UI pixel being one framebuffer pixel. Sprites and glyphs are sampled nearest.
    // Scissors are glScissor rectangles. Needs a current GL context for its whole lifetime.
    class UiRenderer {
    public:
        // The atlas packs `gui` (GUI.rxx) and the flag frames of `houses` (Houses_a.rxx, uiFlagSprites) into
        // RGBA8 pages with team masks, the slots being UiAtlasMap's. Fails when the pages exceed
        // GL_MAX_ARRAY_TEXTURE_LAYERS or the shader does not build. `pageSize` is capped at
        // GL_MAX_TEXTURE_SIZE. `guiMain` (GUIMain.rxx, may be empty) takes the slots after the flags,
        // then `campaignImages` (one sprite per campaign; one wider or taller than `pageSize` stays empty),
        // then `pictures`, whose pixels setPicture() may replace later.
        [[nodiscard]] static UiRendererCreateResult
        create(std::span<const data::RxxSprite> gui, std::span<const data::RxxSprite> houses,
               std::span<const data::RxxSprite> guiMain = {},
               std::span<const data::RxxSprite> campaignImages = {},
               std::span<const data::RxxSprite> pictures = {}, std::int32_t pageSize = 2048);

        // Replaces the pixels of picture `index` (UiAtlasMap::picture), for art that is loaded after the
        // renderer is built. Ignored when `index` is out of range or `sprite` has another size than the
        // picture given to create().
        void setPicture(std::size_t index, const data::RxxSprite& sprite);

        UiRenderer(UiRenderer&& other) noexcept;
        UiRenderer& operator=(UiRenderer&& other) noexcept;
        UiRenderer(const UiRenderer&) = delete;
        UiRenderer& operator=(const UiRenderer&) = delete;
        ~UiRenderer();

        // Which atlas slot holds which GUI.rxx sprite number and which flag frame.
        [[nodiscard]] const UiAtlasMap& atlas() const noexcept;

        // Replaces the glyph pages of all fonts; a page with inconsistent dimensions draws nothing.
        void setFontPages(std::span<const UiFontPageImage> pages);

        // The pixels per logical pixel the list is rasterised at for a UI scale `percent`: the whole factor
        // at 100, 200, ... (drawn straight into the framebuffer), 1 at every other scale (the 1x offscreen
        // pass). An image of logical size * this maps 1:1 onto the pixels the list is rasterised at.
        [[nodiscard]] static constexpr std::int32_t rasterFactor(std::int32_t percent) noexcept {
            return percent >= 100 && percent % 100 == 0 ? percent / 100 : 1;
        }

        // Replaces the dynamic image UiImage commands draw: `rgba` holds width * height pixels, row-major,
        // straight alpha. The texture is reallocated only when the size changes; a call with the same size is
        // a plain upload. Empty or inconsistent input removes the image.
        void setDynamicImage(std::int32_t width, std::int32_t height, std::span<const std::uint8_t> rgba);

        // Draws `list` over the framebuffer of `framebuffer` pixels: sets the viewport to the whole buffer
        // and leaves blending and scissoring off. The scissor stack must be balanced
        // (UiDrawList::scissorDepth() == 0). The list's pixels are logical: each covers `percent` / 100
        // framebuffer pixels. A whole multiple of 100 samples the atlas by texel straight into the
        // framebuffer, each logical pixel a square block. Any other scale draws the list one to one into an
        // offscreen texture of the logical size, which a sharp-bilinear pass upscales onto the framebuffer
        // (texel interiors stay flat, the blend zone at a texel border is about one framebuffer pixel),
        // alpha-blended over what is there. The interface is anchored at the top left; any strip the logical
        // size leaves over on the right and bottom stays untouched.
        void draw(const UiDrawList& list, Viewport framebuffer, std::int32_t percent = 100) const;

    private:
        struct Impl;
        explicit UiRenderer(std::unique_ptr<Impl> impl) noexcept;

        std::unique_ptr<Impl> m_impl;
    };

    struct UiRendererCreateResult {
        std::optional<UiRenderer> renderer;
        std::string error;

        [[nodiscard]] bool ok() const noexcept { return renderer.has_value(); }
    };

}
