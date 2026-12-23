#include <kr/core/random.hpp>
#include <kr/mapdoc/new_map.hpp>
#include <kr/sim/passability.hpp>

#include <utility>

namespace kr::mapdoc {

    namespace {

        // The original editor's new ground: every vertex on its own at one of these few low heights (in its
        // units), uneven enough to look like land and to leave room to dig, never too steep to build on.
        constexpr std::int32_t kLowestGround = 30;
        constexpr std::int32_t kGroundSteps = 8;

    }

    EditorDocument newMap(const NewMap& spec, const EditRules& rules) {
        content::MapDocument data = EditorDocument::flat(spec.width, spec.height, rules).data();
        sim::Terrain& terrain = data.map.terrain;
        core::RandomStream random({.seed = spec.seed});
        for (std::int32_t y = 0; y <= spec.height; ++y) {
            for (std::int32_t x = 0; x <= spec.width; ++x) {
                const auto remake = static_cast<std::uint8_t>(kLowestGround + random.below(kGroundSteps));
                terrain.setVertexHeight(x, y, sim::scaleMapHeight(remake));
                terrain.setVertexTarget(x, y, sim::scaleMapHeight(remake));
            }
        }
        terrain.clearVertexWrites();
        data.meta.fog = content::MapFog{};
        // The relief is the base: where the map starts, and what lies under every layer.
        return EditorDocument::onBase(std::move(data), rules);
    }

}
