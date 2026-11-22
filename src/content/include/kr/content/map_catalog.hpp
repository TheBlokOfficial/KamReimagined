#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace kr::content {

    struct MapEntry {
        std::string name;              // the folder name, as Remake lists it
        std::filesystem::path mapPath; // <mapsDir>/<name>/<name>.map
    };

    // The maps shipped in a Maps directory: one folder per map, listed when it holds both <name>.dat and
    // <name>.map. Sorted A-Z by name, compared case-insensitively (ASCII), ties by the exact name, so the
    // order is the same on every machine. Other folders are skipped; a missing directory gives an empty
    // catalogue.
    class MapCatalog {
    public:
        [[nodiscard]] static MapCatalog scan(const std::filesystem::path& mapsDir);

        [[nodiscard]] const std::vector<MapEntry>& maps() const noexcept { return m_maps; }

    private:
        std::vector<MapEntry> m_maps;
    };

}
