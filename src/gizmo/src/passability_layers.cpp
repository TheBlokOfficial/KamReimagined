#include "passability_layers.hpp"

#include "marks.hpp"

#include <kr/sim/walk_connect.hpp>

#include <algorithm>
#include <array>
#include <memory>

namespace kr::gizmo {

    namespace {

        // Passable is the fainter of the two: it covers most of a map, and the ground has to stay readable.
        constexpr render::Rgba8 kPassableColour{40, 200, 80, 70};
        constexpr render::Rgba8 kImpassableColour{220, 40, 40, 110};

        class PassabilityLayer final : public Layer {
        public:
            PassabilityLayer(std::string_view id, std::string_view name,
                             sim::Passability passability) noexcept
                : m_info{id, name, "passability", kNeedsPassability, true}, m_passability(passability) {}

            [[nodiscard]] const LayerInfo& info() const noexcept override { return m_info; }

            [[nodiscard]] render::Rgba8 tileColour(const Source& source, sim::TilePos tile) const override {
                const sim::PassabilityCache& cache = *source.passability;
                if (tile.x < 0 || tile.y < 0 || tile.x >= cache.width() || tile.y >= cache.height()) {
                    return {};
                }
                return cache.passable(tile.x, tile.y, m_passability) ? kPassableColour : kImpassableColour;
            }

        private:
            LayerInfo m_info;
            sim::Passability m_passability;
        };

        // Repeats after eight areas: neighbouring ids rarely touch, and any two that differ are apart.
        constexpr std::array<render::Rgba8, 8> kAreaColours{{{230, 0, 200, 130},
                                                             {0, 200, 230, 130},
                                                             {255, 140, 0, 130},
                                                             {130, 60, 230, 130},
                                                             {255, 230, 0, 130},
                                                             {0, 90, 255, 130},
                                                             {220, 30, 30, 130},
                                                             {0, 110, 110, 150}}};

        class WalkAreaLayer final : public Layer {
        public:
            [[nodiscard]] const LayerInfo& info() const noexcept override { return m_info; }

            [[nodiscard]] render::Rgba8 tileColour(const Source& source, sim::TilePos tile) const override {
                const sim::PassabilityCache& cache = *source.passability;
                if (tile.x < 0 || tile.y < 0 || tile.x >= cache.width() || tile.y >= cache.height()) {
                    return {};
                }
                const sim::AreaId area = cache.walkConnectAt(tile.x, tile.y, sim::Passability::Walk);
                return area == sim::kNoArea ? render::Rgba8{}
                                            : kAreaColours[(area - 1) % kAreaColours.size()];
            }

        private:
            LayerInfo m_info{"passability.walk_areas", "Walk areas", "passability", kNeedsPassability, true};
        };

        // A mark on every vertex that no unit may step diagonally across.
        class DiagonalLayer final : public Layer {
        public:
            [[nodiscard]] const LayerInfo& info() const noexcept override { return m_info; }

            void primitives(const Source& source, const render::TileRect& visible, float pixelsPerTile,
                            render::MapDrawList& out) const override {
                if (pixelsPerTile < kMarkMinPixelsPerTile) {
                    return;
                }
                const sim::PassabilityCache& cache = *source.passability;
                // A vertex on the map's edge has no diagonal across it.
                const std::int32_t lastX = std::min(visible.x1, cache.width() - 1);
                const std::int32_t lastY = std::min(visible.y1, cache.height() - 1);
                for (std::int32_t y = std::max(visible.y0, 1); y <= lastY; ++y) {
                    for (std::int32_t x = std::max(visible.x0, 1); x <= lastX; ++x) {
                        if (!cache.canStepDiagonal({x - 1, y - 1}, {x, y})) {
                            addMark(out, x, y, 112, {230, 0, 200, 255});
                        }
                    }
                }
            }

        private:
            LayerInfo m_info{"passability.diagonals", "Blocked diagonals", "passability", kNeedsPassability,
                             false};
        };

    }

    void addPassabilityLayers(Registry& registry) {
        const auto add = [&registry](std::string_view id, std::string_view name,
                                     sim::Passability passability) {
            registry.add(std::make_unique<PassabilityLayer>(id, name, passability));
        };
        add("passability.walk", "Walk", sim::Passability::Walk);
        add("passability.wolf", "Wolf", sim::Passability::Wolf);
        add("passability.fish", "Fish", sim::Passability::Fish);
        add("passability.crab", "Crab", sim::Passability::Crab);
        add("passability.walk_road", "Walk on road", sim::Passability::WalkRoad);
        registry.add(std::make_unique<WalkAreaLayer>());
        registry.add(std::make_unique<DiagonalLayer>());
    }

}
