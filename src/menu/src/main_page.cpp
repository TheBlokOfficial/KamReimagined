#include <kr/core/version.hpp>
#include <kr/data/own_texts.hpp>
#include <kr/menu/main_page.hpp>
#include <kr/ui/panel_kit.hpp>

#include <string>
#include <utility>

namespace kr::menu {

    namespace {

        struct ButtonSpec {
            std::uint32_t text; // TX id
            int y;              // in the button column
            bool enabled;
        };

        // Replays and Credits are shown disabled, and so is Map Editor outside developer mode.
        constexpr std::array<ButtonSpec, 7> kButtons{{{284, 0, true},
                                                      {234, 40, false},
                                                      {285, 80, false},
                                                      {625, 120, false},
                                                      {235, 160, true},
                                                      {236, 200, false},
                                                      {237, 290, true}}};
        constexpr int kButtonX = 337;
        constexpr int kButtonTop = 340;
        constexpr int kButtonWidth = 350;
        constexpr int kButtonHeight = 30;

        // The two side decorations are drawn 1.3 times their own size.
        ui::Box stretched(const ui::UiTree& tree, int sprite, int x, int y) {
            const ui::SpriteSize size = tree.assets().spriteSize(tree.guiMain(sprite));
            return {x, y, size.width * 13 / 10, size.height * 13 / 10};
        }

    }

    ui::ControlId addFramedPage(ui::UiTree& tree) {
        const ui::ControlId page = ui::addPage(tree, {0, 0, kPageWidth, kPageHeight});
        const ui::ControlId frame = ui::addIcon(tree, {-18, -18, 1071, 822}, page);
        tree.control(frame).sprite = tree.guiMain(18);
        return page;
    }

    ui::ControlId addHelmetDecor(ui::UiTree& tree, ui::ControlId page) {
        return tree.addImage(stretched(tree, 6, 705, 220), tree.guiMain(6), page);
    }

    void addPageDecor(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts) {
        const ui::SpriteSize logo = tree.assets().spriteSize(tree.guiMain(4));
        tree.addImage({300, 120, logo.width, logo.height}, tree.guiMain(4), page);
        const ui::ControlId knight = tree.addImage(stretched(tree, 5, 50, 220), tree.guiMain(5), page);
        tree.control(knight).anchors = {true, true, true, true};
        tree.control(addHelmetDecor(tree, page)).anchors = {true, true, true, true};
        // Our own text: the "Remake" of Remake's page (deviation 51).
        tree.addLabel({512 - 200, 300, 400, 20}, texts.text(data::kTextReimagined), ui::FontId::Metal, page,
                      ui::TextAlign::Center);
    }

    MainPage::MainPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                       const data::AreaAccess& access, bool developerMode) {
        addPageDecor(tree, page, texts);
        for (std::size_t i = 0; i < kButtonCount; ++i) {
            const ButtonSpec& spec = kButtons[i];
            const ui::ControlId button = tree.addMenuButton(
                {kButtonX, kButtonTop + spec.y, kButtonWidth, kButtonHeight}, texts.text(spec.text), page);
            // Single Player is the door to the areas behind it, Multiplayer follows its own maturity.
            tree.control(button).enabled =
                i == 0 ? access.anySinglePlayer()
                       : (i == 1 ? access.multiplayer : (i == 2 ? developerMode : spec.enabled));
            if (i == 0) {
                m_single = button;
            } else if (i == 1) {
                m_multiplayer = button;
            } else if (i == 2) {
                m_editor = button;
            } else if (i == 4) {
                m_options = button;
            } else if (i == kButtonCount - 1) {
                m_exit = button;
            }
        }
        m_version = tree.addLabel({8, 8, 400, 20}, core::versionLabel(), ui::FontId::Antiqua);
    }

    MainAction MainPage::update(const ui::UiUpdate& update) const {
        for (const ui::UiClick& click : update.clicks) {
            if (click.button != platform::MouseButton::Left) {
                continue;
            }
            if (click.control == m_single) {
                return MainAction::SinglePlayer;
            }
            if (click.control == m_multiplayer) {
                return MainAction::Multiplayer;
            }
            if (click.control == m_editor) {
                return MainAction::MapEditor;
            }
            if (click.control == m_options) {
                return MainAction::Options;
            }
            if (click.control == m_exit) {
                return MainAction::Quit;
            }
        }
        return MainAction::None;
    }

}
