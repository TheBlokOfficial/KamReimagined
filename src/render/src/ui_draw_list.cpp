#include <kr/render/ui_draw_list.hpp>

#include <cassert>

namespace kr::render {

    void UiDrawList::clear() noexcept {
        m_commands.clear(); // keeps the capacity for the next frame
        m_scissorDepth = 0;
    }

    void UiDrawList::fillRect(const UiRect& rect) {
        m_commands.emplace_back(rect);
    }

    void UiDrawList::sprite(const UiSprite& sprite) {
        assert(sprite.lightness >= 0.0F && "a sprite's lightness only brightens");
        m_commands.emplace_back(sprite);
    }

    void UiDrawList::glyph(const UiGlyph& glyph) {
        m_commands.emplace_back(glyph);
    }

    void UiDrawList::line(const UiLine& line) {
        m_commands.emplace_back(line);
    }

    void UiDrawList::quad(const UiQuad& quad) {
        m_commands.emplace_back(quad);
    }

    void UiDrawList::image(const UiImage& image) {
        m_commands.emplace_back(image);
    }

    void UiDrawList::pushScissor(std::int32_t x, std::int32_t y, std::int32_t width, std::int32_t height) {
        m_commands.emplace_back(UiPushScissor{x, y, width, height});
        ++m_scissorDepth;
    }

    void UiDrawList::popScissor() {
        assert(m_scissorDepth > 0 && "popScissor without pushScissor");
        m_commands.emplace_back(UiPopScissor{});
        --m_scissorDepth;
    }

}
