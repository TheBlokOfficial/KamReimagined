#include "overlays.hpp"

#include "../match_gizmo.hpp"

#include <kr/data/own_texts.hpp>

#include <string>

namespace kr::game {

    namespace {

        constexpr std::string_view kGridId = "terrain.grid";
        constexpr std::int32_t kOverlaysSprite = 382; // GUI.rxx

        gizmo::Source sourceOf(const sim::World& world) {
            return {&world.terrain(), &world.passability(), &world};
        }

        constexpr std::string_view kFlatId = "view.flat";

        // Only a checkbox of the list: it draws nothing of its own, the editor reads it to lay the map flat.
        class FlatViewLayer final : public gizmo::Layer {
        public:
            [[nodiscard]] const gizmo::LayerInfo& info() const noexcept override { return m_info; }

        private:
            gizmo::LayerInfo m_info{.id = kFlatId,
                                    .name = data::kTextEditorFlatTerrain,
                                    .editorRank = 255}; // last: it changes the map's look, not marks on it
        };

    }

    Overlays::Overlays(ui::UiTree& tree, ui::ControlId strip, ui::Box button, const EditorContext& context)
        : m_settings(&context.settings), m_registry(gizmo::makeStandardRegistry()),
          m_drawing(GizmoDrawing::create(context.log)) {
        for (const auto& layer : m_registry.layers()) {
            const gizmo::LayerInfo& info = layer->info();
            if (info.editorRank != 0 &&
                std::ranges::find(m_settings->editor.layers, info.id) != m_settings->editor.layers.end()) {
                m_registry.setEnabled(info.id, true);
            }
        }
        // After the stored ones are switched on, so it starts off.
        m_registry.add(std::make_unique<FlatViewLayer>());
        m_storedRevision = m_registry.revision();

        const data::LocalizedTexts& texts = context.ui.texts();
        m_button = tree.addButton(button, tree.gui(kOverlaysSprite), strip);
        tree.control(m_button).hint = texts.text(data::kTextEditorLayersAndOverlays);
        m_box = tree.addPanel({0, kBoxMargin, kBoxWidth, 0});
        m_panel.emplace(
            tree, m_box, ui::Box{0, 0, kBoxWidth, 0}, m_registry,
            static_cast<gizmo::Needs>(gizmo::kNeedsTerrain | gizmo::kNeedsPassability | gizmo::kNeedsWorld),
            texts, data::kTextEditorLayers);
        tree.control(m_box).visible = false;
    }

    void Overlays::show(ui::UiTree& tree, bool columnShown) {
        tree.control(m_box).visible = columnShown && m_settings->editor.layersOpen;
        tree.control(m_box).box.height = m_panel->height();
    }

    void Overlays::place(ui::UiTree& tree, int windowWidth) {
        tree.control(m_box).box.x = windowWidth - kBoxWidth - kBoxMargin;
    }

    void Overlays::handle(const EditorFrame& frame) {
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

    void Overlays::refresh(ui::UiTree& tree, const EditorSession&) {
        tree.control(m_button).down = m_settings->editor.layersOpen;
    }

    MinimapTint Overlays::minimapTint(const EditorSession& session) const {
        if (enabledCount() == 0) {
            return {};
        }
        return gizmoMinimapTint(&m_registry, sourceOf(session.display.world()), false);
    }

    void Overlays::drawGround(const EditorSession& session, render::TerrainRenderer& terrain,
                              const render::TerrainCamera& camera, render::Viewport view,
                              std::uint64_t mapChanges) {
        if (m_drawing && enabledCount() != 0) {
            m_drawing->drawGround(m_registry, sourceOf(session.display.world()), mapChanges, camera, view,
                                  terrain.heightsTexture());
        }
    }

    void Overlays::drawTop(const render::TerrainRenderer& terrain, const render::TerrainCamera& camera,
                           render::Viewport view) const {
        if (m_drawing && enabledCount() != 0) {
            m_drawing->drawTop(camera, view, terrain.heightsTexture());
        }
    }

    int Overlays::enabledCount() const {
        int count = 0;
        for (const auto& layer : m_registry.layers()) {
            const gizmo::LayerInfo& info = layer->info();
            count += info.editorRank != 0 && info.id != kFlatId && m_registry.enabled(info.id) ? 1 : 0;
        }
        return count;
    }

    bool Overlays::flatView() const noexcept {
        return m_registry.enabled(kFlatId);
    }

    void Overlays::showFlat() noexcept {
        m_registry.setEnabled(kFlatId, true);
    }

    void Overlays::storeEnabled() {
        std::vector<std::string>& ids = m_settings->editor.layers;
        ids.clear();
        for (const auto& layer : m_registry.layers()) {
            const std::string_view id = layer->info().id;
            if (id != kFlatId && m_registry.enabled(id)) {
                ids.emplace_back(id);
            }
        }
        m_storedRevision = m_registry.revision();
    }

}
