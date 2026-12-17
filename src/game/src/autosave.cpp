#include <kr/game/autosave.hpp>

#include <exception>
#include <string>
#include <system_error>

namespace kr::game {

    namespace {
        constexpr const char* kAutosaveStem = "autosave";
        constexpr const char* kSaveExtension = ".krsave";
    }

    std::string autosaveName(int index) {
        const std::string number = std::to_string(index);
        return kAutosaveStem + (number.size() < 2 ? "0" + number : number);
    }

    std::vector<AutosaveStep> autosaveRotation(int count) {
        std::vector<AutosaveStep> steps;
        if (count < 1) {
            return steps;
        }
        steps.push_back({.from = autosaveName(count), .to = {}});
        for (int index = count; index > 1; --index) {
            steps.push_back({.from = autosaveName(index - 1), .to = autosaveName(index)});
        }
        steps.push_back({.from = kAutosaveStem, .to = autosaveName(1)});
        return steps;
    }

    bool writeNamedSave(const std::filesystem::path& savesDir, const std::string& name,
                        const content::SaveFile& save) {
        std::error_code error;
        std::filesystem::create_directories(savesDir, error);
        return content::writeSave(savesDir / (name + kSaveExtension), save);
    }

    bool writeAutosave(const std::filesystem::path& savesDir, const content::SaveFile& save, int count) {
        std::error_code error;
        std::filesystem::create_directories(savesDir, error);
        if (!content::writeSave(savesDir / (std::string(kAutosaveStem) + kSaveExtension), save)) {
            return false;
        }
        for (const AutosaveStep& step : autosaveRotation(count)) {
            const std::filesystem::path from = savesDir / (step.from + kSaveExtension);
            if (step.to.empty()) {
                std::filesystem::remove(from, error);
            } else if (std::filesystem::exists(from, error)) {
                std::filesystem::rename(from, savesDir / (step.to + kSaveExtension), error);
            }
        }
        return true;
    }

    std::string diagnosticSaveName(std::uint64_t tick, std::int64_t saveTime) {
        return "desync_" + std::to_string(tick) + "_" + std::to_string(saveTime);
    }

    DiagnosticSaveResult writeDiagnosticSave(const std::filesystem::path& savesDir, std::uint64_t tick,
                                             const content::SaveFile& save) {
        DiagnosticSaveResult result;
        // The match is already frozen when this runs, so nothing may escape and end the game.
        try {
            result.path = savesDir / (diagnosticSaveName(tick, save.header.saveTime) + kSaveExtension);
            std::error_code error;
            std::filesystem::create_directories(savesDir, error);
            if (error) {
                result.error = "cannot create the folder: " + error.message();
            } else if (!content::writeSave(result.path, save)) {
                result.error = "the file could not be written";
            }
        } catch (const std::exception& error) {
            result.error = error.what();
        }
        return result;
    }

}
