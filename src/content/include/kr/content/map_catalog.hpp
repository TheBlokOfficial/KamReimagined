#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace kr::content {

    struct MapEntry {
        std::string name;              // the folder name, as Remake lists it
        std::filesystem::path mapPath; // <mapsDir>/<name>/<name>.map
        int locCount = 0;       // first SET_MAX_PLAYER of the .dat (all locations, not only human ones)
        bool fightMode = false; // the .dat has SET_TACTIC
        int sizeX = 0;          // map vertices, from the .map header
        int sizeY = 0;
    };

    // Remake's size class of a map: XS, S, M, L, XL or XXL by the area sizeX * sizeY, "???" beyond 320 x 320
    // or for an empty map.
    [[nodiscard]] std::string mapSizeText(int sizeX, int sizeY);

    // The maps shipped in a Maps directory: one folder per map, listed when it holds a readable <name>.dat
    // and the header of <name>.map. Sorted A-Z by name, compared case-insensitively (ASCII), ties by the
    // exact name, so the order is the same on every machine. Other folders are skipped; a missing directory
    // gives an empty catalogue.
    class MapCatalog {
    public:
        [[nodiscard]] static MapCatalog scan(const std::filesystem::path& mapsDir);

        [[nodiscard]] const std::vector<MapEntry>& maps() const noexcept { return m_maps; }

    private:
        std::vector<MapEntry> m_maps;
    };

}
