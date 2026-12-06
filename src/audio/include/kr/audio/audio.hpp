#pragma once

#include <kr/audio/spatial.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace kr::audio {

    using SoundId = std::uint32_t;
    inline constexpr std::size_t kMaxVoices = kSlotCount;
    inline constexpr float kOtherFileFadeSeconds = 2.0F; // Remake's FADE_TIME around a briefing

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

        // The playlist (ADR-0028): `tracks` in play order by name; plays slot 0 and returns an error text,
        // empty on success. A finished track is followed by the next one (wrapping) once updateMusic sees it.
        // Disabling music stops the playlist and enabling it restarts from slot 0, as in Remake.
        [[nodiscard]] std::string startPlaylist(std::vector<std::filesystem::path> tracks);
        // Ignored while the music fades, as in Remake.
        void nextTrack();
        void previousTrack();
        // Shuffle permutes every slot but 0 and keeps the track playing; off restores name order.
        void setMusicShuffle(bool shuffle);
        // File name of the playing track without extension; empty when none plays or music is disabled.
        [[nodiscard]] std::string musicTitle() const;
        // Once per frame with the frame's wall-clock seconds: ends fades and polls for a finished track once
        // a second, so the gap between tracks is up to 1 s like in Remake.
        void updateMusic(float seconds);
        // Slides the music (not the effects) to silence, or back to full, over `seconds`; victory, defeat and
        // peace sounds use it (Remake: 2 s). The track keeps running while faded.
        void fadeMusic(float seconds);
        void unfadeMusic(float seconds);

        // Streams another file (a campaign briefing) on its own stream at the effects volume, as Remake does:
        // the music fades out over kOtherFileFadeSeconds, the file starts half way through the fade, the
        // music pauses once faded and, when the file ends or is stopped, resumes the same track with a fade
        // in. A file asked for while one plays replaces it. Returns an error text, empty on success; on
        // failure the music is left alone.
        [[nodiscard]] std::string pauseMusicToPlayFile(const std::filesystem::path& file);
        void stopOtherFile();

        // Disabled music is silent; enabling it plays the loaded track from its start. A track loaded while
        // disabled stays silent until enabled.
        void setMusicEnabled(bool enabled);

        // Stores a mono 16-bit sound (the samples are copied) and returns its handle. Registered once, played
        // many times.
        [[nodiscard]] SoundId addSound(std::span<const std::int16_t> mono, int sampleRate);
        // Plays a stored sound on the effects bus, without position or falloff (menu and panel clicks). A
        // handle that was never returned is ignored; with all kMaxVoices busy the sound is dropped, as in
        // Remake.
        // `gain` above 1 is allowed; the final level is clamped to 1.
        void playSound(SoundId sound, float gain = 1.0F);

        // Where world sounds are heard from: the viewport centre in tiles, kListenerHeight above the ground.
        void setListener(float tileX, float tileY);
        // Plays a stored sound at a tile with falloff and pan, gain 0..kMaxGain. Not started (false) when the
        // tile is kCutDistance or more from the listener, or when no slot is free; there is no stealing.
        bool playSoundAt(SoundId sound, float tileX, float tileY, float gain = 1.0F);
        // Sounds still playing, finished ones not counted; at most kMaxVoices.
        [[nodiscard]] std::size_t activeSounds();

        // Gain 0..1 (clamped) of the music and effects buses; applies to what already plays.
        void setMusicVolume(float gain);
        void setSfxVolume(float gain);
        [[nodiscard]] float musicVolume() const;
        [[nodiscard]] float sfxVolume() const;

        // Renders the next frames of the mix, interleaved stereo float, for an Audio made with noDevice. The
        // buffer size must be a multiple of two. Returns the frames written (0 with a device).
        std::uint64_t mixFrames(std::span<float> interleavedStereo);

    private:
        struct Impl;
        std::string playCurrentTrack();
        void startOtherFile();
        bool startVoice(SoundId sound, const std::optional<std::pair<float, float>>& at, float gain);
        explicit Audio(std::unique_ptr<Impl> impl);

        std::unique_ptr<Impl> m_impl;
    };

}
