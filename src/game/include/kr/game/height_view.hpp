#pragma once

#include <kr/sim/terrain.hpp>

#include <cstdint>
#include <vector>

namespace kr::game {

    // The heights a map is looked at with: its own, or flat, every vertex at 0. A view only: the terrain
    // itself is never changed. Whatever puts something on screen or finds it under the pointer takes the
    // shown view, so picture and pointer agree; whatever edits the map or tells a height takes the terrain's.
    class HeightView {
    public:
        void setFlat(bool flat) noexcept { m_flat = flat; }
        [[nodiscard]] bool flat() const noexcept { return m_flat; }

        // `terrain` as it is shown. Flat, its heights point into this object: valid while it lives and until
        // a call for a terrain of another size.
        [[nodiscard]] sim::TerrainView shown(sim::TerrainView terrain) {
            if (m_flat) {
                m_level.resize(terrain.heights.size()); // only zeros are ever in it
                terrain.heights = m_level;
            }
            return terrain;
        }

    private:
        bool m_flat = false;
        std::vector<std::uint8_t> m_level;
    };

}
