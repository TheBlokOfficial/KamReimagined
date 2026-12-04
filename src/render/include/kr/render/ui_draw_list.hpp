#pragma once

#include <kr/data/color.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <variant>
#include <vector>

namespace kr::render {

    // What the UI wants on screen in one frame, as plain data the `ui` module fills and UiRenderer draws; it
    // knows nothing of GL (ADR-0010 pkt 1). Coordinates are framebuffer pixels, y down, from the top-left
    // corner of the frame (the UI is 1:1, ADR-0010). Commands draw in list order.

    // Straight-alpha colour, channels 0..1.
    struct UiColor {
        float r = 1.0F;
        float g = 1.0F;
        float b = 1.0F;
        float a = 1.0F;

        friend bool operator==(const UiColor&, const UiColor&) = default;
    };

    enum class UiBlend : std::uint8_t {
        Alpha, // source over destination
        // The bright edge of a bevel: destination * (1 + colour.rgb), colour.a ignored; GL (DST_COLOR, ONE)
        // (gui-widgets.md 1.3). A bevel's edge colour is 0.75 * edgeAlpha on each channel.
        Bevel,
    };

    // Sprite of the UI atlas, see UiAtlasMap (ui_atlas.hpp).
    using UiSpriteId = std::uint32_t;
    inline constexpr UiSpriteId kNoUiSprite = 0xFFFF'FFFFU;

    // A rectangle of a sprite's texels, (u0, v0) top-left inclusive to (u1, v1) exclusive, in sprite texels
    // from the sprite's own top-left corner. It may reach past the sprite: the texels outside clamp to the
    // sprite's edge texels (gui-widgets.md 1.1, a button background shows a part of its sprite).
    struct UiTexelRect {
        float u0 = 0.0F;
        float v0 = 0.0F;
        float u1 = 0.0F;
        float v1 = 0.0F;

        friend bool operator==(const UiTexelRect&, const UiTexelRect&) = default;
    };

    // `sprite` at (x, y), nearest-sampled. Not `tiled`: `source` (the whole sprite when empty) is stretched
    // to drawWidth x drawHeight, 0 meaning the size of the source in texels, so the default is the native
    // size and one texel is one pixel. With `tiled` the rectangle width x height is filled with native-size
    // copies from its top-left corner and clipped at its edges; source, drawWidth and drawHeight are
    // ignored. Sampling never leaves the sprite's own rectangle of the atlas page.
    struct UiSprite {
        UiSpriteId sprite = kNoUiSprite;
        std::int32_t x = 0;
        std::int32_t y = 0;
        std::int32_t drawWidth = 0;
        std::int32_t drawHeight = 0;
        std::optional<UiTexelRect> source;
        bool tiled = false;
        std::int32_t width = 0;
        std::int32_t height = 0;
        // Added on top of the sprite: lightness * colour of the sprite (gui-widgets.md 2); hover adds 0.4 to
        // an image's lightness. Precondition: >= 0. A dimmed image is `enabled` = false (Remake's
        // (SRC_ALPHA, ZERO) darkening is not needed).
        float lightness = 0.0F;
        // false: a third of the brightness (a disabled image), and of the team colour.
        bool enabled = true;
        // Paints the sprite's team mask with this colour (a player's flag); sprites without a mask ignore it.
        std::optional<data::Rgb8> teamColor;

        friend bool operator==(const UiSprite&, const UiSprite&) = default;
    };

    // How a glyph's texel and colour combine (ADR-0010 pkt 7).
    enum class UiGlyphMode : std::uint8_t {
        Mask,     // the colour with the texel's alpha: fonts `game` and `mini`
        Multiply, // the texel times the colour: the other fonts
    };

    // One character: a texel rectangle of a font page (an index in UiRenderer::setFontPages) drawn with its
    // top-left corner at (x, y), each texel one pixel.
    struct UiGlyph {
        std::uint32_t page = 0;
        std::int32_t srcX = 0;
        std::int32_t srcY = 0;
        std::int32_t srcWidth = 0;
        std::int32_t srcHeight = 0;
        std::int32_t x = 0;
        std::int32_t y = 0;
        UiColor color;
        UiGlyphMode mode = UiGlyphMode::Mask;

        friend bool operator==(const UiGlyph&, const UiGlyph&) = default;
    };

    struct UiRect {
        std::int32_t x = 0;
        std::int32_t y = 0;
        std::int32_t width = 0;
        std::int32_t height = 0;
        UiColor color;
        UiBlend blend = UiBlend::Alpha;

        friend bool operator==(const UiRect&, const UiRect&) = default;
    };

    // A line one pixel thick: the row (horizontal) or column (vertical) of point (x0, y0), running between
    // the two ends given in either order, the larger one exclusive. Axis-aligned only (bevel edges): other
    // lines draw nothing.
    struct UiLine {
        std::int32_t x0 = 0;
        std::int32_t y0 = 0;
        std::int32_t x1 = 0;
        std::int32_t y1 = 0;
        UiColor color;
        UiBlend blend = UiBlend::Alpha;

        friend bool operator==(const UiLine&, const UiLine&) = default;
    };

    // A convex quadrilateral (the chamfered edges of a 3D button) with corners in order around it.
    struct UiPoint {
        std::int32_t x = 0;
        std::int32_t y = 0;

        friend bool operator==(const UiPoint&, const UiPoint&) = default;
    };
    struct UiQuad {
        std::array<UiPoint, 4> corners{};
        UiColor color;
        UiBlend blend = UiBlend::Alpha;

        friend bool operator==(const UiQuad&, const UiQuad&) = default;
    };

    // Clips later commands to the intersection of this rectangle with the enclosing scissor.
    struct UiPushScissor {
        std::int32_t x = 0;
        std::int32_t y = 0;
        std::int32_t width = 0;
        std::int32_t height = 0;

        friend bool operator==(const UiPushScissor&, const UiPushScissor&) = default;
    };
    struct UiPopScissor {
        friend bool operator==(const UiPopScissor&, const UiPopScissor&) = default;
    };

    // The renderer's dynamic image (UiRenderer::setDynamicImage) stretched over a logical rectangle, nearest
    // sampled, straight alpha. Draws nothing while no image is set.
    struct UiImage {
        std::int32_t x = 0;
        std::int32_t y = 0;
        std::int32_t width = 0;
        std::int32_t height = 0;

        friend bool operator==(const UiImage&, const UiImage&) = default;
    };

    using UiCommand =
        std::variant<UiRect, UiSprite, UiGlyph, UiLine, UiQuad, UiPushScissor, UiPopScissor, UiImage>;

    class UiDrawList {
    public:
        void clear() noexcept;

        void fillRect(const UiRect& rect);
        void sprite(const UiSprite& sprite);
        void glyph(const UiGlyph& glyph);
        void line(const UiLine& line);
        void quad(const UiQuad& quad);
        void image(const UiImage& image);
        // Every push needs its pop before the list is drawn.
        void pushScissor(std::int32_t x, std::int32_t y, std::int32_t width, std::int32_t height);
        // Precondition: scissorDepth() > 0.
        void popScissor();

        [[nodiscard]] std::span<const UiCommand> commands() const noexcept { return m_commands; }
        [[nodiscard]] std::size_t scissorDepth() const noexcept { return m_scissorDepth; }

    private:
        std::vector<UiCommand> m_commands;
        std::size_t m_scissorDepth = 0;
    };

}
