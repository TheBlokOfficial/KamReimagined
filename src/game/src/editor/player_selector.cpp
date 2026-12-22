#include "player_selector.hpp"

#include "editor_icons.hpp"

#include <kr/data/own_texts.hpp>
#include <kr/mapdoc/editor_document.hpp>

#include <algorithm>
#include <string>

namespace kr::game {

    namespace {

        constexpr std::uint32_t kPlayerText = 273; // "Player %d"
        constexpr int kColumns = 8;
        constexpr int kX = 8;
        constexpr int kY = 192;
        constexpr int kStep = 23;
        constexpr int kSize = 21;

        ui::Box squareBox(std::size_t index) {
            const int i = static_cast<int>(index);
            return {kX + i % kColumns * kStep, kY + i / kColumns * kStep, kSize, kSize};
        }

        std::size_t shownSquares(std::size_t players) {
            return players < mapdoc::kMaxMapPlayers ? players + 1 : players;
        }

        void addPlayer(EditorSession& session) {
            if (session.document.strokeOpen()) {
                return;
            }
            mapdoc::Stroke& stroke = session.document.beginStroke();
            const std::optional<std::uint8_t> player = stroke.addPlayer();
            session.apply(stroke.takeChange());
            session.document.endStroke();
            if (player) {
                session.player = *player;
            }
        }

    }

    int PlayerSelector::rows(std::size_t players) noexcept {
        return static_cast<int>((shownSquares(players) + kColumns - 1) / kColumns);
    }

    PlayerSelector::PlayerSelector(ui::UiTree& tree, ui::ControlId parent, const EditorContext& context) {
        std::string name = context.ui.texts().text(kPlayerText);
        const std::size_t at = name.find("%d");
        for (std::size_t i = 0; i < m_squares.size(); ++i) {
            const ui::Box box = squareBox(i);
            Square& square = m_squares[i];
            square.button = tree.addFlatButton(box, render::kNoUiSprite, parent);
            tree.control(square.button).edgeAlpha = 0.75F;
            tree.control(square.button).hint =
                at == std::string::npos ? name : std::string(name).replace(at, 2, std::to_string(i + 1));
            // A frame as wide as half its box is a filled square.
            square.fill = tree.addFrame({box.x + 1, box.y + 1, box.width - 2, box.height - 2}, parent);
            tree.control(square.fill).frameWidth = (kSize - 1) / 2;
            square.number = tree.addLabel({box.x, box.y + 2, box.width, box.height}, std::to_string(i + 1),
                                          ui::FontId::Grey, parent, ui::TextAlign::Center);
            tree.control(square.number).middle = true;
        }
        m_plus = tree.addFlatButton(squareBox(0), editorIcon(tree, EditorIcon::Plus), parent);
        tree.control(m_plus).hint = context.ui.texts().text(data::kTextEditorAddPlayer);
        m_chosen = addSelectionFrame(tree, {}, parent);
    }

    void PlayerSelector::handle(const EditorFrame& frame) {
        EditorSession& session = frame.session;
        for (const ui::UiClick& click : frame.update.clicks) {
            if (click.button != platform::MouseButton::Left) {
                continue;
            }
            if (click.control == m_plus) {
                addPlayer(session);
                continue;
            }
            const auto square = std::ranges::find(m_squares, click.control, &Square::button);
            if (square != m_squares.end()) {
                session.player = static_cast<std::uint8_t>(square - m_squares.begin());
            }
        }
        constexpr std::array kKeys{platform::Key::Num1, platform::Key::Num2, platform::Key::Num3,
                                   platform::Key::Num4, platform::Key::Num5, platform::Key::Num6,
                                   platform::Key::Num7, platform::Key::Num8};
        for (std::size_t i = 0; i < kKeys.size() && i < session.document.playerCount(); ++i) {
            if (frame.input.wasPressed(kKeys[i]) && !frame.input.modifiersAtPress(kKeys[i]).ctrl) {
                session.player = static_cast<std::uint8_t>(i);
            }
        }
    }

    void PlayerSelector::refresh(ui::UiTree& tree, const EditorSession& session) {
        const std::size_t count = session.document.playerCount();
        const auto& colors = session.document.data().map.playerColors;
        for (std::size_t i = 0; i < m_squares.size(); ++i) {
            const Square& square = m_squares[i];
            for (const ui::ControlId id : {square.button, square.fill, square.number}) {
                tree.control(id).visible = i < count;
            }
            const data::Rgb8 color = colors[i];
            tree.control(square.fill).frameColor = 0xFF000000U | std::uint32_t{color.b} << 16U |
                                                   std::uint32_t{color.g} << 8U | std::uint32_t{color.r};
        }
        tree.control(m_plus).visible = count < mapdoc::kMaxMapPlayers;
        tree.control(m_plus).box = squareBox(std::min(count, m_squares.size() - 1));
        ui::Control& chosen = tree.control(m_chosen);
        chosen.visible = session.player < count;
        const ui::Box box = squareBox(session.player);
        chosen.box = {box.x - 2, box.y - 2, box.width + 4, box.height + 4};
    }

}
