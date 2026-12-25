#pragma once

#include <kr/content/map_locations.hpp>
#include <kr/content/map_meta.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace kr::content {

    // The texts of a map's .txt with the LIBX ids already resolved; all empty when the .txt is missing.
    struct MapTextInfo {
        std::string smallDesc;
        std::string bigDesc;
        std::string author;
        std::string version;
        bool playableAsSp = false; // for the radio filter
        bool special = false;
        bool blockColorSelection = false; // the Color dropdown of the single map page stays disabled
        bool coop = false;                // the lobby lists it under Co-operative
        bool blockTeamSelection = false;
        bool blockFullMapPreview = false; // the lobby preview shows only what the human locations see
        std::optional<MapFog> fog{};      // empty for a map that says nothing, a Remake map among them
    };

    // Reads `folder`/`name`.txt. A LIBX id of it takes the text of the first <name>.<code>.libx along
    // `languageChain` (language codes in lookup order) that has it. The texts are the files' own bytes.
    [[nodiscard]] MapTextInfo readMapTextInfo(const std::filesystem::path& folder, const std::string& name,
                                              std::span<const std::string> languageChain);

    // The small description up to the first '|' (a line break in Remake's texts), which is the grey line
    // under a map's title in the list.
    [[nodiscard]] std::string mapSubText(const std::string& smallDesc);

    // A map of either format: Remake's (.map, .dat, .txt) or the project's own (.krmap, kr_map.hpp), which
    // gives no version text.
    struct MapEntry {
        std::string name;              // the folder name, as Remake lists it
        std::filesystem::path mapPath; // <mapsDir>/<name>/<name>.map or .krmap
        int locCount = 0;              // declaredPlayerCount of the .dat (all locations, not only human ones)
        bool fightMode = false;        // the .dat has SET_TACTIC
        int sizeX = 0;                 // map vertices
        int sizeY = 0;
        MapTextInfo texts;
        MapLocations locations; // per location; colours of Kind::Palette stay unresolved
    };

    // Remake's size class of a map: XS, S, M, L, XL or XXL by the area sizeX * sizeY, "???" beyond 320 x 320
    // or for an empty map.
    [[nodiscard]] std::string mapSizeText(int sizeX, int sizeY);

    // A 32-bit hash of the files that decide how a map plays and what its room allows, next to
    // `map.mapPath`: <name>.map, <name>.dat and <name>.txt for a Remake map, <name>.krmap and
    // its layer file (krMapLayerPath) for one of the project's own format, in that order, each as its byte
    // count and its bytes (FNV-1a 64 of the stream, low and high halves xor-ed). The name is not part of it,
    // so equal files hash equal. A missing or unreadable .txt counts as empty; None when another of the files
    // cannot be read. Reads the whole files (a 256 x 256 .map is about 1.5 MB), so call it on a pick, not per
    // frame. Not simulation state.
    [[nodiscard]] std::optional<std::uint32_t> mapContentHash(const MapEntry& map);

    // The maps shipped in a Maps directory: one folder per map, listed when it holds a readable <name>.dat
    // and the header of <name>.map. Sorted A-Z by name, compared case-insensitively (ASCII), ties by the
    // exact name, so the order is the same on every machine. Other folders are skipped; a missing directory
    // gives an empty catalogue. `languageChain` is the language codes in lookup order (chosen language first,
    // English last); a LIBX id of the map's .txt is read from the first <name>.<code>.libx that has it.
    // Maps of the project's own format are listed only when `ownMapColors` is given, the colours of the
    // locations that name none (ImportData::playerColors): a list whose maps cannot all be played leaves it
    // out. A folder is then listed by its <name>.krmap when it has one, if that file's summary is readable
    // and its layer file (krMapLayerPath) exists; the layers are not decoded.
    class MapCatalog {
    public:
        [[nodiscard]] static MapCatalog
        scan(const std::filesystem::path& mapsDir, std::span<const std::string> languageChain,
             std::optional<std::span<const data::Rgb8>> ownMapColors = std::nullopt);

        [[nodiscard]] const std::vector<MapEntry>& maps() const noexcept { return m_maps; }

        // The folder scanned, empty for a catalogue that was not.
        [[nodiscard]] const std::filesystem::path& directory() const noexcept { return m_directory; }

    private:
        std::filesystem::path m_directory;
        std::vector<MapEntry> m_maps;
    };

    // Adds `map` to a list of maps: the entry of the same name is replaced where it stands, else `map` is
    // appended, so indices into `maps` stay valid.
    void putMapEntry(std::vector<MapEntry>& maps, MapEntry map);

}
