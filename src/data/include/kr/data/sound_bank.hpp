#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace kr::data {

    // One mono sound: signed 16-bit samples at `sampleRate`. 8-bit sources are widened.
    struct SoundClip {
        int sampleRate = 0;
        int sourceBits = 0; // 8 or 16 in the file
        std::vector<std::int16_t> samples;

        friend bool operator==(const SoundClip&, const SoundClip&) = default;
    };

    // The effects bank `data/sfx/sounds.dat` of the Remake install (docs/research/kam-remake/sound.md section
    // 1, ADR-0028): RIFF WAV bodies indexed from 1 by Remake's original effect ordinal. The importer reads it
    // and the game loads the result from sounds.krpk (ADR-0035).
    struct SoundBank {
        // clips[i] is sound i + 1; an empty slot has no samples.
        std::vector<SoundClip> clips;
        // The rate in each clip's own WAV header, which is wrong for some sounds; `clips` play at the rate
        // of the props table instead.
        std::vector<int> headerRates;

        friend bool operator==(const SoundBank&, const SoundBank&) = default;

        // Sound `id` (1-based, as in Remake), or null for an id out of range or an empty slot.
        [[nodiscard]] const SoundClip* clip(std::size_t id) const noexcept {
            return id >= 1 && id <= clips.size() && !clips[id - 1].samples.empty() ? &clips[id - 1] : nullptr;
        }
    };

    struct SoundBankResult {
        std::optional<SoundBank> bank;
        std::string error; // empty on success
    };

    [[nodiscard]] SoundBankResult readSoundBank(const std::filesystem::path& file);

    struct SoundClipResult {
        std::optional<SoundClip> clip;
        std::string error;
    };

    // A loose PCM WAV (Remake's `Sounds/UI/ButtonClick.wav`); several channels keep the first.
    [[nodiscard]] SoundClipResult readWavFile(const std::filesystem::path& file);

}
