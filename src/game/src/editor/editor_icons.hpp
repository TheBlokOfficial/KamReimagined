#pragma once

#include <kr/core/logger.hpp>
#include <kr/data/rxx_file.hpp>
#include <kr/ui/widgets.hpp>

#include <cstdint>
#include <filesystem>
#include <vector>

namespace kr::game {

    // The editor's own icons, monochrome pictures of the project's.
    enum class EditorIcon : std::uint8_t {
        Terrain,
        Town,
        Players,
        Menu,
        Kind,
        Height,
        Deposit,
        Tree,
        Object,
        Undo,
        Redo,
        Layers,
        Problems,
        Try,
        Circle,
        Square,
        Plus,
        Count
    };

    // Reads every icon from `<ownDataDir>/ui/icons/`, in EditorIcon's order, coloured as a match's tab icons
    // are: near white over a dark drop shadow one pixel down and right. Each picture has a transparent row
    // above and column left of the drawing, so centring the picture centres the drawing without the shadow.
    // A file that cannot be read gives a blank picture and a warning on `log`.
    [[nodiscard]] std::vector<data::RxxSprite> loadEditorIcons(const std::filesystem::path& ownDataDir,
                                                               core::Logger& log);

    // The icon as a sprite of a tree whose atlas holds loadEditorIcons() after the terrain kinds' pictures.
    [[nodiscard]] render::UiSpriteId editorIcon(const ui::UiTree& tree, EditorIcon icon) noexcept;

}
