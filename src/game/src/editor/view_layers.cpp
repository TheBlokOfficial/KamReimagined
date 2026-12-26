#include "view_layers.hpp"

#include "overlays.hpp"

#include <kr/data/own_texts.hpp>

#include <algorithm>
#include <memory>

namespace kr::game {

    namespace {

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

    ViewLayers::ViewLayers(ui::UiTree& tree, const EditorContext& context) {
        for (const gizmo::LayerInfo& info :
             {gizmo::LayerInfo{
                  .id = kGroundId, .name = data::kTextEditorGround, .editorRank = 1, .locked = true},
              gizmo::LayerInfo{.id = kMountainsId, .name = data::kTextEditorMountains, .editorRank = 2},
              gizmo::LayerInfo{.id = kObjectsId, .name = data::kTextEditorObjects, .editorRank = 3}}) {
            m_registry.add(std::make_unique<PartRow>(info));
            m_registry.setEnabled(info.id, true);
        }
        const data::LocalizedTexts& texts = context.ui.texts();
        m_box = tree.addPanel({0, 0, kBoxWidth, 0});
        m_panel.emplace(tree, m_box, ui::Box{0, 0, kBoxWidth, 0}, m_registry, gizmo::Needs{0}, texts,
                        data::kTextEditorViewLayers);
        tree.control(m_box).visible = false;
    }

    void ViewLayers::show(ui::UiTree& tree, bool boxShown) {
        tree.control(m_box).visible = boxShown;
        tree.control(m_box).box.height = m_panel->height();
    }

    void ViewLayers::place(ui::UiTree& tree, int right) {
        tree.control(m_box).box.x = right - kBoxWidth;
        tree.control(m_box).box.y = Overlays::kBoxMargin;
    }

    bool ViewLayers::handle(const EditorFrame& frame) {
        m_panel->handle(frame.update, m_registry);
        return std::ranges::any_of(frame.update.clicks, [this](const ui::UiClick& click) {
            return click.button == platform::MouseButton::Left && click.control == m_panel->closeButton();
        });
    }

    void ViewLayers::refresh() {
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
