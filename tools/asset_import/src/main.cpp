// Build-time importer of Remake campaign data into our own files (ADR-0003, ADR-0026).
//
// Usage: asset_import <kamDir> <dataDir> <mission>...
// For each mission name finds Campaigns/<campaign>/<mission>/<mission>.script in the Remake installation and
// writes <dataDir>/unlocks/<campaign>/<mission>.unlock.json (the house locks the script sets).

#include <kr/asset_import/unlock_script.hpp>
#include <kr/data/json.hpp>
#include <kr/data/mission_script.hpp>
#include <kr/data/mission_unlocks.hpp>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>

namespace fs = std::filesystem;

namespace {

    // The first campaign folder that holds the mission, or empty.
    fs::path findMissionDir(const fs::path& kamDir, const std::string& mission) {
        std::error_code error;
        for (const fs::directory_entry& campaign : fs::directory_iterator(kamDir / "Campaigns", error)) {
            const fs::path candidate = campaign.path() / mission;
            if (fs::is_regular_file(candidate / (mission + ".script"), error)) {
                return candidate;
            }
        }
        return {};
    }

    bool importMission(const fs::path& kamDir, const fs::path& dataDir, const std::string& mission) {
        const fs::path missionDir = findMissionDir(kamDir, mission);
        if (missionDir.empty()) {
            std::fprintf(stderr, "asset_import: no Campaigns/*/%s/%s.script in %s\n", mission.c_str(),
                         mission.c_str(), kamDir.string().c_str());
            return false;
        }
        std::ifstream scriptFile(missionDir / (mission + ".script"), std::ios::binary);
        const std::string scriptText((std::istreambuf_iterator<char>(scriptFile)),
                                     std::istreambuf_iterator<char>());
        const kr::data::MissionReadResult dat = kr::data::readMission(missionDir / (mission + ".dat"));
        if (!scriptFile || !dat.ok()) {
            std::fprintf(stderr, "asset_import: cannot read the %s mission files: %s\n", mission.c_str(),
                         dat.message.c_str());
            return false;
        }
        const kr::asset_import::UnlockImportResult imported =
            kr::asset_import::importMissionUnlocks(scriptText, dat.script);
        if (!imported.ok()) {
            std::fprintf(stderr, "asset_import: %s: %s\n", mission.c_str(), imported.error.c_str());
            return false;
        }
        const fs::path output =
            dataDir / "unlocks" / missionDir.parent_path().filename() / (mission + ".unlock.json");
        std::error_code error;
        fs::create_directories(output.parent_path(), error);
        if (!kr::data::writeTextFileAtomic(output, kr::data::writeMissionUnlocks(*imported.unlocks))) {
            std::fprintf(stderr, "asset_import: cannot write %s\n", output.string().c_str());
            return false;
        }
        return true;
    }

}

int main(int argc, char** argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: asset_import <kamDir> <dataDir> <mission>...\n");
        return 2;
    }
    bool ok = true;
    for (int i = 3; i < argc; ++i) {
        ok = importMission(argv[1], argv[2], argv[i]) && ok;
    }
    return ok ? 0 : 1;
}
