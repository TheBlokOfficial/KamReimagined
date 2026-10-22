#include <kr/render/ui_atlas.hpp>

namespace kr::render {

    std::vector<data::RxxSprite> uiFlagSprites(std::span<const data::RxxSprite> houses) {
        std::vector<data::RxxSprite> flags(kUiFlagCount);
        for (std::int32_t frame = 0; frame < kUiFlagCount; ++frame) {
            const auto slot = static_cast<std::size_t>(kUiFlagFirstSprite + frame - 1);
            if (slot < houses.size()) {
                flags[static_cast<std::size_t>(frame)] = houses[slot];
            }
        }
        return flags;
    }

}
