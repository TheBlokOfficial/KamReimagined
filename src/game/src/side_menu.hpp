#pragma once

#include <kr/data/localized_texts.hpp>
#include <kr/game/panel_ui.hpp>
#include <kr/ui/panel_kit.hpp>
#include <kr/ui/widgets.hpp>

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace kr::game {

    // The side panel's menu page, the same for a match and the editor.
    struct SideMenu {
        std::vector<ui::ControlId> buttons{}; // those above the gap, top to bottom
        ui::ControlId leave = ui::kNoControl;
        ui::ControlId timeValue = ui::kNoControl; // kNoControl without the game time
        ui::ControlId mapLabel = ui::kNoControl;
        ui::ControlId mapName = ui::kNoControl;
        ui::ControlId trackLabel = ui::kNoControl;
        ui::ControlId trackTitle = ui::kNoControl;
        ui::ControlId trackPrevious = ui::kNoControl;
        ui::ControlId trackNext = ui::kNoControl;
        int height = 0; // from the page's top to the end of the music player
    };

    // Adds under `parent`, at coordinates from the top left corner of a menu page: a button per id of
    // `captions`, the button that leaves set apart under them, the game time when `gameTime`, the map's
    // name and the music player. The values start empty.
    [[nodiscard]] inline SideMenu addSideMenu(ui::UiTree& tree, ui::ControlId parent,
                                              const data::LocalizedTexts& texts,
                                              std::span<const std::uint32_t> captions, std::uint32_t leave,
                                              bool gameTime) {
        const auto addButton = [&](int y, std::uint32_t text) {
            return tree.addGameButton({0, y, kMenuPageWidth, kMenuButtonHeight}, texts.text(text), parent);
        };
        const auto addLine = [&](int y, ui::FontId font, std::string text) {
            return tree.addLabel({0, y, kMenuPageWidth, ui::kSidePageLabelHeight}, std::move(text), font,
                                 parent, ui::TextAlign::Center);
        };
        SideMenu menu;
        int y = ui::kSidePageTop;
        for (const std::uint32_t caption : captions) {
            menu.buttons.push_back(addButton(y, caption));
            y += ui::kSidePageButtonStep;
        }
        y += kMenuQuitGap - ui::kSidePageGap;
        menu.leave = addButton(y, leave);
        y += kMenuButtonHeight + ui::kSidePageGap;
        // A name under its heading; the next block follows after the shared gap.
        const auto addBlock = [&](std::uint32_t heading, ui::ControlId& label) {
            label = addLine(y, ui::FontId::Outline, texts.text(heading));
            const ui::ControlId value = addLine(y + ui::kSidePageLabelStep, ui::FontId::Grey, {});
            y += ui::kSidePageLabelStep + ui::kSidePageLabelHeight + ui::kSidePageGap;
            return value;
        };
        if (gameTime) {
            ui::ControlId label = ui::kNoControl;
            menu.timeValue = addBlock(kMenuGameTimeText, label);
        }
        menu.mapName = addBlock(kMenuMapText, menu.mapLabel);
        // The music player: title, then the track name between the stone arrows.
        menu.trackLabel = addLine(y, ui::FontId::Outline, texts.text(kMenuTrackText));
        const int rowY = y + ui::kSidePageLabelStep;
        menu.trackTitle = tree.addLabel({kMenuTrackArrowWidth + 3, rowY + 6,
                                         kMenuPageWidth - 2 * (kMenuTrackArrowWidth + 3), kMenuButtonHeight},
                                        "-", ui::FontId::Grey, parent, ui::TextAlign::Center);
        tree.control(menu.trackTitle).wrap = true;
        menu.trackPrevious =
            tree.addGameButton({0, rowY, kMenuTrackArrowWidth, kMenuButtonHeight}, "<", parent);
        menu.trackNext = tree.addGameButton(
            {kMenuPageWidth - kMenuTrackArrowWidth, rowY, kMenuTrackArrowWidth, kMenuButtonHeight}, ">",
            parent);
        tree.control(menu.trackPrevious).hint = texts.text(kMenuTrackPreviousHintText);
        tree.control(menu.trackNext).hint = texts.text(kMenuTrackNextHintText);
        menu.height = rowY + kMenuButtonHeight;
        return menu;
    }

    // Shows the name of the track playing; an empty one means there is no music to step through.
    inline void showTrackTitle(ui::UiTree& tree, const SideMenu& menu, const std::string& title) {
        const std::string shown = title.empty() ? "-" : title;
        if (tree.control(menu.trackTitle).text != shown) {
            tree.control(menu.trackTitle).text = shown;
        }
        for (const ui::ControlId id : {menu.trackTitle, menu.trackPrevious, menu.trackNext}) {
            tree.control(id).enabled = !title.empty();
        }
    }

}
