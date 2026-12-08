// Build-time importer of Remake campaign data into our own files (ADR-0003, ADR-0026).
//
// Usage: asset_import [--events] <kamDir> <dataDir> <mission>...
// For each mission name finds Campaigns/<campaign>/<mission>/<mission>.script in the Remake installation and
// writes <dataDir>/unlocks/<campaign>/<mission>.unlock.json (the house locks the script sets), or with
// --events <dataDir>/events/<campaign>/<mission>.events.json (the mission events, only when there are any).
//
// Usage: asset_import --packs <kamDir> <assetsSrc> <outDir>
// Builds the runtime packs and their provenance manifest into <outDir> (ADR-0035). Refuses an install whose
// files differ from assets_src/import/input_files.json.
//
// Usage: asset_import --record-inputs <kamDir> <assetsSrc>
// Rewrites <assetsSrc>/import/input_files.json from the install (only to adopt a new Remake version).

#include <kr/asset_import/campaign_script.hpp>
#include <kr/asset_import/event_script.hpp>
#include <kr/asset_import/input_files.hpp>
#include <kr/asset_import/pack_import.hpp>
#include <kr/asset_import/unlock_script.hpp>
#include <kr/data/json.hpp>
#include <kr/data/mission_events.hpp>
#include <kr/data/mission_script.hpp>
#include <kr/data/mission_unlocks.hpp>

#include <cstdio>
#include <cstring>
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

    bool importMission(const fs::path& kamDir, const fs::path& dataDir, const std::string& mission,
                       bool events) {
        const fs::path missionDir = findMissionDir(kamDir, mission);
        if (missionDir.empty()) {
            std::fprintf(stderr, "asset_import: no Campaigns/*/%s/%s.script in %s\n", mission.c_str(),
                         mission.c_str(), kamDir.string().c_str());
            return false;
        }
        std::ifstream scriptFile(missionDir / (mission + ".script"), std::ios::binary);
        const std::string scriptText((std::istreambuf_iterator<char>(scriptFile)),
                                     std::istreambuf_iterator<char>());
        if (!scriptFile) {
            std::fprintf(stderr, "asset_import: cannot read the %s script\n", mission.c_str());
            return false;
        }
        const kr::asset_import::CampaignScript script = kr::asset_import::readCampaignScript(scriptText);
        if (!script.ok()) {
            std::fprintf(stderr, "asset_import: %s: %s\n", mission.c_str(), script.error.c_str());
            return false;
        }
        const fs::path campaign = missionDir.parent_path().filename();
        std::string output;
        fs::path outputPath;
        if (events) {
            const kr::asset_import::EventImportResult imported =
                kr::asset_import::importMissionEvents(script);
            if (!imported.ok()) {
                std::fprintf(stderr, "asset_import: %s: %s\n", mission.c_str(), imported.error.c_str());
                return false;
            }
            if (imported.events->events.empty()) {
                return true;
            }
            outputPath = dataDir / "events" / campaign / (mission + ".events.json");
            output = kr::data::writeMissionEvents(*imported.events);
        } else {
            const kr::data::MissionReadResult dat = kr::data::readMission(missionDir / (mission + ".dat"));
            if (!dat.ok()) {
                std::fprintf(stderr, "asset_import: cannot read the %s mission files: %s\n", mission.c_str(),
                             dat.message.c_str());
                return false;
            }
            const kr::asset_import::UnlockImportResult imported =
                kr::asset_import::importMissionUnlocks(script, dat.script);
            if (!imported.ok()) {
                std::fprintf(stderr, "asset_import: %s: %s\n", mission.c_str(), imported.error.c_str());
                return false;
            }
            outputPath = dataDir / "unlocks" / campaign / (mission + ".unlock.json");
            output = kr::data::writeMissionUnlocks(*imported.unlocks);
        }
        std::error_code error;
        fs::create_directories(outputPath.parent_path(), error);
        if (!kr::data::writeTextFileAtomic(outputPath, output)) {
            std::fprintf(stderr, "asset_import: cannot write %s\n", outputPath.string().c_str());
            return false;
        }
        return true;
    }

}

int main(int argc, char** argv) {
    if (argc > 1 && std::strcmp(argv[1], "--packs") == 0) {
        if (argc != 5) {
            std::fprintf(stderr, "usage: asset_import --packs <kamDir> <assetsSrc> <outDir>\n");
            return 2;
        }
        const std::string error = kr::asset_import::importPacks(argv[2], argv[3], argv[4]);
        if (!error.empty()) {
            std::fprintf(stderr, "asset_import: %s\n", error.c_str());
            return 1;
        }
        return 0;
    }
    if (argc > 1 && std::strcmp(argv[1], "--record-inputs") == 0) {
        if (argc != 4) {
            std::fprintf(stderr, "usage: asset_import --record-inputs <kamDir> <assetsSrc>\n");
            return 2;
        }
        std::string text;
        std::string error = kr::asset_import::recordInputFiles(argv[2], text);
        const fs::path recordPath = fs::path(argv[3]) / "import" / "input_files.json";
        if (error.empty() && !kr::data::writeTextFileAtomic(recordPath, text)) {
            error = "cannot write " + recordPath.string();
        }
        if (!error.empty()) {
            std::fprintf(stderr, "asset_import: %s\n", error.c_str());
            return 1;
        }
        return 0;
    }
    const bool events = argc > 1 && std::strcmp(argv[1], "--events") == 0;
    const int first = events ? 2 : 1;
    if (argc < first + 3) {
        std::fprintf(stderr, "usage: asset_import [--events] <kamDir> <dataDir> <mission>...\n");
        return 2;
    }
    bool ok = true;
    for (int i = first + 2; i < argc; ++i) {
        ok = importMission(argv[first], argv[first + 1], argv[i], events) && ok;
    }
    return ok ? 0 : 1;
}