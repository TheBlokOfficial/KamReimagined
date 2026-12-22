#pragma once

#include "editor_context.hpp"
#include "editor_page.hpp"

#include <kr/data/localized_texts.hpp>
#include <kr/game/application.hpp>

#include <array>
#include <cstddef>

namespace kr::game {

    // The Town tab: the Houses and Units sub-tabs over an empty body, with a title over Units only.
    class TownPage final : public EditorPage {
    public:
        static constexpr std::size_t kSubCount = 2; // sub-tabs, at most five to the row

        TownPage(ui::UiTree& tree, const data::LocalizedTexts& texts);

        // Takes the sub-tab that `show` sets.
        void preset(const EditorShow& show) noexcept {
            if (show.page == EditorShow::Page::Houses) {
                m_chosen = Sub::Houses;
            } else if (show.page == EditorShow::Page::Units) {
                m_chosen = Sub::Units;
            }
        }
        [[nodiscard]] int contentStep() const noexcept override { return kContentStep; }
        void handle(const ui::UiUpdate& update, const platform::Input& input,
                    EditorSession& session) override;
        void refresh(ui::UiTree& tree, const EditorSession& session) override;

    private:
        // The sub-tabs, left to right.
        enum class Sub : std::uint8_t { Houses, Units };

        ui::ControlId m_title = ui::kNoControl;
        std::array<ui::ControlId, kSubCount> m_subButtons{};
        Sub m_chosen = Sub::Houses;
    };

}
