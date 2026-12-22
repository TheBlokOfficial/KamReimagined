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
        constexpr int kStep = 23; // both ways
        constexpr int kSize = 21;
        // A map may hold more players than the editor adds; a fourth row would reach under the tabs.
        constexpr int kCrowdedColumns = 9;
        constexpr int kCrowdedX = 9;
        constexpr int kCrowdedStep = 20;
        constexpr int kCrowdedWidth = 19;
        static_assert(content::kMaxPlayers <= 3 * kCrowdedColumns);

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

    ui::Box PlayerSelector::squareBox(std::size_t index, std::size_t players) noexcept {
        const int i = static_cast<int>(index);
        if (players > mapdoc::kMaxMapPlayers) {
            return {kCrowdedX + i % kCrowdedColumns * kCrowdedStep, kY + i / kCrowdedColumns * kStep,
                    kCrowdedWidth, kSize};
        }
        return {kX + i % kColumns * kStep, kY + i / kColumns * kStep, kSize, kSize};
    }

    PlayerSelector::PlayerSelector(ui::UiTree& tree, ui::ControlId parent, const EditorContext& context) {
        std::string name = context.ui.texts().text(kPlayerText);
        const std::size_t at = name.find("%d");
        for (std::size_t i = 0; i < m_squares.size(); ++i) {
            m_squares[i] = tree.addFlatButton(squareBox(i, 0), render::kNoUiSprite, parent);
            ui::Control& square = tree.control(m_squares[i]);
            square.text = std::to_string(i + 1);
            square.font = ui::FontId::Grey;
            square.hint =
                at == std::string::npos ? name : std::string(name).replace(at, 2, std::to_string(i + 1));
        }
        m_plus = tree.addFlatButton(squareBox(0, 0), editorIcon(tree, EditorIcon::Plus), parent);
        tree.control(m_plus).hint = context.ui.texts().text(data::kTextEditorAddPlayer);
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
            const auto square = std::ranges::find(m_squares, click.control);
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
            ui::Control& square = tree.control(m_squares[i]);
            square.box = squareBox(i, count);
            square.visible = i < count;
            square.down = i == session.player;
            const data::Rgb8 color = colors[i];
            square.fill = 0xFF000000U | std::uint32_t{color.b} << 16U | std::uint32_t{color.g} << 8U |
                          std::uint32_t{color.r};
        }
        tree.control(m_plus).visible = count < mapdoc::kMaxMapPlayers;
        tree.control(m_plus).box = squareBox(std::min(count, mapdoc::kMaxMapPlayers - 1), count);
    }

}
