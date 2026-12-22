#include "player_selector.hpp"

#include <string>

namespace kr::game {

    namespace {

        constexpr std::uint32_t kPlayerText = 273;
        constexpr int kSwatchSize = 16;
        constexpr std::uint32_t kBlack = 0xFF000000U;

    }

    PlayerSelector::PlayerSelector(ui::UiTree& tree, ui::ControlId strip, ui::Box box,
                                   const EditorContext& context)
        : m_text(context.ui.texts().text(kPlayerText)) {
        tree.addBevel(box, strip);
        const int inset = (box.height - kSwatchSize) / 2;
        const ui::ControlId rim =
            tree.addFrame({box.x + inset - 1, box.y + inset - 1, kSwatchSize + 2, kSwatchSize + 2}, strip);
        tree.control(rim).frameColor = kBlack;
        // A frame as wide as half its box is a filled square.
        m_swatch = tree.addFrame({box.x + inset, box.y + inset, kSwatchSize, kSwatchSize}, strip);
        tree.control(m_swatch).frameWidth = kSwatchSize / 2;
        m_label = tree.addLabel(box, {}, ui::FontId::Outline, strip, ui::TextAlign::Center);
        tree.control(m_label).middle = true;
    }

    void PlayerSelector::handle(const EditorFrame&) {
    }

    void PlayerSelector::refresh(ui::UiTree& tree, const EditorSession& session, bool) {
        std::string text = m_text;
        if (const std::size_t at = text.find("%d"); at != std::string::npos) {
            text.replace(at, 2, std::to_string(session.player + 1));
        }
        tree.control(m_label).text = text;
        const data::Rgb8 color = session.document.data().map.playerColors[session.player];
        tree.control(m_swatch).frameColor =
            kBlack | std::uint32_t{color.b} << 16U | std::uint32_t{color.g} << 8U | std::uint32_t{color.r};
    }

}
