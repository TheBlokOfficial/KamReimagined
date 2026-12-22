#include "passability_layers.hpp"
#include "terrain_layers.hpp"

#include <kr/gizmo/registry.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/walk_connect.hpp>

#include <algorithm>
#include <cassert>
#include <cstddef>

namespace kr::gizmo {

    namespace {

        Needs availableIn(const Source& source) noexcept {
            Needs available = 0;
            if (source.terrain != nullptr) {
                available = static_cast<Needs>(available | kNeedsTerrain);
            }
            if (source.passability != nullptr) {
                available = static_cast<Needs>(available | kNeedsPassability);
            }
            if (source.world != nullptr) {
                available = static_cast<Needs>(available | kNeedsWorld);
            }
            return available;
        }

        bool takesPart(const Layer& layer, Needs available) noexcept {
            const Needs needs = layer.info().needs;
            return (needs & available) == needs;
        }

        // Straight-alpha source-over in integers. The weights are in units of 1/255², which keeps the colour
        // exact until the final rounding.
        render::Rgba8 over(render::Rgba8 top, render::Rgba8 bottom) noexcept {
            if (top.a == 0) {
                return bottom;
            }
            const std::uint32_t topWeight = std::uint32_t{top.a} * 255U;
            const std::uint32_t bottomWeight = std::uint32_t{bottom.a} * (255U - top.a);
            const std::uint32_t total = topWeight + bottomWeight;
            const auto mix = [&](std::uint8_t upper, std::uint8_t lower) {
                return static_cast<std::uint8_t>((upper * topWeight + lower * bottomWeight + total / 2U) /
                                                 total);
            };
            return {mix(top.r, bottom.r), mix(top.g, bottom.g), mix(top.b, bottom.b),
                    static_cast<std::uint8_t>((total + 127U) / 255U)};
        }

        render::TileRect clipToMap(const render::TileRect& rect, const Source& source) noexcept {
            std::int32_t width = 0;
            std::int32_t height = 0;
            if (source.terrain != nullptr) {
                width = source.terrain->width();
                height = source.terrain->height();
            } else if (source.passability != nullptr) {
                width = source.passability->width();
                height = source.passability->height();
            }
            return {std::max(rect.x0, 0), std::max(rect.y0, 0), std::min(rect.x1, width),
                    std::min(rect.y1, height)};
        }

    }

    void Registry::add(std::unique_ptr<Layer> layer) {
        assert(layer != nullptr);
        m_layers.push_back(std::move(layer));
        m_enabled.push_back(false);
        ++m_revision;
    }

    bool Registry::setEnabled(std::string_view id, bool enabled) noexcept {
        for (std::size_t i = 0; i < m_layers.size(); ++i) {
            if (m_layers[i]->info().id == id) {
                if (m_enabled[i] != enabled) {
                    m_enabled[i] = enabled;
                    ++m_revision;
                }
                return true;
            }
        }
        return false;
    }

    bool Registry::enabled(std::string_view id) const noexcept {
        for (std::size_t i = 0; i < m_layers.size(); ++i) {
            if (m_layers[i]->info().id == id) {
                return m_enabled[i];
            }
        }
        return false;
    }

    Registry makeStandardRegistry() {
        Registry registry;
        addPassabilityLayers(registry);
        addTerrainLayers(registry);
        return registry;
    }

    void compose(const Registry& registry, const Source& source, const render::TileRect& visible,
                 float pixelsPerTile, render::MapDrawList& out) {
        out.clear();
        const Needs available = availableIn(source);
        const render::TileRect rect = clipToMap(visible, source);
        bool anyLayer = false;
        for (std::size_t i = 0; i < registry.m_layers.size(); ++i) {
            const Layer& layer = *registry.m_layers[i];
            if (registry.m_enabled[i] && takesPart(layer, available)) {
                anyLayer = true;
                if (!rect.empty()) {
                    layer.primitives(source, rect, pixelsPerTile, out);
                }
            }
        }
        if (!anyLayer || rect.empty()) {
            return;
        }
        const Source derived = withMainWalkArea(source);
        out.field.rect = rect;
        out.field.colours.reserve(static_cast<std::size_t>(rect.x1 - rect.x0) *
                                  static_cast<std::size_t>(rect.y1 - rect.y0));
        for (std::int32_t y = rect.y0; y < rect.y1; ++y) {
            for (std::int32_t x = rect.x0; x < rect.x1; ++x) {
                out.field.colours.push_back(composeTile(registry, derived, {x, y}));
            }
        }
    }

    render::Rgba8 composeTile(const Registry& registry, const Source& source, sim::TilePos tile) {
        const Needs available = availableIn(source);
        render::Rgba8 colour;
        for (std::size_t i = 0; i < registry.m_layers.size(); ++i) {
            const Layer& layer = *registry.m_layers[i];
            if (registry.m_enabled[i] && takesPart(layer, available)) {
                colour = over(layer.tileColour(source, tile), colour);
            }
        }
        return colour;
    }

    render::Rgba8 composeMinimapTile(const Registry& registry, const Source& source, sim::TilePos tile) {
        const Needs available = availableIn(source);
        const Layer* shown = nullptr;
        for (std::size_t i = 0; i < registry.m_layers.size(); ++i) {
            const Layer& layer = *registry.m_layers[i];
            const std::uint8_t rank = layer.info().minimapRank;
            if (registry.m_enabled[i] && rank != 0 && takesPart(layer, available) &&
                (shown == nullptr || rank < shown->info().minimapRank)) {
                shown = &layer;
            }
        }
        return shown == nullptr ? render::Rgba8{} : shown->minimapColour(source, tile);
    }

}
