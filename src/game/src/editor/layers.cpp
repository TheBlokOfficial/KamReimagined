#include "layers.hpp"

#include <kr/data/own_texts.hpp>

namespace kr::game {

    namespace {

        constexpr std::int32_t kLayersSprite = 382; // a grid of coloured map squares

    }

    Layers::Layers(ui::UiTree& tree, ui::ControlId strip, ui::Box button, const EditorContext& context) {
        const ui::ControlId opener = tree.addButton(button, tree.gui(kLayersSprite), strip);
        tree.control(opener).hint = context.ui.texts().text(data::kTextEditorLayers);
        tree.control(opener).enabled = false;
        m_box = tree.addPanel({0, kBoxMargin, kBoxWidth, 0});
        tree.control(m_box).visible = false;
    }

    void Layers::show(ui::UiTree& tree, bool) {
        tree.control(m_box).visible = false;
    }

    void Layers::place(ui::UiTree& tree, int windowWidth) {
        tree.control(m_box).box.x = windowWidth - kBoxWidth - kBoxMargin;
    }

    void Layers::handle(const EditorFrame&) {
    }

    void Layers::refresh(ui::UiTree&, const EditorSession&) {
    }

    void Layers::draw(const EditorSession&, render::TerrainRenderer&, const render::TerrainCamera&,
                      render::Viewport) const {
    }

}
