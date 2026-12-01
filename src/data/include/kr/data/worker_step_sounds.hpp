#pragma once

#include <kr/data/json.hpp>
#include <kr/data/unit_dat.hpp>

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace kr::data {

    // Worker step sounds (assets_src/sound/worker_steps.json, ADR-0028): the steps of a unit's animated work
    // stay that play a sound, as Remake's TKMUnitActionStay.MakeSound (KM_UnitActionStay.pas:68-94).
    //
    // File format:
    //   {"units": {"builder": [{"anim": "work", "steps": [3], "effect": 7, "gainPercent": 100}],
    //              "woodcutter": [{"anim": "work", "steps": [0], "directions": ["n"], ...}], ...}}
    // `anim` is "work", "work1" or "work2"; `steps` are AnimStep mod the animation's frame count, as
    // MakeSound sees it (before the tick's increment); `directions` (optional, not empty) limits the entry to
    // those facings, "n".."nw"; `effect` is the sounds.dat ordinal (1..73). The sim reads only the trigger
    // columns (unit, anim, steps, directions); the effect and gain are presentation. "comment" is ignored.
    struct WorkerStepSound {
        UnitAction anim = UnitAction::Work;
        std::vector<std::uint8_t> steps;
        std::uint8_t directions = 0xFF; // bit d: UnitDirection d
        std::uint8_t effect = 0;
        std::uint16_t gainPercent = 100;
    };

    // A step of a work stay that plays a worker step sound: the trigger columns of a WorkerStepSound.
    struct WorkerSoundStep {
        UnitAction anim = UnitAction::Work;
        std::uint8_t step = 0;
        std::uint8_t directions = 0xFF; // bit d: UnitDirection d

        [[nodiscard]] bool matches(UnitAction action, std::uint8_t at, UnitDirection facing) const noexcept {
            return anim == action && step == at && (directions >> static_cast<unsigned>(facing) & 1U) != 0;
        }
    };

    struct WorkerStepSoundTable {
        std::map<std::string, std::vector<WorkerStepSound>, std::less<>> units; // by unit type key
    };

    struct WorkerStepSoundsResult {
        WorkerStepSoundTable table; // meaningful only when ok()
        JsonError error;
        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    [[nodiscard]] WorkerStepSoundsResult parseWorkerStepSounds(std::string_view json);

    // Reads `path` from disk and parses it; the error's `file` is set to the path.
    [[nodiscard]] WorkerStepSoundsResult readWorkerStepSounds(const std::filesystem::path& path);

}
