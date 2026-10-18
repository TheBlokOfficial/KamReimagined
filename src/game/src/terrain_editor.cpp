#include <kr/game/terrain_editor.hpp>

namespace kr::game {

    using platform::Key;
    using platform::MouseButton;

    void TerrainEditor::onFrame(const platform::Input& input,
                                const std::optional<render::TerrainPick>& hover) noexcept {
        if (input.wasPressed(Key::H)) {
            m_mode = EditMode::Height;
        }
        if (input.wasPressed(Key::K)) {
            m_mode = EditMode::Kind;
        }
        if (input.wasPressed(Key::E)) {
            m_kindIndex = (m_kindIndex + 1) % kPaintKinds.size();
        }
        if (input.wasPressed(Key::Q)) {
            m_kindIndex = (m_kindIndex + kPaintKinds.size() - 1) % kPaintKinds.size();
        }

        m_hover = hover;
        const bool raisePressed = input.wasPressed(MouseButton::Left);
        const bool lowerPressed = input.wasPressed(MouseButton::Right);
        if ((raisePressed || lowerPressed) && !m_raiseDown && !m_lowerDown) {
            m_heldVertex.reset();
            if (hover) {
                m_heldVertex = Vertex{hover->vertexX, hover->vertexY};
            }
        }
        m_raiseClicked = m_raiseClicked || raisePressed;
        m_lowerClicked = m_lowerClicked || lowerPressed;
        m_raiseDown = input.isDown(MouseButton::Left);
        m_lowerDown = input.isDown(MouseButton::Right);
    }

    std::optional<sim::Command> TerrainEditor::commandForTick() noexcept {
        const bool raise = m_raiseDown || m_raiseClicked;
        const bool lower = m_lowerDown || m_lowerClicked;
        m_raiseClicked = false;
        m_lowerClicked = false;
        const std::optional<Vertex> held = m_heldVertex;
        if (!m_raiseDown && !m_lowerDown) {
            m_heldVertex.reset(); // this tick still applies a click that ended within the frame
        }

        if (m_mode == EditMode::Kind) {
            // Dragging paints under the cursor; a click shorter than a tick paints the vertex it hit.
            if (m_raiseDown && m_hover) {
                return sim::SetVertexKind{m_hover->vertexX, m_hover->vertexY, paintKind()};
            }
            if (raise && held) {
                return sim::SetVertexKind{held->x, held->y, paintKind()};
            }
            return std::nullopt;
        }
        const std::int32_t delta = (raise ? kHeightStep : 0) - (lower ? kHeightStep : 0);
        if (delta == 0 || !held) {
            return std::nullopt;
        }
        return sim::AdjustVertexHeight{held->x, held->y, delta};
    }

    std::string_view toString(EditMode mode) noexcept {
        return mode == EditMode::Height ? "height" : "kind";
    }

    std::string_view paintKindName(sim::TerrainKind kind) noexcept {
        switch (kind) {
        case sim::TerrainKind::Grass:
            return "Grass";
        case sim::TerrainKind::Dirt:
            return "Dirt";
        case sim::TerrainKind::Sand:
            return "Sand";
        case sim::TerrainKind::Stone:
            return "Stone";
        case sim::TerrainKind::Snow:
            return "Snow";
        case sim::TerrainKind::Water:
            return "Water";
        case sim::TerrainKind::Coal:
            return "Coal";
        default:
            return "?";
        }
    }

}
