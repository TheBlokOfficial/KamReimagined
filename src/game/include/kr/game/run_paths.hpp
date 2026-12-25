#pragma once

#include <filesystem>

namespace kr::game {

    // Where a run finds its files and writes its own. The defaults are relative to the current directory;
    // app sets every path to the same name next to the executable, so the game does not depend on where it
    // was started from. None is a command-line option.
    struct RunPaths {
        // The game's own data files (terrain kinds, UI and sound tables) and the asset packs.
        std::filesystem::path dataDir = "data";
        // The shipped maps and multiplayer maps, one folder per map.
        std::filesystem::path mapsDir = "Maps";
        std::filesystem::path mapsMpDir = "MapsMP";
        // The maps downloaded from hosts in the lobby, one folder per map; created by the first download.
        std::filesystem::path mapsDlDir = "MapsDL";
        // The campaigns, one folder per campaign.
        std::filesystem::path campaignsDir = "Campaigns";
        // The settings file and the single-player and multiplayer save directories.
        std::filesystem::path settingsPath = "settings.json";
        std::filesystem::path savesDir = "Saves";
        std::filesystem::path savesMpDir = "SavesMP";
    };

}
