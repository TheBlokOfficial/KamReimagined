#include "editor_screen.hpp"

#include <kr/ui/panel_kit.hpp>

#include <glad/gl.h>

#include <algorithm>

namespace kr::game {

    namespace {

        constexpr int kLoadingText = 314;

    }

    EditorScreen::EditorScreen(platform::Window& window, GameUi& ui, menu::EditorSource source)
        : m_window(window), m_ui(ui), m_tree(ui.assets()), m_mapPath(source.mapPath) {
        const data::LocalizedTexts& texts = ui.texts();
        m_background = m_tree.addImage({}, m_tree.guiMain(17)); // first, so the page draws over it
        m_tree.control(m_background).tileX = true;
        m_tree.control(m_background).tileY = true;
        m_page = menu::addFramedPage(m_tree);
        m_tree.control(m_page).visible = true; // a page starts hidden, and this screen has only the one
        m_title = m_tree.addLabel({0, 20, menu::kPageWidth, 20}, texts.text(285), ui::FontId::Outline, m_page,
                                  ui::TextAlign::Center);
        const std::string name = source.mapPath.empty()
                                     ? std::to_string(source.width) + " x " + std::to_string(source.height)
                                     : source.mapPath.stem().string();
        m_sourceName =
            m_tree.addLabel({212, 60, 600, 20}, name, ui::FontId::Metal, m_page, ui::TextAlign::Center);
        m_play = m_tree.addMenuButton({402, 400, 220, 30}, texts.text(1076), m_page);
        m_tree.control(m_play).enabled = !m_mapPath.empty();
        m_quit = m_tree.addMenuButton({402, 440, 220, 30}, texts.text(117), m_page);
        m_loading =
            m_tree.addLabel({212, 354, 600, 20}, {}, ui::FontId::Outline, m_page, ui::TextAlign::Center);
        m_errorHeader = m_tree.addLabel({212, 364, 600, 20}, texts.text(315), ui::FontId::Outline, m_page,
                                        ui::TextAlign::Center);
        m_errorText =
            m_tree.addLabel({8, 394, 1008, 200}, {}, ui::FontId::Grey, m_page, ui::TextAlign::Center);
        m_tree.control(m_errorText).wrap = true;
        m_errorBack = m_tree.addMenuButton({100, 630, 224, 30}, texts.text(232), m_page);
        show(View::Editing);
    }

    void EditorScreen::onEnter() {
        show(View::Editing);
    }

    void EditorScreen::showLoading(const std::string& title) {
        m_tree.control(m_loading).text = title.empty() ? m_ui.texts().text(kLoadingText) : title;
        show(View::Loading);
    }

    void EditorScreen::showLaunchError(const std::string& text) {
        m_tree.control(m_errorText).text = text;
        show(View::Error);
    }

    void EditorScreen::show(View view) {
        m_view = view;
        for (const ui::ControlId id : {m_title, m_sourceName, m_play, m_quit}) {
            m_tree.control(id).visible = view == View::Editing;
        }
        m_tree.control(m_loading).visible = view == View::Loading;
        for (const ui::ControlId id : {m_errorHeader, m_errorText, m_errorBack}) {
            m_tree.control(id).visible = view == View::Error;
        }
    }

    // Never scaled: the page keeps its size and is centred, clipped to the window's height.
    void EditorScreen::place(platform::FramebufferSize logical) {
        ui::placeCentredTiling(m_tree, m_background, logical.width, logical.height);
        const int height = std::min(logical.height, menu::kPageHeight);
        m_tree.control(m_page).box.height = height;
        ui::placePage(m_tree, m_page, (logical.width - menu::kPageWidth) / 2, (logical.height - height) / 2);
    }

    Transition EditorScreen::frame() {
        m_window.pollEvents();
        const platform::FramebufferSize size = m_window.framebufferSize();
        // before the cursor: a change rebuilds it
        const int scale = m_ui.frameScale(size);
        m_ui.showCursor(m_window, CursorKind::Default);
        m_tree.setPointerScale(scale);
        place({size.width * 100 / scale, size.height * 100 / scale});
        const ui::UiUpdate update = m_tree.update(m_window.input());
        if (update.clickSound != ui::ClickSound::None) {
            m_clickSound = update.clickSound;
        }
        const bool escape = m_window.input().wasPressed(platform::Key::Escape);
        bool quit = escape && m_view == View::Editing;
        bool back = escape && m_view == View::Error;
        bool play = false;
        for (const ui::UiClick& click : update.clicks) {
            if (click.button == platform::MouseButton::Left) {
                play = play || click.control == m_play;
                quit = quit || click.control == m_quit;
                back = back || click.control == m_errorBack;
            }
        }
        if (quit) {
            return Transition::closeEditor();
        }
        if (play) {
            content::MatchRequest request;
            request.mapPath = m_mapPath;
            request.dynamicFog = true; // a test game starts as a single map does from the menu
            return Transition::playMap(std::move(request));
        }
        if (back) {
            show(View::Editing);
        }
        glViewport(0, 0, size.width, size.height);
        glClearColor(0.0F, 0.0F, 0.0F, 1.0F);
        glClear(GL_COLOR_BUFFER_BIT);
        if (size.width > 0 && size.height > 0) {
            m_ui.drawTree(m_tree, {size.width, size.height});
        }
        m_window.swapBuffers();
        return Transition::none();
    }

}
