#pragma once

#include <kr/data/localized_texts.hpp>
#include <kr/ui/panel_kit.hpp>
#include <kr/ui/widgets.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace kr::ui {

    // The build tab of the side panel (docs/design/economy-g2-build-ui.md 1): the title and image of the
    // selection, its cost, the road/field/wine/erase buttons and the grid of houses. Like the house page it
    // knows only a model; `game` fills it from the world and handles the clicks.

    enum class BuildMode : std::uint8_t { None, Road, Field, Wine, Erase, House };

    // One house button of the grid, in the build menu's order.
    struct BuildEntry {
        std::uint8_t type = 0;     // house type id
        std::string name;          // the house's name (final text)
        std::int32_t icon = 0;     // GUI sprite of the house's logo
        bool available = false;    // false: shown locked, the click is to be ignored
        std::uint8_t woodCost = 0; // shown when the house is selected
        std::uint8_t stoneCost = 0;
    };

    struct BuildPanelModel {
        BuildMode mode = BuildMode::None;
        std::uint8_t house = 0;          // the selected house type id, when mode is House
        std::vector<BuildEntry> entries; // at most kBuildGridSize
        // A number shown on the field and the wine button, such as a growth stage; none shows nothing.
        std::optional<std::uint8_t> fieldNumber = std::nullopt;
        std::optional<std::uint8_t> wineNumber = std::nullopt;
        // Appended to the name in the hint of the field and the wine button (final text).
        std::string fieldNote{};
        std::string wineNote{};
    };

    // What a click on the page asks for.
    struct BuildAction {
        BuildMode mode = BuildMode::None; // Road, Field, Wine, Erase or House
        std::size_t entry = 0;            // index into the model's entries, when mode is House
    };

    inline constexpr std::size_t kBuildGridSize = 28;
    inline constexpr int kBuildPageWidth = kSidePageWidth;
    inline constexpr int kBuildPageHeight = kSidePageHeight;

    // The controls of the page in a UiTree. Holds only control ids, so the tree may be moved.
    class BuildPanel {
    public:
        // An empty page, to be replaced by one built when its place in the tree's draw order comes.
        BuildPanel() = default;
        // Adds the page (hidden) to `tree`, inside `parent` when one is given (see addSidePage).
        explicit BuildPanel(UiTree& tree, ControlId parent = kNoControl);

        // Puts the page's origin at (x, y) of the window, or of its parent.
        void place(UiTree& tree, int x, int y) const;

        // Shows `model`; no model hides the page. Hints of the four modes carry their key (Q W E R) as the
        // army panel's do.
        void apply(UiTree& tree, const data::LocalizedTexts& texts, const BuildPanelModel* model) const;

        // The action of a completed click on one of the page's buttons. A house button answers even while
        // its entry is locked: the caller checks `available` of the model's entry.
        [[nodiscard]] std::optional<BuildAction> actionOf(const UiClick& click) const;

        [[nodiscard]] ControlId page() const noexcept { return m_page; }

    private:
        ControlId m_page = kNoControl;
        ControlId m_title = kNoControl;
        ControlId m_selected = kNoControl;
        ControlId m_woodIcon = kNoControl;
        ControlId m_woodCount = kNoControl;
        ControlId m_stoneIcon = kNoControl;
        ControlId m_stoneCount = kNoControl;
        std::array<ControlId, 4> m_modeButtons{}; // Road, Field, Wine, Erase
        std::array<ControlId, 2> m_modeNumbers{}; // over the Field and Wine buttons
        std::array<ControlId, kBuildGridSize> m_houseButtons{};
    };

}
