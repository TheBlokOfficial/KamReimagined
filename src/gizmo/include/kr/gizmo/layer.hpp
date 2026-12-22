#pragma once

#include <kr/gizmo/source.hpp>
#include <kr/render/map_draw_list.hpp>
#include <kr/sim/direction.hpp>

#include <cstdint>
#include <span>
#include <string_view>

namespace kr::gizmo {

    // Below these zooms, in screen pixels per tile, grid lines and marks would merge into a veil over the
    // ground, so layers leave them out.
    inline constexpr float kGridMinPixelsPerTile = 8.0F;
    inline constexpr float kMarkMinPixelsPerTile = 12.0F;

    // Layers draw the same primitives for every zoom of one band, so a host composes again when the band of
    // its zoom changes.
    [[nodiscard]] constexpr int zoomBand(float pixelsPerTile) noexcept {
        return (pixelsPerTile >= kGridMinPixelsPerTile ? 1 : 0) +
               (pixelsPerTile >= kMarkMinPixelsPerTile ? 1 : 0);
    }

    // How a colour is put on a tile, so that layers lying on the same tile stay apart: a tint of the whole
    // tile, diagonal stripes across it, or a frame just inside its edges.
    enum class Swatch : std::uint8_t { Fill, Hatch, Outline };

    // What one colour of a layer stands for. A legend with an unnamed entry is one row of squares, its
    // colours in order between the names of the first and the last entry, either of which may be 0.
    struct LegendEntry {
        std::uint32_t name; // text id, 0 for none
        render::Rgba8 colour;
        Swatch swatch = Swatch::Fill;
    };

    struct LayerInfo {
        std::string_view id;     // unique, "group.name"
        std::uint32_t name = 0;  // text id of the name shown to the person toggling layers
        std::uint32_t group = 0; // text id of the group's title; layers of one group are listed together
        Needs needs = 0;         // the layer takes part only when the source has all of these
        // 0: never on the minimap. Else only the enabled layer with the lowest rank tints it, so the sparser
        // the layer the lower its rank.
        std::uint8_t minimapRank = 0;
        std::span<const LegendEntry> legend = {}; // empty when the colours need no explaining
        // The layer's place, from 1, in the list offered to someone making a map; 0 for a layer that serves
        // to find faults in the game and is left out of it.
        std::uint8_t editorRank = 0;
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

        // The colour of one tile on the minimap, where a tile is too small for stripes or a frame: the tint,
        // unless the layer draws otherwise on the map. Same preconditions as tileColour.
        [[nodiscard]] virtual render::Rgba8 minimapColour(const Source& source, sim::TilePos tile) const {
            return tileColour(source, tile);
        }

        // Appends the layer's sparse drawings for the `visible` tiles to `out`; `pixelsPerTile` is the zoom
        // on screen, for dropping detail that would not be legible.
        virtual void primitives(const Source&, const render::TileRect&, float, render::MapDrawList&) const {}
    };

}
