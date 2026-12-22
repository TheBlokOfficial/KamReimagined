#include "layers.hpp"

#include "../match_gizmo.hpp"

#include <kr/data/own_texts.hpp>

#include <string>

namespace kr::game {

    namespace {

        constexpr std::string_view kGridId = "terrain.grid";
        constexpr std::int32_t kLayersSprite = 382; // GUI.rxx

        gizmo::Source sourceOf(const sim::World& world) {
            return {&world.terrain(), &world.passability(), &world};
        }

    }

    Layers::Layers(ui::UiTree& tree, ui::ControlId strip, ui::Box button, const EditorContext& context)
        : m_settings(&context.settings), m_registry(gizmo::makeStandardRegistry()),
          m_drawing(GizmoDrawing::create(context.log)) {
        for (const auto& layer : m_registry.layers()) {
            const gizmo::LayerInfo& info = layer->info();
            if (info.editorRank != 0 &&
                std::ranges::find(m_settings->editor.layers, info.id) != m_settings->editor.layers.end()) {
                m_registry.setEnabled(info.id, true);
            }
        }
        m_storedRevision = m_registry.revision();

        const data::LocalizedTexts& texts = context.ui.texts();
        m_button = tree.addButton(button, tree.gui(kLayersSprite), strip);
        tree.control(m_button).hint = texts.text(data::kTextEditorLayers);
        // A bevel and a label take no clicks, so the whole button stays one.
        m_plate = tree.addBevel({}, strip);
        tree.control(m_plate).edgeAlpha = 0.0F;
        tree.control(m_plate).backAlpha = 0.7F;
        m_count = tree.addLabel({button.x, button.y + button.height - 11, button.width - 4, 12}, {},
                                ui::FontId::Mini, strip, ui::TextAlign::Right);
        m_box = tree.addPanel({0, kBoxMargin, kBoxWidth, 0});
        m_panel.emplace(
            tree, m_box, ui::Box{0, 0, kBoxWidth, 0}, m_registry,
            static_cast<gizmo::Needs>(gizmo::kNeedsTerrain | gizmo::kNeedsPassability | gizmo::kNeedsWorld),
            texts, data::kTextEditorLayers);
        tree.control(m_box).visible = false;
    }

    void Layers::show(ui::UiTree& tree, bool columnShown) {
        tree.control(m_box).visible = columnShown && m_settings->editor.layersOpen;
        tree.control(m_box).box.height = m_panel->height();
    }

    void Layers::place(ui::UiTree& tree, int windowWidth) {
        tree.control(m_box).box.x = windowWidth - kBoxWidth - kBoxMargin;
    }

    void Layers::handle(const EditorFrame& frame) {
        bool& open = m_settings->editor.layersOpen;
        for (const ui::UiClick& click : frame.update.clicks) {
            if (click.button != platform::MouseButton::Left) {
                continue;
            }
            if (click.control == m_button) {
                open = !open;
            } else if (click.control == m_panel->closeButton()) {
                open = false;
            }
        }
        const auto plain = [&input = frame.input](platform::Key key) {
            return input.wasPressed(key) && !input.modifiersAtPress(key).ctrl;
        };
        if (plain(platform::Key::L)) {
            open = !open;
        }
        if (plain(platform::Key::G)) {
            m_registry.setEnabled(kGridId, !m_registry.enabled(kGridId));
        }
        m_panel->handle(frame.update, m_registry);
        if (m_registry.revision() != m_storedRevision) {
            storeEnabled();
        }
    }

    void Layers::refresh(ui::UiTree& tree, const EditorSession&) {
        tree.control(m_button).down = m_settings->editor.layersOpen;
        const int count = enabledCount();
        ui::Control& label = tree.control(m_count);
        label.text = count == 0 ? std::string{} : std::to_string(count);
        const ui::UiFont& font = tree.assets().fonts[static_cast<std::size_t>(ui::FontId::Mini)];
        ui::Control& plate = tree.control(m_plate);
        plate.visible = count != 0 && font.font != nullptr;
        if (plate.visible) {
            const int width = ui::measureText(*font.font, font.atlasSet, label.text).width;
            // A bevel fills one pixel inside its box.
            plate.box = {label.box.x + label.box.width - width - 3, label.box.y - 2, width + 5, 11};
        }
    }

    MinimapTint Layers::minimapTint(const EditorSession& session) const {
        if (enabledCount() == 0) {
            return {};
        }
        return gizmoMinimapTint(&m_registry, sourceOf(session.display.world()), false);
    }

    void Layers::drawGround(const EditorSession& session, render::TerrainRenderer& terrain,
                            const render::TerrainCamera& camera, render::Viewport view,
                            std::uint64_t mapChanges) {
        if (m_drawing && enabledCount() != 0) {
            m_drawing->drawGround(m_registry, sourceOf(session.display.world()), mapChanges, camera, view,
                                  terrain.heightsTexture());
        }
    }

    void Layers::drawTop(const render::TerrainRenderer& terrain, const render::TerrainCamera& camera,
                         render::Viewport view) const {
        if (m_drawing && enabledCount() != 0) {
            m_drawing->drawTop(camera, view, terrain.heightsTexture());
        }
    }

    int Layers::enabledCount() const {
        int count = 0;
        for (const auto& layer : m_registry.layers()) {
            const gizmo::LayerInfo& info = layer->info();
            count += info.editorRank != 0 && m_registry.enabled(info.id) ? 1 : 0;
        }
        return count;
    }

    void Layers::storeEnabled() {
        std::vector<std::string>& ids = m_settings->editor.layers;
        ids.clear();
        for (const auto& layer : m_registry.layers()) {
            const std::string_view id = layer->info().id;
            if (m_registry.enabled(id)) {
                ids.emplace_back(id);
            }
        }
        m_storedRevision = m_registry.revision();
    }

}
