#pragma once

#include <kr/gizmo/source.hpp>
#include <kr/render/map_draw_list.hpp>
#include <kr/sim/direction.hpp>

#include <string_view>

namespace kr::gizmo {

    struct LayerInfo {
        std::string_view id;    // unique, "group.name"
        std::string_view name;  // shown to the person toggling layers
        std::string_view group; // layers of one group are listed together
        Needs needs = 0;        // the layer takes part only when the source has all of these
        bool minimap = false;   // its tile colours also belong on the minimap
    };

    // One debug view of the map. A layer keeps no state about the source and changes none.
    class Layer {
    public:
        Layer() = default;
        Layer(const Layer&) = delete;
        Layer& operator=(const Layer&) = delete;
        virtual ~Layer() = default;

        // The returned strings live as long as the layer.
        [[nodiscard]] virtual const LayerInfo& info() const noexcept = 0;

        // The tint of one tile, a == 0 for none. The source has the members named by info().needs; `tile` may
        // lie outside the map.
        [[nodiscard]] virtual render::Rgba8 tileColour(const Source&, sim::TilePos) const { return {}; }

        // Appends the layer's sparse drawings for the `visible` tiles to `out`; `pixelsPerTile` is the zoom
        // on screen, for dropping detail that would not be legible.
        virtual void primitives(const Source&, const render::TileRect&, float, render::MapDrawList&) const {}
    };

}
