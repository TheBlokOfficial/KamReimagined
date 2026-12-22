#include "passability_layers.hpp"

#include "marks.hpp"

#include <kr/data/own_texts.hpp>
#include <kr/sim/walk_connect.hpp>

#include <algorithm>
#include <array>
#include <memory>
#include <vector>

namespace kr::gizmo {

    namespace {

        // Only the blocked tiles are tinted: they are the few, and a tint of the others would hide the ground
        // and say nothing.
        constexpr render::Rgba8 kImpassableColour{220, 40, 40, 110};
        constexpr std::array<LegendEntry, 1> kImpassableLegend{{{data::kTextGizmoNoWalk, kImpassableColour}}};

        class PassabilityLayer final : public Layer {
        public:
            PassabilityLayer(std::string_view id, std::uint32_t name, sim::Passability passability,
                             std::uint8_t minimapRank, std::uint8_t editorRank) noexcept
                : m_info{id,
                         name,
                         data::kTextGizmoMovement,
                         kNeedsPassability,
                         minimapRank,
                         kImpassableLegend,
                         editorRank},
                  m_passability(passability) {}

            [[nodiscard]] const LayerInfo& info() const noexcept override { return m_info; }

            [[nodiscard]] render::Rgba8 tileColour(const Source& source, sim::TilePos tile) const override {
                const sim::PassabilityCache& cache = *source.passability;
                if (tile.x < 0 || tile.y < 0 || tile.x >= cache.width() || tile.y >= cache.height()) {
                    return {};
                }
                return cache.passable(tile.x, tile.y, m_passability) ? render::Rgba8{} : kImpassableColour;
            }

        private:
            LayerInfo m_info;
            sim::Passability m_passability;
        };

        // Repeats after six areas: neighbouring ids rarely touch, and any two that differ are apart.
        // No red or orange, which would read as blocked ground; magenta, coral over sand, comes last. Strong
        // enough for a small pocket to catch the eye.
        constexpr std::array<render::Rgba8, 6> kAreaColours{{{0, 220, 230, 120},
                                                             {0, 90, 255, 130},
                                                             {255, 230, 0, 130},
                                                             {255, 255, 255, 120},
                                                             {130, 60, 230, 130},
                                                             {230, 0, 200, 120}}};

        // One unnamed square per colour, then what they all mean.
        constexpr std::array<LegendEntry, 6> kAreaLegend{{{0, kAreaColours[0]},
                                                          {0, kAreaColours[1]},
                                                          {0, kAreaColours[2]},
                                                          {0, kAreaColours[3]},
                                                          {0, kAreaColours[4]},
                                                          {data::kTextGizmoCutOff, kAreaColours[5]}}};

        class WalkAreaLayer final : public Layer {
        public:
            [[nodiscard]] const LayerInfo& info() const noexcept override { return m_info; }

            [[nodiscard]] render::Rgba8 tileColour(const Source& source, sim::TilePos tile) const override {
                const sim::PassabilityCache& cache = *source.passability;
                if (tile.x < 0 || tile.y < 0 || tile.x >= cache.width() || tile.y >= cache.height()) {
                    return {};
                }
                const sim::AreaId area = cache.walkConnectAt(tile.x, tile.y, sim::Passability::Walk);
                if (area == sim::kNoArea) {
                    return {};
                }
                // Only ground cut off from the largest area is news; tinting that one too would cover the
                // map.
                const std::uint32_t mainArea =
                    source.mainWalkArea != 0 ? source.mainWalkArea : withMainWalkArea(source).mainWalkArea;
                return area == mainArea ? render::Rgba8{} : kAreaColours[(area - 1) % kAreaColours.size()];
            }

        private:
            LayerInfo m_info{"passability.walk_areas",
                             data::kTextGizmoAreas,
                             data::kTextGizmoMovement,
                             kNeedsPassability,
                             12,
                             kAreaLegend,
                             2};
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
            LayerInfo m_info{"passability.diagonals", data::kTextGizmoCorners, data::kTextGizmoMovement,
                             kNeedsPassability};
        };

    }

    Source withMainWalkArea(const Source& source) {
        Source derived = source;
        if (source.passability == nullptr) {
            return derived;
        }
        const sim::PassabilityCache& cache = *source.passability;
        std::vector<std::int32_t> tiles(static_cast<std::size_t>(cache.areaCount(sim::Passability::Walk)) +
                                        1);
        for (std::int32_t y = 0; y < cache.height(); ++y) {
            for (std::int32_t x = 0; x < cache.width(); ++x) {
                ++tiles[cache.walkConnectAt(x, y, sim::Passability::Walk)];
            }
        }
        tiles[sim::kNoArea] = 0;
        derived.mainWalkArea = static_cast<std::uint32_t>(std::ranges::max_element(tiles) - tiles.begin());
        return derived;
    }

    void addPassabilityLayers(Registry& registry) {
        const auto add = [&registry](std::string_view id, std::uint32_t name, sim::Passability passability,
                                     std::uint8_t minimapRank, std::uint8_t editorRank = 0) {
            registry.add(std::make_unique<PassabilityLayer>(id, name, passability, minimapRank, editorRank));
        };
        add("passability.walk", data::kTextGizmoPassability, sim::Passability::Walk, 6, 1);
        add("passability.wolf", data::kTextGizmoWolves, sim::Passability::Wolf, 8);
        add("passability.fish", data::kTextGizmoFish, sim::Passability::Fish, 9);
        add("passability.crab", data::kTextGizmoCrabs, sim::Passability::Crab, 10);
        add("passability.walk_road", data::kTextGizmoRoadsOnly, sim::Passability::WalkRoad, 11);
        registry.add(std::make_unique<WalkAreaLayer>());
        registry.add(std::make_unique<DiagonalLayer>());
    }

}
