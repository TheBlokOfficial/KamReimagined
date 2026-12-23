#pragma once

#include <kr/core/logger.hpp>
#include <kr/data/rxx_file.hpp>
#include <kr/ui/widgets.hpp>

#include <cstdint>
#include <filesystem>
#include <vector>

namespace kr::game {

    // The editor's own icons, monochrome pictures of the project's, where the original has none.
    enum class EditorIcon : std::uint8_t { Plus, Count };

    // Reads every icon from `<ownDataDir>/ui/icons/`, in EditorIcon's order, coloured as a match's tab icons
    // are: near white over a dark drop shadow one pixel down and right. Each picture has a transparent row
    // above and column left of the drawing, so centring the picture centres the drawing without the shadow.
    // A file that cannot be read gives a blank picture and a warning on `log`.
    [[nodiscard]] std::vector<data::RxxSprite> loadEditorIcons(const std::filesystem::path& ownDataDir,
                                                               core::Logger& log);

    // The icon as a sprite of a tree whose atlas holds loadEditorIcons() after the terrain kinds' pictures.
    [[nodiscard]] render::UiSpriteId editorIcon(const ui::UiTree& tree, EditorIcon icon) noexcept;

    // The side of the square picture of a map object, and how many there are.
    inline constexpr int kObjectPictureSize = 32;
    inline constexpr std::size_t kObjectPictureCount = 256;

    // The picture of map object `object` as a sprite of a tree whose atlas holds kObjectPictureCount such
    // pictures after the icons.
    [[nodiscard]] render::UiSpriteId objectPicture(const ui::UiTree& tree, std::uint8_t object) noexcept;

    // `sprite` centred on a clear square of side kObjectPictureSize. A larger one is shrunk to fit, keeping
    // its proportions; a smaller one is not enlarged. With `scaleSide`, the longer side of another sprite
    // in pixels, `sprite` is shrunk as much as that one would be, if that is more, so the two keep their
    // sizes relative to each other.
    [[nodiscard]] data::RxxSprite fitObjectPicture(const data::RxxSprite& sprite, int scaleSide = 0);

}
