#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string>

namespace kr::audio {

    struct AudioConfig {
        // No sound device: nothing is played, and the caller pulls the mix with Audio::mixFrames. Used by
        // tests and later by a caller that owns its own duplex device (voice chat, ADR-0028).
        bool noDevice = false;
    };

    // The game's sound engine (ADR-0028). Called from the frame thread only; the device thread is internal.
    // This slice plays one music track; effects, groups and playlists join it later.
    class Audio {
    public:
        struct CreateResult {
            std::unique_ptr<Audio> audio;
            std::string error; // empty on success

            [[nodiscard]] bool ok() const noexcept { return audio != nullptr; }
        };

        // Fails (with a message) when the engine or its device cannot start; the game then runs without
        // sound.
        [[nodiscard]] static CreateResult create(const AudioConfig& config);

        ~Audio();
        Audio(const Audio&) = delete;
        Audio& operator=(const Audio&) = delete;

        // Streams a music file (Remake's .mp2 and .mp3 tracks) and replaces the track playing. Returns an
        // error text, empty on success; on failure the previous track is stopped and nothing plays.
        [[nodiscard]] std::string playMusic(const std::filesystem::path& file);
        void stopMusic();
        // True from a successful playMusic until the track ends or stopMusic.
        [[nodiscard]] bool musicPlaying() const;

        // Renders the next frames of the mix, interleaved stereo float, for an Audio made with noDevice. The
        // buffer size must be a multiple of two. Returns the frames written (0 with a device).
        std::uint64_t mixFrames(std::span<float> interleavedStereo);

    private:
        struct Impl;
        explicit Audio(std::unique_ptr<Impl> impl);

        std::unique_ptr<Impl> m_impl;
    };

}
