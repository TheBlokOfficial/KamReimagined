#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace kr::data {

    // The <name>.txt of a map folder: a keyword line, then for most keywords one value line, blank lines
    // between (main-menu recon m7-map.md, in git history). Keywords are case-insensitive, unknown ones are
    // skipped. A description is either a literal or a LIBX id; setting one drops the other, as in Remake.
    struct MapInfoFile {
        std::string smallDesc;
        std::string bigDesc;
        int smallDescLibx = -1; // id in <name>.<code>.libx, -1 none
        int bigDescLibx = -1;
        std::string author;
        std::string version;
        bool playableAsSp = false;
        bool special = false;
        bool coop = false;                // SetCoop: a cooperative map, which gets no default goals
        bool blockColorSelection = false; // the flag colour of the map's author cannot be changed
        // BlockTeamSelection, or SetCoop which implies it as in Remake: the lobby offers no teams and the
        // map's own alliances stand.
        bool blockTeamSelection = false;
        // BlockFullMapPreview, or SetCoop which implies it as in Remake: the lobby preview shows only what
        // the human locations see.
        bool blockFullMapPreview = false;
    };

    [[nodiscard]] MapInfoFile parseMapInfo(std::string_view utf8);

    // nullopt when the file is missing or unreadable.
    [[nodiscard]] std::optional<MapInfoFile> readMapInfo(const std::filesystem::path& path);

}
