#pragma once

#include <kr/data/localized_texts.hpp>
#include <kr/data/own_texts.hpp>
#include <kr/ui/panel_kit.hpp>

#include <cstdint>

namespace kr::game {

    // The title of a page whose controls do not exist yet, and a line saying so.
    inline void addStubContent(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                               std::uint32_t title) {
        constexpr int kNoteY = ui::kSidePageTop + ui::kSidePageTitleHeight + ui::kSidePageGap;
        tree.addLabel({0, ui::kSidePageTop, ui::kSidePageWidth, ui::kSidePageTitleHeight}, texts.text(title),
                      ui::FontId::Outline, page, ui::TextAlign::Center);
        const ui::ControlId note = tree.addLabel({0, kNoteY, ui::kSidePageWidth, 2 * ui::kSidePageLabelStep},
                                                 texts.text(data::kTextEditorNotReady), ui::FontId::Grey,
                                                 page, ui::TextAlign::Center);
        tree.control(note).wrap = true;
    }

}
