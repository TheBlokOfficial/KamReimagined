#include "view_layers.hpp"

#include "overlays.hpp"

#include <kr/data/own_texts.hpp>

#include <memory>

namespace kr::game {

    namespace {

        constexpr std::int32_t kViewSprite = 314; // GUI.rxx
        constexpr std::string_view kGroundId = "show.ground";
        constexpr std::string_view kMountainsId = "show.mountains";
        constexpr std::string_view kObjectsId = "show.objects";

        // Only a checkbox of the list: enabled means the part is shown.
        class PartRow final : public gizmo::Layer {
        public:
            explicit PartRow(gizmo::LayerInfo info) noexcept : m_info(info) {}
            [[nodiscard]] const gizmo::LayerInfo& info() const noexcept override { return m_info; }

        private:
            gizmo::LayerInfo m_info;
        };

    }

    ViewLayers::ViewLayers(ui::UiTree& tree, ui::ControlId strip, ui::Box button,
                           const EditorContext& context) {
        for (const gizmo::LayerInfo& info :
             {gizmo::LayerInfo{
                  .id = kGroundId, .name = data::kTextEditorGround, .editorRank = 1, .locked = true},
              gizmo::LayerInfo{.id = kMountainsId, .name = data::kTextEditorMountains, .editorRank = 2},
              gizmo::LayerInfo{.id = kObjectsId, .name = data::kTextEditorObjects, .editorRank = 3}}) {
            m_registry.add(std::make_unique<PartRow>(info));
            m_registry.setEnabled(info.id, true);
        }
        const data::LocalizedTexts& texts = context.ui.texts();
        m_button = tree.addButton(button, tree.gui(kViewSprite), strip);
        tree.control(m_button).hint = texts.text(data::kTextEditorViewLayers);
        m_box = tree.addPanel({0, 0, kBoxWidth, 0});
        m_panel.emplace(tree, m_box, ui::Box{0, 0, kBoxWidth, 0}, m_registry, gizmo::Needs{0}, texts,
                        data::kTextEditorViewLayers);
        tree.control(m_box).visible = false;
    }

    void ViewLayers::show(ui::UiTree& tree, bool columnShown) {
        tree.control(m_box).visible = columnShown && m_open;
        tree.control(m_box).box.height = m_panel->height();
    }

    void ViewLayers::place(ui::UiTree& tree, int right) {
        tree.control(m_box).box.x = right - kBoxWidth;
        tree.control(m_box).box.y = Overlays::kBoxMargin;
    }

    void ViewLayers::handle(const EditorFrame& frame) {
        for (const ui::UiClick& click : frame.update.clicks) {
            if (click.button != platform::MouseButton::Left) {
                continue;
            }
            if (click.control == m_button) {
                m_open = !m_open;
            } else if (click.control == m_panel->closeButton()) {
                m_open = false;
            }
        }
        m_panel->handle(frame.update, m_registry);
    }

    void ViewLayers::refresh(ui::UiTree& tree) {
        tree.control(m_button).down = m_open;
        // Shows rows switched by the editor itself.
        m_panel->handle({}, m_registry);
    }

    bool ViewLayers::mountainsShown() const noexcept {
        return m_registry.enabled(kMountainsId);
    }

    bool ViewLayers::objectsShown() const noexcept {
        return m_registry.enabled(kObjectsId);
    }

    void ViewLayers::showMountains(bool shown) noexcept {
        m_registry.setEnabled(kMountainsId, shown);
    }

    void ViewLayers::showObjects(bool shown) noexcept {
        m_registry.setEnabled(kObjectsId, shown);
    }

}
