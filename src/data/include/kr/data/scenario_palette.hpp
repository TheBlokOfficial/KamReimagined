#pragma once

#include <kr/data/json.hpp>

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>

namespace kr::data {

    // Names a scenario's terrain legend can use (assets_src/scenarios/palette.json): a tile name stands for
    // an original tile id and the terrain kind it gives, an object name for a mapelem.dat record. The kind is
    // kept as the name from terrain_kinds.json; the scenario translation resolves it, because this parser
    // knows no other data file.
    //
    // File format:
    //   {"tiles": {"grass": {"tile": 0, "kind": "tkGrass"}, ...}, "objects": {"tree": {"object": 88}, ...}}
    // Both sections are required but may be empty; unknown and repeated keys are errors.

    struct ScenarioPaletteTile {
        std::uint16_t tile = 0; // original tile id, 0..255
        std::string kind;       // terrain kind name, as in terrain_kinds.json
    };

    struct ScenarioPaletteObject {
        std::uint16_t object = 0; // mapelem.dat record, 0..255
    };

    struct ScenarioPalette {
        std::map<std::string, ScenarioPaletteTile, std::less<>> tiles;
        std::map<std::string, ScenarioPaletteObject, std::less<>> objects;
    };

    struct ScenarioPaletteResult {
        ScenarioPalette palette; // meaningful only when ok()
        JsonError error;

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    [[nodiscard]] ScenarioPaletteResult parseScenarioPalette(std::string_view json);

    // Reads `path` from disk and parses it; the error's `file` is set to the path.
    [[nodiscard]] ScenarioPaletteResult readScenarioPalette(const std::filesystem::path& path);

}
