#pragma once

#include <kr/gizmo/layer.hpp>

#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace kr::gizmo {

    // The layers a host offers and which of them are on. The host owns it.
    class Registry {
    public:
        // Takes ownership of a non-null layer, switched off. Its id must differ from those already added.
        void add(std::unique_ptr<Layer> layer);

        // In the order they were added, which is the order they are blended in.
        [[nodiscard]] std::span<const std::unique_ptr<Layer>> layers() const noexcept { return m_layers; }

        // False when no layer has this id; nothing changes then.
        bool setEnabled(std::string_view id, bool enabled) noexcept;

        // False for an unknown id.
        [[nodiscard]] bool enabled(std::string_view id) const noexcept;

        // Differs after every added layer and every switch that changed a layer's state, so a caller can keep
        // a composed list until it does. Setting a layer to the state it has leaves it.
        [[nodiscard]] std::uint32_t revision() const noexcept { return m_revision; }

    private:
        friend render::Rgba8 composeTile(const Registry&, const Source&, sim::TilePos);
        friend render::Rgba8 composeMinimapTile(const Registry&, const Source&, sim::TilePos);
        friend void compose(const Registry&, const Source&, const render::TileRect&, float,
                            render::MapDrawList&);

        std::vector<std::unique_ptr<Layer>> m_layers;
        std::vector<bool> m_enabled; // parallel to m_layers
        std::uint32_t m_revision = 0;
    };

    // Every layer of the module, all off.
    [[nodiscard]] Registry makeStandardRegistry();

    // Replaces the content of `out` with the enabled layers whose needs `source` meets. The tile field covers
    // `visible` clipped to the map (the terrain's size, else the passability cache's) and blends the layers'
    // colours; it stays empty when no layer takes part, the source has no map or the clipped rectangle is
    // empty.
    void compose(const Registry& registry, const Source& source, const render::TileRect& visible,
                 float pixelsPerTile, render::MapDrawList& out);

    // The blended tint of one tile, a == 0 for none: each layer's colour over those of the layers added
    // before it.
    [[nodiscard]] render::Rgba8 composeTile(const Registry& registry, const Source& source,
                                            sim::TilePos tile);

    // The minimapColour of one layer alone, because several would mix into colours that say nothing: of the
    // enabled layers that belong on a minimap, the one with the lowest LayerInfo::minimapRank, the first
    // added among equals. a == 0 where that layer marks nothing.
    [[nodiscard]] render::Rgba8 composeMinimapTile(const Registry& registry, const Source& source,
                                                   sim::TilePos tile);

}
