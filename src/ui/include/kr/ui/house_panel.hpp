#pragma once

#include <kr/data/color.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/ui/widgets.hpp>

#include <optional>
#include <string>

namespace kr::ui {

    // The house page of the side panel (docs/research/kam-remake/combat-ui-hp-owner.md 2-3): the house name,
    // the owner's flag with the "Owner" hint and the health bar. Like the group page it knows only a model;
    // `game` fills it from the world.

    // What the page shows. The strings are final: `ui` does not resolve them.
    struct HousePanelModel {
        std::string name;
        std::optional<data::Rgb8> teamColor; // the owner's flag colour
        std::string ownerName;               // goes into the flag's hint
        float health = 0.0F;                 // 0..1 of the house's full health
        std::string healthCaption;           // "cur/max" over the bar
    };

    // The controls of the page in a UiTree. Holds only control ids, so the tree may be moved.
    class HousePanel {
    public:
        // An empty page, to be replaced by one built when its place in the tree's draw order comes.
        HousePanel() = default;
        // Adds the page (hidden) to `tree`.
        explicit HousePanel(UiTree& tree);

        // Puts the page's origin at (x, y) of the window.
        void place(UiTree& tree, int x, int y) const;

        // Shows `model` with flag frame `flagFrame` (0..kUiFlagCount - 1); no model hides the page. The
        // flag's hint is TX_PLAYER_FLAG_HINT (1113) with the owner's name in place of its %s.
        void apply(UiTree& tree, const data::LocalizedTexts& texts, const HousePanelModel* model,
                   int flagFrame) const;

        [[nodiscard]] ControlId page() const noexcept { return m_page; }
        [[nodiscard]] ControlId flag() const noexcept { return m_flag; }
        [[nodiscard]] ControlId healthBar() const noexcept { return m_bar; }

    private:
        ControlId m_page = kNoControl;
        ControlId m_flag = kNoControl;
        ControlId m_name = kNoControl;
        ControlId m_bar = kNoControl;
    };

}
