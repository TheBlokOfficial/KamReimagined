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
    // whole framebuffer in physical pixels. Sprites and glyphs are blocks of S x S pixels with nearest
    // sampling; rectangles, lines and quads scale their coordinates and rasterise in screen pixels. Scissors
    // are glScissor rectangles in physical pixels. Needs a current GL context for its whole lifetime.
    class UiRenderer {
    public:
        // The atlas packs `gui` (GUI.rxx) and the flag frames of `houses` (Houses_a.rxx, uiFlagSprites) into
        // RGBA8 pages with team masks, the slots being UiAtlasMap's. Fails when the pages exceed
        // GL_MAX_ARRAY_TEXTURE_LAYERS or the shader does not build. `pageSize` is capped at
        // GL_MAX_TEXTURE_SIZE.
        [[nodiscard]] static UiRendererCreateResult create(std::span<const data::RxxSprite> gui,
                                                           std::span<const data::RxxSprite> houses,
                                                           std::int32_t pageSize = 2048);

        UiRenderer(UiRenderer&& other) noexcept;
        UiRenderer& operator=(UiRenderer&& other) noexcept;
        UiRenderer(const UiRenderer&) = delete;
        UiRenderer& operator=(const UiRenderer&) = delete;
        ~UiRenderer();

        // Which atlas slot holds which GUI.rxx sprite number and which flag frame.
        [[nodiscard]] const UiAtlasMap& atlas() const noexcept;

        // Replaces the glyph pages of all fonts; a page with inconsistent dimensions draws nothing.
        void setFontPages(std::span<const UiFontPageImage> pages);

        // Draws `list` over the framebuffer of `framebuffer` pixels with UI scale `scale` (>= 1): sets the
        // viewport to the whole buffer and leaves blending and scissoring off. The scissor stack must be
        // balanced (UiDrawList::scissorDepth() == 0).
        void draw(const UiDrawList& list, Viewport framebuffer, std::int32_t scale) const;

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
