#pragma once

#include "../game_ui.hpp"
#include "../map_view.hpp"

#include <kr/mapdoc/deposit_veins.hpp>
#include <kr/render/terrain_renderer.hpp>
#include <kr/sim/world.hpp>
#include <kr/ui/widgets.hpp>

#include <cstdint>
#include <optional>
#include <vector>

namespace kr::game {

    // The amount of every deposit vein and water body, written over the edited map.
    class VeinLabels {
    public:
        explicit VeinLabels(const ui::UiAssets& assets) : m_tree(assets) {}

        // Draws the labels of `shown` over the map area of the frame, under whatever is drawn later. The
        // veins are counted again only when `revision` (that of the edited document) or the map's size
        // differs from the last call, so the world must be settled whenever it does. A label stands as high
        // as `terrain`, that of `shown`, is there.
        void draw(GameUi& ui, const sim::World& shown, const sim::TerrainView& terrain,
                  std::uint64_t revision, const render::TerrainCamera& camera, const MapRect& map,
                  int uiScale, render::Viewport framebuffer, bool mountainsShown);

    private:
        struct Label {
            ui::ControlId root, back, rim, text;
        };
        struct Key {
            std::uint64_t revision;
            std::int32_t width, height;

            friend bool operator==(const Key&, const Key&) = default;
        };

        void count(const sim::World& shown);
        Label addLabel();

        ui::UiTree m_tree;
        std::vector<mapdoc::DepositVein> m_veins;
        std::vector<Label> m_labels; // at least one per vein; the spare ones are hidden
        std::optional<Key> m_counted;
    };

}
