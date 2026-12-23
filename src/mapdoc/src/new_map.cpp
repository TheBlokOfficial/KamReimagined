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
        EditorDocument flat = EditorDocument::flat(spec.width, spec.height, rules);
        core::RandomStream random({.seed = spec.seed});
        Stroke& stroke = flat.beginStroke();
        for (std::int32_t y = 0; y <= spec.height; ++y) {
            for (std::int32_t x = 0; x <= spec.width; ++x) {
                const auto remake = static_cast<std::uint8_t>(kLowestGround + random.below(kGroundSteps));
                stroke.setHeight(x, y, sim::scaleMapHeight(remake));
            }
        }
        (void)stroke.takeChange(); // empties the terrain's write journals before the copy
        // A document of its own, so that the relief is where the map starts and not a step to undo.
        content::MapDocument data = flat.data();
        data.meta.fog = content::MapFog{};
        return EditorDocument(std::move(data), rules);
    }

}
