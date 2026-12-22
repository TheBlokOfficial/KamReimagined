#pragma once

#include <kr/data/rxx_file.hpp>
#include <kr/render/ui_draw_list.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace kr::render {

    // The UI atlas holds GUI.rxx and the five flag frames of Houses_a.rxx (ADR-0010 pkt 12). Its slots: the
    // GUI.rxx sprites in order (sprite number n is slot n - 1), then the flags, then GUIMain.rxx (the main
    // menu's sprites), then one campaign map image per campaign, then the pictures the program supplies
    // itself.
    inline constexpr std::int32_t kUiFlagFirstSprite = 1159; // Houses_a.rxx number of flag frame 0
    inline constexpr std::int32_t kUiFlagCount = 5;

    class UiAtlasMap {
    public:
        constexpr explicit UiAtlasMap(std::size_t guiSpriteCount, std::size_t guiMainSpriteCount = 0,
                                      std::size_t campaignImageCount = 0,
                                      std::size_t pictureCount = 0) noexcept
            : m_guiCount(guiSpriteCount), m_guiMainCount(guiMainSpriteCount),
              m_campaignCount(campaignImageCount), m_pictureCount(pictureCount) {}

        // Sprite `number` (1-based, as in the Remake's sources) of GUI.rxx; kNoUiSprite outside the archive.
        [[nodiscard]] constexpr UiSpriteId gui(std::int32_t number) const noexcept {
            return number >= 1 && static_cast<std::size_t>(number) <= m_guiCount
                       ? static_cast<UiSpriteId>(number - 1)
                       : kNoUiSprite;
        }
        // Flag frame 0..kUiFlagCount - 1, Houses_a.rxx sprite kUiFlagFirstSprite + frame; kNoUiSprite
        // outside.
        [[nodiscard]] constexpr UiSpriteId flag(std::int32_t frame) const noexcept {
            return frame >= 0 && frame < kUiFlagCount ? static_cast<UiSpriteId>(m_guiCount) + frame
                                                      : kNoUiSprite;
        }
        // Sprite `number` (1-based) of GUIMain.rxx; kNoUiSprite outside the archive.
        [[nodiscard]] constexpr UiSpriteId guiMain(std::int32_t number) const noexcept {
            return number >= 1 && static_cast<std::size_t>(number) <= m_guiMainCount
                       ? static_cast<UiSpriteId>(m_guiCount + kUiFlagCount +
                                                 static_cast<std::size_t>(number) - 1)
                       : kNoUiSprite;
        }
        // Campaign map image `index` (0-based, the order the images were given to UiRenderer::create), the
        // first sprite of that campaign's images.rxx; kNoUiSprite outside.
        [[nodiscard]] constexpr UiSpriteId campaignImage(std::size_t index) const noexcept {
            return index < m_campaignCount
                       ? static_cast<UiSpriteId>(m_guiCount + kUiFlagCount + m_guiMainCount + index)
                       : kNoUiSprite;
        }
        // Picture `index` (0-based, the order the pictures were given to UiRenderer::create); kNoUiSprite
        // outside.
        [[nodiscard]] constexpr UiSpriteId picture(std::size_t index) const noexcept {
            return index < m_pictureCount ? static_cast<UiSpriteId>(m_guiCount + kUiFlagCount +
                                                                    m_guiMainCount + m_campaignCount + index)
                                          : kNoUiSprite;
        }
        [[nodiscard]] constexpr std::size_t slotCount() const noexcept {
            return m_guiCount + kUiFlagCount + m_guiMainCount + m_campaignCount + m_pictureCount;
        }

    private:
        std::size_t m_guiCount;
        std::size_t m_guiMainCount;
        std::size_t m_campaignCount;
        std::size_t m_pictureCount;
    };

    // Houses_a.rxx's flag frames copied out, in frame order, always kUiFlagCount of them: a missing sprite
    // stays an empty slot. They fill the slots after GUI.rxx's, as UiAtlasMap::flag says.
    [[nodiscard]] std::vector<data::RxxSprite> uiFlagSprites(std::span<const data::RxxSprite> houses);

}
