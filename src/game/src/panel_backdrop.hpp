#pragma once

#include <kr/game/panel_layout.hpp>
#include <kr/ui/widgets.hpp>

#include <algorithm>
#include <cstdint>

namespace kr::game {

    // The stone of the side panel and its minimap, which the match and the map editor share.
    struct PanelBackdrop {
        ui::ControlId top = ui::kNoControl;    // the stone around the minimap
        ui::ControlId swords = ui::kNoControl; // the sword sockets between the minimap and the tabs
        ui::ControlId bottom = ui::kNoControl; // the stone from the tab row down
        ui::ControlId minimap = ui::kNoControl;
    };

    // Adds the controls to `tree` as roots, so whatever is added later draws over them.
    [[nodiscard]] inline PanelBackdrop addPanelBackdrop(ui::UiTree& tree) {
        PanelBackdrop backdrop;
        // The lower stone covers the sword sockets when the window is too short to show them.
        backdrop.top = tree.addImage({0, 0, kPanelWidth, kSidebarSwordsY}, tree.gui(kSidebarTopSprite));
        backdrop.swords =
            tree.addImage({0, kSidebarSwordsY, kPanelWidth, 168}, tree.gui(kSidebarSwordsSprite));
        backdrop.bottom = tree.addImage({}, tree.gui(kSidebarBottomSprite));
        ui::Control& bottom = tree.control(backdrop.bottom);
        bottom.tileY = true;
        bottom.anchors.right = true; // both anchors on the untiled axis tile it across the panel's width
        backdrop.minimap = tree.addMinimap({kMinimapX, kMinimapY, kMinimapSize, kMinimapSize});
        return backdrop;
    }

    // Fits the stone to a window `windowHeight` logical pixels tall, with or without the sword sockets.
    inline void placePanelBackdrop(ui::UiTree& tree, const PanelBackdrop& backdrop, std::int32_t windowHeight,
                                   bool swords) {
        const std::int32_t top = panelControlsTop(swords ? kSwordsMinHeight : 0);
        tree.control(backdrop.swords).visible = swords;
        ui::Control& bottom = tree.control(backdrop.bottom);
        bottom.box = {0, top, kPanelWidth, std::max(windowHeight - top, 0)};
        bottom.visible = windowHeight > top;
    }

    // As above, with the sword sockets wherever the window is tall enough for the match's panel.
    inline void placePanelBackdrop(ui::UiTree& tree, const PanelBackdrop& backdrop,
                                   std::int32_t windowHeight) {
        placePanelBackdrop(tree, backdrop, windowHeight, panelShowsSwords(windowHeight));
    }

}
