#pragma once

#include "../map_view.hpp"
#include "map_tool.hpp"

#include <kr/data/settings.hpp>
#include <kr/game/camera.hpp>
#include <kr/game/panel_layout.hpp>
#include <kr/game/panel_ui.hpp>
#include <kr/platform/window.hpp>
#include <kr/ui/panel_kit.hpp>
#include <kr/ui/widgets.hpp>

#include <cstdint>
#include <string>

namespace kr::game {

    // One frame of the editor, for the parts of the column that are not pages: they need more than a page.
    struct EditorFrame {
        ui::UiTree& tree;
        const ui::UiUpdate& update;
        const platform::Input& input; // without keys while a page has the keyboard
        EditorSession& session;
        Camera& camera;
        MapRect map;                       // framebuffer pixels
        platform::FramebufferSize logical; // the window in UI pixels
        int uiScale;                       // percent
        std::int64_t nowNs;
        const platform::Input& keys; // with the keys a focused text field takes
        const CameraMap& cameraMap;  // the bounds `camera` is clamped to
        std::uint64_t mapChanges;    // rises whenever the shown map changes
    };

    // What a page asks of the editor's screen.
    struct EditorRequest {
        enum class Kind : std::uint8_t {
            Try,     // play the map
            Quit,    // leave the editor
            Save,    // write the map: under `name`, or where it came from when `name` is empty
            AskName, // ask for the name to save under
            Settings // show the game's settings form
        };
        Kind kind = Kind::Quit;
        std::string name = {};
    };

    // The tabs' top in panel pixels, without the logo under the minimap. It leaves room over the tabs for
    // the most players the editor can add, so no control moves when a player is added or removed.
    inline constexpr int kTabsTop = 267;
    // What the logo adds above the tabs and everything below the minimap: the match's stone starts that
    // much lower under it.
    inline constexpr int kLogoHeight = panelControlsTop(kSwordsMinHeight) - panelControlsTop(0);
    // Under the foot's row: what the frame of a match's pages leaves in the lowest window.
    inline constexpr int kFootMargin = data::kMinWindowHeight - (panelControlsTop(data::kMinWindowHeight) +
                                                                 kGroupPageOffsetY + ui::kSidePageHeight);
    // What the column's foot takes from the window's bottom; a page stays above it.
    inline constexpr int kFootHeight = kTabHeight + kFootMargin;

    // The column's head under the player rows, as steps down from the tabs' top. A page with sub-tabs has
    // their row close under the tabs, then its title, nearer the content it names than the sub-tabs. A
    // page without them has its title under the tabs.
    inline constexpr int kSubTabStep = 40;
    inline constexpr int kSubTabTitleStep = 82;
    inline constexpr int kContentStep = 104;
    inline constexpr int kPlainTitleStep = 44;
    inline constexpr int kPlainContentStep = 68;
    // Smaller than the tabs, so the two rows do not read as equals, and in their proportions. The columns
    // are those of the build grid: five fill the page's width.
    inline constexpr int kSubTabWidth = ui::kSidePageIconSize;
    inline constexpr int kSubTabHeight = 28;

    // The box, from the page's top left corner, of sub-tab `index` (from 0, at most 4) on a page whose
    // content starts at kContentStep. A shorter row stays at the left.
    [[nodiscard]] constexpr ui::Box subTabBox(int index) noexcept {
        return {index * ui::kSidePageIconStepX, kSubTabStep - kContentStep, kSubTabWidth, kSubTabHeight};
    }

    // One page of the side panel. It makes its controls under root(), which the column shows while the page
    // is the shown one, at coordinates from the page's top left corner.
    class EditorPage {
    public:
        explicit EditorPage(ui::UiTree& tree)
            : m_root(ui::addSidePage(tree, {0, 0, ui::kSidePageWidth, ui::kSidePageHeight})) {}
        EditorPage(const EditorPage&) = delete;
        EditorPage& operator=(const EditorPage&) = delete;
        EditorPage(EditorPage&&) = delete;
        EditorPage& operator=(EditorPage&&) = delete;
        virtual ~EditorPage() = default;

        [[nodiscard]] ui::ControlId root() const noexcept { return m_root; }
        virtual void place(ui::UiTree& tree, int x, int y) { ui::placePage(tree, m_root, x, y); }
        // Where root() goes, below the tabs' top.
        [[nodiscard]] virtual int contentStep() const noexcept { return kPlainContentStep; }
        // How far below root() the page draws at most, in panel pixels. The window height from which the
        // column shows its logo comes from the tallest page.
        [[nodiscard]] virtual int bodyHeight() const noexcept { return 0; }
        // The clicks and keys of a frame, while the page is shown.
        virtual void handle(const ui::UiUpdate&, const platform::Input&, EditorSession&) {}
        // Brings the controls up to date, while the page is shown.
        virtual void refresh(ui::UiTree&, const EditorSession&) {}
        // The tool that works while this page is shown; null: a left click on the map selects.
        [[nodiscard]] virtual MapTool* tool() noexcept { return nullptr; }
        // Esc: lets go of the page's tool; false when there was nothing to let go of.
        virtual bool escape() { return false; }
        // True while a text field of the page has the keyboard, which silences the editor's keys.
        [[nodiscard]] virtual bool textFocus(const ui::UiTree&) const { return false; }

    protected:
        // The page's title line above its content; call once contentStep() is that of the finished class.
        ui::ControlId addTitle(ui::UiTree& tree, std::string text) {
            const int step = contentStep() == kContentStep ? kSubTabTitleStep : kPlainTitleStep;
            return tree.addLabel({0, step - contentStep(), ui::kSidePageWidth, ui::kSidePageTitleHeight},
                                 std::move(text), ui::FontId::Outline, m_root, ui::TextAlign::Center);
        }

    private:
        ui::ControlId m_root;
    };

    // A page without a tab: while open it takes the place of the tab's page.
    class TablessPage : public EditorPage {
    public:
        using EditorPage::EditorPage;
        [[nodiscard]] virtual bool isOpen() const noexcept = 0;
        virtual void close() noexcept = 0;
    };

}
