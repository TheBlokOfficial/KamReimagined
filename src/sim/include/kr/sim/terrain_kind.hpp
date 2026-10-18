#pragma once

#include <cstdint>

namespace kr::sim {

    // Terrain kind stored on every vertex (ADR-0004, points 1-2). Numbering is identical to KaM Remake's
    // TKMTerrainKind (KM_ResTilesetTypes.pas), so converted maps need no remapping table. This enum only
    // names the kinds; their properties (walkable, buildable, ...) belong in data files.
    enum class TerrainKind : std::uint8_t {
        Custom = 0,
        Grass = 1,
        Moss = 2,
        PaleGrass = 3,
        CoastSand = 4,
        GrassSand1 = 5,
        GrassSand2 = 6,
        GrassSand3 = 7,
        Sand = 8,
        GrassDirt = 9,
        Dirt = 10,
        CobbleStone = 11,
        GrassyWater = 12,
        Swamp = 13,
        Ice = 14,
        SnowOnGrass = 15,
        SnowOnDirt = 16,
        Snow = 17,
        DeepSnow = 18,
        Stone = 19,
        GoldMount = 20,
        IronMount = 21,
        Abyss = 22,
        Gravel = 23,
        Coal = 24,
        Gold = 25,
        Iron = 26,
        Water = 27,
        FastWater = 28,
        Lava = 29,
    };

    inline constexpr std::uint8_t kTerrainKindCount = 30;

    [[nodiscard]] constexpr bool isValidTerrainKind(std::uint8_t raw) noexcept {
        return raw < kTerrainKindCount;
    }

}
