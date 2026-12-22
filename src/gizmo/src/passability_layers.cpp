#include "passability_layers.hpp"

#include <kr/sim/walk_connect.hpp>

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
    }

}
