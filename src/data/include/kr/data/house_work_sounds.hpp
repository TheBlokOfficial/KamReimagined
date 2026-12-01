#pragma once

#include <kr/data/house_dat.hpp>
#include <kr/data/json.hpp>

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace kr::data {

    // House work sounds (assets_src/sound/house_work.json, ADR-0028): the steps of a house's work animation
    // that play a sound, as Remake's TKMHouse.MakeSound (KM_Houses.pas:2077-2115).
    //
    // File format:
    //   {"houses": {"mill": [{"work": "work2", "steps": [0], "effect": 10, "gainPercent": 100}], ...}}
    // `work` is "work1".."work5"; `steps` are WorkAnimStep mod the animation's frame count, as MakeSound sees
    // it (before the tick's increment); `effect` is the sounds.dat ordinal (1..73). The sim reads only the
    // trigger columns (house, work, steps); the effect and gain are presentation. "comment" is ignored.
    // Optional "beastNoises": {"swine_farm": [16, 17, 18, 19], ...}: the effects one of which a beast of a
    // breeding house plays at random (Remake's TKMHouseSwineStable.MakeSound); the sim times the noise.
    struct HouseWorkSound {
        HouseAction work = HouseAction::Work1;
        std::vector<std::uint8_t> steps;
        std::uint8_t effect = 0;
        std::uint16_t gainPercent = 100;
    };

    struct HouseWorkSoundTable {
        std::map<std::string, std::vector<HouseWorkSound>, std::less<>> houses; // by house type key
        // By house type key, never empty: the beast noise effects (sounds.dat ordinals).
        std::map<std::string, std::vector<std::uint8_t>, std::less<>> beastNoises;
    };

    struct HouseWorkSoundsResult {
        HouseWorkSoundTable table; // meaningful only when ok()
        JsonError error;
        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    [[nodiscard]] HouseWorkSoundsResult parseHouseWorkSounds(std::string_view json);

    // Reads `path` from disk and parses it; the error's `file` is set to the path.
    [[nodiscard]] HouseWorkSoundsResult readHouseWorkSounds(const std::filesystem::path& path);

}
