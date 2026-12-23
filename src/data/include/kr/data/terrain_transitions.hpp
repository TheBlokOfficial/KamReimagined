#pragma once

#include <kr/data/json.hpp>
#include <kr/data/terrain_kinds.hpp>

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace kr::data {

    // How KaM Remake draws the boundary between terrain kinds (assets_src/terrain/terrain_transitions.json),
    // transcribed from KM_TerrainPainter.pas (Combo, RandomTiling, SPECIAL_TILES, OTHER_WATER_TILES) and
    // KM_ResTilesetTypes.pas (TKMTileMaskKind, TKMTileMaskType, TILE_MASKS_LAYERS_CNT, TILE_MASK_KIND_USAGE,
    // TILE_MASKS_FOR_LAYERS). Background: docs/research/kam-remake/terrain-mask-selection.md and
    // terrain-mask-sprites.md. Terrain kinds are referred to by name (terrain_kinds.json); all tile ids are
    // 0-based (Tileset.rxx sprite index - 1). Unknown keys are errors.
    //
    // "combo": ready-made transition tiles for a pair of kinds,
    //   {"upper": "tkMoss", "lower": "tkGrass", "oneCorner": {"tile": 19, "rotation": 2}, "twoCorners": ...,
    //    "threeCorners": ...}
    //   `upper` has the higher kind number (the Remake's table is filled only below its diagonal). The three
    //   variants are named after how many corners of the tile `upper` covers; a missing variant means the
    //   Remake has no tile for it. `rotation` is the quarter turns clockwise added to the rotation the layout
    //   implies; it replaces the Remake's sign (negative = +2) and already includes its extra +1 for tkLava.
    //   The diagonal layouts reuse the threeCorners tile without this rotation. Solid tiles (both kinds
    //   equal) are the kind's base tile from terrain_kinds.json and are not listed.
    // "randomTiling": variants of a solid tile, {"kind": "tkGrass", "oneIn": 6, "variants": [{"tile": 1,
    //   "weight": 3}, ...]}. A variant replaces the base tile with chance 1/oneIn (1 = always), then is
    //   picked with probability weight / sum of weights; the Remake lists weights as repetitions, in this
    //   order.
    // "specialTiles": {"kind": "tkCustom", "tiles": [...]}: tiles that converting a map's tiles back to
    //   vertex kinds maps to that kind whatever their corners say (waterfalls, bridges, unused water tiles).
    // "maskKinds" / "maskTypes": the Remake's enums, every number from 0 exactly once. A mask kind's
    //   "usage" is "pixel" or "alpha"; a mask type's "layers" counts the base layer.
    // "masks": {"kind": "mkSoft1", "type": "tmt3Straight", "main": 4951, "extra": 4949}: mask image tile
    //   ids for every mask kind and type other than number 0; "extra" where the Remake has a second mask
    //   (tmt3Straight, tmt3Opposite). The reader does not check which types have it; the test against the
    //   Remake's tables does.
    // "computedLayers": {"maskKind": "mkSoft2", "blendingLvl": 8}: how tiles whose look is computed from
    //   corner kinds draw their mask layers (ADR-0006, point 3). In the Remake both are editor brush
    //   settings chosen by the map author; this file picks them for generated and edited terrain. The mask
    //   kind is any but number 0; blendingLvl is 0..kTileLookMaxBlending.

    struct ComboTile {
        std::uint16_t tileId = 0;
        std::uint8_t rotation = 0; // quarter turns clockwise, 0..3
        // The same corners with water animated the opposite way, where the tileset has such a tile.
        std::optional<std::uint16_t> reversedTileId = {};
    };

    struct ComboTransition {
        std::uint8_t upper = 0; // kind number, always > lower
        std::uint8_t lower = 0;
        // Index = corners of the tile `upper` covers - 1 (one corner, two corners, three corners).
        std::array<std::optional<ComboTile>, 3> byUpperCorners{};
    };

    struct RandomTileVariant {
        std::uint16_t tileId = 0;
        std::uint16_t weight = 0; // >= 1
    };

    struct RandomTiling {
        std::uint8_t kind = 0;
        std::uint16_t oneIn = 0; // >= 1
        std::vector<RandomTileVariant> variants;
    };

    struct SpecialTiles {
        std::uint8_t kind = 0;
        std::vector<std::uint16_t> tileIds;
    };

    enum class MaskUsage : std::uint8_t { Pixel, Alpha };

    struct MaskKindInfo {
        std::string name; // e.g. "mkSoft1"
        MaskUsage usage = MaskUsage::Pixel;
    };

    struct MaskTypeInfo {
        std::string name;        // e.g. "tmt2Corner"
        std::uint8_t layers = 0; // layers on the tile including the base one
    };

    struct MaskImages {
        std::uint8_t kind = 0; // mask kind number
        std::uint8_t type = 0; // mask type number
        std::uint16_t mainTileId = 0;
        std::optional<std::uint16_t> extraTileId;
    };

    struct ComputedLayers {
        std::uint8_t maskKind = 0;    // mask kind number, >= 1 in a parsed file
        std::uint8_t blendingLvl = 0; // 0..kTileLookMaxBlending
    };

    struct TerrainTransitions {
        std::vector<ComboTransition> combos; // file order
        std::vector<RandomTiling> randomTiling;
        std::vector<SpecialTiles> specialTiles;
        std::vector<MaskKindInfo> maskKinds; // indexed by mask kind number
        std::vector<MaskTypeInfo> maskTypes; // indexed by mask type number
        std::vector<MaskImages> masks;       // file order
        ComputedLayers computedLayers;

        // Combo entry for a pair of kinds in either order; nullptr when the Remake has none.
        [[nodiscard]] const ComboTransition* findCombo(std::uint8_t kindA, std::uint8_t kindB) const noexcept;
        [[nodiscard]] const RandomTiling* findRandomTiling(std::uint8_t kind) const noexcept;
        [[nodiscard]] const MaskImages* findMask(std::uint8_t maskKind, std::uint8_t maskType) const noexcept;
    };

    struct TerrainTransitionsResult {
        TerrainTransitions transitions; // meaningful only when ok()
        JsonError error;

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    [[nodiscard]] TerrainTransitionsResult parseTerrainTransitions(std::string_view json,
                                                                   const TerrainKindTable& kinds);

    // Reads `path` from disk and parses it; the error's `file` is set to the path.
    [[nodiscard]] TerrainTransitionsResult readTerrainTransitions(const std::filesystem::path& path,
                                                                  const TerrainKindTable& kinds);

}
