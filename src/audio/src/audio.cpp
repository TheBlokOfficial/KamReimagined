#include <kr/audio/audio.hpp>
#include <kr/audio/playlist.hpp>

#include <miniaudio.h>

#include <algorithm>
#include <chrono>
#include <utility>
#include <vector>

namespace kr::audio {

    namespace {

        constexpr ma_uint32 kNoDeviceChannels = 2;
        constexpr ma_uint32 kNoDeviceSampleRate = 48000;
        constexpr float kTrackPollSeconds = 1.0F; // Remake checks for a finished track once a second

        // A fresh order each time shuffle is switched on; presentation only, so the wall clock is fine.
        std::uint32_t shuffleSeed() {
            return static_cast<std::uint32_t>(std::chrono::steady_clock::now().time_since_epoch().count());
        }

        // Remake's music is mostly MPEG Layer II (.mp2), which dr_mp3 decodes but whose autodetection by file
        // extension does not know. Autodetection first, then the MP3 decoder forced.
        bool initDecoder(const std::filesystem::path& file, const ma_decoder_config& config,
                         ma_decoder& decoder) {
#ifdef _WIN32
            return ma_decoder_init_file_w(file.c_str(), &config, &decoder) ==
                   MA_SUCCESS; // wide: non-ASCII paths
#else
            return ma_decoder_init_file(file.c_str(), &config, &decoder) == MA_SUCCESS;
#endif
        }

        bool openDecoder(const std::filesystem::path& file, ma_decoder& decoder) {
            ma_decoder_config config = ma_decoder_config_init_default();
            if (initDecoder(file, config, decoder)) {
                return true;
            }
            config.encodingFormat = ma_encoding_format_mp3;
            return initDecoder(file, config, decoder);
        }

        // The decoder is the data source, so the file is streamed, not loaded whole. The sound is not
        // started.
        std::string openStream(ma_engine& engine, const std::filesystem::path& file, ma_sound_group& group,
                               ma_decoder& decoder, ma_sound& sound) {
            if (!openDecoder(file, decoder)) {
                return "cannot decode file " + file.string();
            }
            const ma_result result = ma_sound_init_from_data_source(
                &engine, &decoder, MA_SOUND_FLAG_NO_SPATIALIZATION, &group, &sound);
            if (result != MA_SUCCESS) {
                ma_decoder_uninit(&decoder);
                return std::string("cannot play file ") + file.string() + ": " +
                       ma_result_description(result);
            }
            return {};
        }

    }

    namespace {

        struct StoredSound {
            std::vector<std::int16_t> samples;
            int sampleRate = 0;
        };

        // One playing effect: its own cursor over the stored samples.
        struct Voice {
            ma_audio_buffer buffer{};
            ma_sound sound{};
            bool bufferReady = false;
            bool soundReady = false;

            Voice() = default;
            Voice(const Voice&) = delete;
            Voice& operator=(const Voice&) = delete;
            ~Voice() {
                if (soundReady) {
                    ma_sound_uninit(&sound);
                }
                if (bufferReady) {
                    ma_audio_buffer_uninit(&buffer);
                }
            }
        };

    }

    struct Audio::Impl {
        ma_engine engine{};
        std::vector<StoredSound> sounds;
        std::vector<std::unique_ptr<Voice>> voices;
        // One group per bus, so each volume is one call and applies to what already plays.
        ma_sound_group musicGroup{};
        ma_sound_group sfxGroup{};
        ma_decoder decoder{};
        ma_sound music{};
        bool noDevice = false;
        bool musicLoaded = false;
        bool musicEnabled = true;
        bool groupsReady = false;
        float listenerX = 0.0F;
        float listenerY = 0.0F;
        // The playlist: files in name order, the order over them, and Remake's once-a-second poll for a
        // track that ended.
        std::vector<std::filesystem::path> tracks;
        Playlist playlist{0};
        bool shuffle = false;
        float pollSeconds = 0.0F;
        // Remake's fade states; the track keeps playing under a fade.
        enum class Fade : std::uint8_t { None, Out, Faded, In };
        Fade fade = Fade::None;
        float fadeSeconds = 0.0F;
        float fadeLength = 0.0F;
        // The other file (a briefing) on the effects bus, so it plays at the effects volume as in Remake.
        ma_decoder otherDecoder{};
        ma_sound other{};
        bool otherLoaded = false;
        bool otherWaiting = false;  // loaded, starts half way through the music's fade out
        bool fadedForOther = false; // the music faded for the other file and comes back once it ends

        void unloadMusic() {
            if (musicLoaded) {
                ma_sound_uninit(&music);
                ma_decoder_uninit(&decoder);
                musicLoaded = false;
            }
        }

        void unloadOther() {
            if (otherLoaded) {
                ma_sound_uninit(&other);
                ma_decoder_uninit(&otherDecoder);
                otherLoaded = false;
            }
            otherWaiting = false;
        }
    };

    Audio::Audio(std::unique_ptr<Impl> impl) : m_impl(std::move(impl)) {
    }

    Audio::~Audio() {
        if (m_impl) {
            m_impl->voices.clear(); // before the groups and the engine they play on
            m_impl->unloadMusic();
            m_impl->unloadOther();
            if (m_impl->groupsReady) {
                ma_sound_group_uninit(&m_impl->musicGroup);
                ma_sound_group_uninit(&m_impl->sfxGroup);
            }
            ma_engine_uninit(&m_impl->engine);
        }
    }

    Audio::CreateResult Audio::create(const AudioConfig& config) {
        auto impl = std::make_unique<Impl>();
        impl->noDevice = config.noDevice;
        ma_engine_config engineConfig = ma_engine_config_init();
        if (config.noDevice) {
            engineConfig.noDevice = MA_TRUE;
            engineConfig.channels = kNoDeviceChannels;
            engineConfig.sampleRate = kNoDeviceSampleRate;
        }
        const ma_result result = ma_engine_init(&engineConfig, &impl->engine);
        if (result != MA_SUCCESS) {
            return {nullptr, std::string("audio engine failed to start: ") + ma_result_description(result)};
        }
        for (ma_sound_group* group : {&impl->musicGroup, &impl->sfxGroup}) {
            if (const ma_result groupResult = ma_sound_group_init(&impl->engine, 0, nullptr, group);
                groupResult != MA_SUCCESS) {
                if (group == &impl->sfxGroup) {
                    ma_sound_group_uninit(&impl->musicGroup);
                }
                ma_engine_uninit(&impl->engine);
                return {nullptr,
                        std::string("audio groups failed to start: ") + ma_result_description(groupResult)};
            }
        }
        // The buses are not placed in the world: only the voices on them are, and a moving listener must not
        // pan or fade the music or the clicks through their group.
        ma_sound_group_set_spatialization_enabled(&impl->musicGroup, MA_FALSE);
        ma_sound_group_set_spatialization_enabled(&impl->sfxGroup, MA_FALSE);
        impl->groupsReady = true;
        return {std::unique_ptr<Audio>(new Audio(std::move(impl))), {}};
    }

    std::string Audio::playMusic(const std::filesystem::path& file) {
        m_impl->unloadMusic();
        if (std::string error =
                openStream(m_impl->engine, file, m_impl->musicGroup, m_impl->decoder, m_impl->music);
            !error.empty()) {
            return error;
        }
        m_impl->musicLoaded = true;
        // Disabled music stays loaded and silent, so enabling it later starts it from the beginning.
        if (m_impl->musicEnabled && ma_sound_start(&m_impl->music) != MA_SUCCESS) {
            m_impl->unloadMusic();
            return "cannot start music file " + file.string();
        }
        return {};
    }

    void Audio::setMusicEnabled(bool enabled) {
        if (enabled == m_impl->musicEnabled) {
            return;
        }
        m_impl->musicEnabled = enabled;
        if (!m_impl->tracks.empty()) {
            // Remake: off stops the playlist, on starts it again from the menu track.
            if (enabled) {
                m_impl->playlist.start();
                if (const std::string error = playCurrentTrack(); !error.empty()) {
                    m_impl->playlist.stop();
                }
            } else {
                m_impl->playlist.stop();
                m_impl->unloadMusic();
            }
            return;
        }
        if (!m_impl->musicLoaded) {
            return;
        }
        if (enabled) {
            ma_sound_seek_to_pcm_frame(&m_impl->music, 0);
            ma_sound_start(&m_impl->music);
        } else {
            ma_sound_stop(&m_impl->music);
        }
    }

    std::string Audio::startPlaylist(std::vector<std::filesystem::path> tracks) {
        m_impl->tracks = std::move(tracks);
        m_impl->playlist = Playlist(m_impl->tracks.size());
        m_impl->pollSeconds = 0.0F;
        if (m_impl->shuffle) {
            m_impl->playlist.shuffle(shuffleSeed());
        }
        m_impl->playlist.start();
        return playCurrentTrack();
    }

    std::string Audio::playCurrentTrack() {
        if (!m_impl->playlist.active()) {
            return {};
        }
        return playMusic(m_impl->tracks[m_impl->playlist.track()]);
    }

    void Audio::nextTrack() {
        // Remake ignores the buttons while the music fades.
        if (!m_impl->playlist.active() || m_impl->fade != Impl::Fade::None) {
            return;
        }
        m_impl->playlist.next();
        playCurrentTrack();
        m_impl->pollSeconds = 0.0F;
    }

    void Audio::previousTrack() {
        if (!m_impl->playlist.active() || m_impl->fade != Impl::Fade::None) {
            return;
        }
        m_impl->playlist.previous();
        playCurrentTrack();
        m_impl->pollSeconds = 0.0F;
    }

    void Audio::setMusicShuffle(bool shuffle) {
        if (shuffle == m_impl->shuffle) {
            return;
        }
        m_impl->shuffle = shuffle;
        if (shuffle) {
            m_impl->playlist.shuffle(shuffleSeed());
        } else {
            m_impl->playlist.unshuffle();
        }
    }

    std::string Audio::musicTitle() const {
        if (!m_impl->playlist.active() || !m_impl->musicEnabled) {
            return {};
        }
        return m_impl->tracks[m_impl->playlist.track()].stem().string();
    }

    void Audio::updateMusic(float seconds) {
        Impl& impl = *m_impl;
        if (impl.fade == Impl::Fade::Out || impl.fade == Impl::Fade::In) {
            impl.fadeSeconds += seconds;
            if (impl.fade == Impl::Fade::Out && impl.otherWaiting &&
                impl.fadeSeconds > impl.fadeLength / 2.0F) {
                startOtherFile(); // half way through the fade, as in Remake
            }
            if (impl.fadeSeconds >= impl.fadeLength) {
                impl.fade = impl.fade == Impl::Fade::Out ? Impl::Fade::Faded : Impl::Fade::None;
                // Remake pauses the faded music for the other file and resumes it at the same place.
                if (impl.fade == Impl::Fade::Faded && impl.fadedForOther && impl.musicLoaded) {
                    ma_sound_stop(&impl.music);
                }
            }
        }
        if (impl.fadedForOther && impl.fade == Impl::Fade::Faded &&
            (!impl.otherLoaded || ma_sound_at_end(&impl.other) != MA_FALSE)) {
            impl.fadedForOther = false;
            impl.unloadOther();
            if (impl.musicLoaded && impl.musicEnabled) {
                ma_sound_start(&impl.music);
            }
            unfadeMusic(kOtherFileFadeSeconds);
        }
        // The next track is polled once a second, so it follows the end after up to a second of silence.
        impl.pollSeconds += seconds;
        if (impl.pollSeconds < kTrackPollSeconds) {
            return;
        }
        impl.pollSeconds = 0.0F;
        if (impl.fade == Impl::Fade::None && impl.musicEnabled && impl.playlist.active() && !musicPlaying()) {
            impl.playlist.next();
            playCurrentTrack();
        }
    }

    void Audio::fadeMusic(float seconds) {
        Impl& impl = *m_impl;
        if (impl.fade == Impl::Fade::Out || impl.fade == Impl::Fade::Faded) {
            return;
        }
        impl.fade = Impl::Fade::Out;
        impl.fadeSeconds = 0.0F;
        impl.fadeLength = seconds;
        ma_sound_group_set_fade_in_milliseconds(&impl.musicGroup, -1.0F, 0.0F,
                                                static_cast<ma_uint64>(seconds * 1000.0F));
    }

    void Audio::unfadeMusic(float seconds) {
        Impl& impl = *m_impl;
        if (impl.fade == Impl::Fade::None || impl.fade == Impl::Fade::In) {
            return;
        }
        impl.fade = Impl::Fade::In;
        impl.fadeSeconds = 0.0F;
        impl.fadeLength = seconds;
        ma_sound_group_set_fade_in_milliseconds(&impl.musicGroup, -1.0F, 1.0F,
                                                static_cast<ma_uint64>(seconds * 1000.0F));
    }

    std::string Audio::pauseMusicToPlayFile(const std::filesystem::path& file) {
        Impl& impl = *m_impl;
        impl.unloadOther();
        // Opened before any fade, so a file that cannot play leaves the music alone, as Remake's check that
        // the file exists does.
        if (std::string error = openStream(impl.engine, file, impl.sfxGroup, impl.otherDecoder, impl.other);
            !error.empty()) {
            return error;
        }
        impl.otherLoaded = true;
        if (impl.fade == Impl::Fade::None || impl.fade == Impl::Fade::In) {
            fadeMusic(kOtherFileFadeSeconds);
            impl.otherWaiting = true;
        } else if (impl.fade == Impl::Fade::Faded || impl.fadedForOther) {
            startOtherFile(); // the music is already silent or going for another file: switch at once
        } else {
            impl.otherWaiting = true; // a fade out for something else is under way; start half way through it
        }
        return {};
    }

    void Audio::startOtherFile() {
        Impl& impl = *m_impl;
        impl.otherWaiting = false;
        impl.fadedForOther = true;
        if (impl.fade == Impl::Fade::Faded && impl.musicLoaded) {
            ma_sound_stop(&impl.music); // faded for something else: paused now, as the fade end would
        }
        if (ma_sound_start(&impl.other) != MA_SUCCESS) {
            impl.unloadOther(); // counts as ended, so the music comes back
        }
    }

    void Audio::stopOtherFile() {
        Impl& impl = *m_impl;
        if (impl.otherWaiting) {
            impl.fadedForOther = true; // the music fading for a file that never started comes back too
        }
        impl.unloadOther();
    }

    SoundId Audio::addSound(std::span<const std::int16_t> mono, int sampleRate) {
        m_impl->sounds.push_back({{mono.begin(), mono.end()}, sampleRate});
        return static_cast<SoundId>(m_impl->sounds.size() - 1);
    }

    std::size_t Audio::activeSounds() {
        std::erase_if(m_impl->voices, [](const std::unique_ptr<Voice>& voice) {
            return ma_sound_at_end(&voice->sound) != MA_FALSE;
        });
        return m_impl->voices.size();
    }

    // `at` set: a world sound with falloff and pan; empty: a click, with neither.
    bool Audio::startVoice(SoundId sound, const std::optional<std::pair<float, float>>& at, float gain) {
        if (sound >= m_impl->sounds.size() || m_impl->sounds[sound].samples.empty()) {
            return false;
        }
        const float distance =
            at ? distance2d(at->first, at->second, m_impl->listenerX, m_impl->listenerY) : 0.0F;
        if (!admit(activeSounds(), at.has_value(), distance)) {
            return false;
        }
        const StoredSound& stored = m_impl->sounds[sound];
        auto voice = std::make_unique<Voice>();
        ma_audio_buffer_config config = ma_audio_buffer_config_init(ma_format_s16, 1, stored.samples.size(),
                                                                    stored.samples.data(), nullptr);
        config.sampleRate = static_cast<ma_uint32>(stored.sampleRate);
        if (ma_audio_buffer_init(&config, &voice->buffer) != MA_SUCCESS) {
            return false;
        }
        voice->bufferReady = true;
        if (ma_sound_init_from_data_source(&m_impl->engine, &voice->buffer,
                                           at ? 0 : MA_SOUND_FLAG_NO_SPATIALIZATION, &m_impl->sfxGroup,
                                           &voice->sound) != MA_SUCCESS) {
            return false;
        }
        voice->soundReady = true;
        if (at) {
            // Tile x is X, tile y is Y, the ground is Z = 0 (the listener looks down from kListenerHeight).
            ma_sound_set_attenuation_model(&voice->sound, ma_attenuation_model_inverse);
            ma_sound_set_rolloff(&voice->sound, kRolloff);
            ma_sound_set_min_distance(&voice->sound, kReferenceDistance);
            ma_sound_set_max_distance(&voice->sound, kMaxDistance);
            ma_sound_set_min_gain(&voice->sound, 0.0F);
            ma_sound_set_max_gain(&voice->sound, 1.0F);
            ma_sound_set_position(&voice->sound, at->first, at->second, 0.0F);
        }
        const float attenuation = at ? distanceAttenuation(std::hypot(distance, kListenerHeight)) : 1.0F;
        ma_sound_set_volume(&voice->sound,
                            clampedGain(gain, sfxVolume(), attenuation) * (at ? kPanCompensation : 1.0F));
        if (ma_sound_start(&voice->sound) != MA_SUCCESS) {
            return false;
        }
        m_impl->voices.push_back(std::move(voice));
        return true;
    }

    void Audio::playSound(SoundId sound, float gain) {
        startVoice(sound, std::nullopt, gain);
    }

    void Audio::setListener(float tileX, float tileY) {
        m_impl->listenerX = tileX;
        m_impl->listenerY = tileY;
        ma_engine_listener_set_position(&m_impl->engine, 0, tileX, tileY, kListenerHeight);
    }

    bool Audio::playSoundAt(SoundId sound, float tileX, float tileY, float gain) {
        return startVoice(sound, std::pair{tileX, tileY}, gain);
    }

    void Audio::setMusicVolume(float gain) {
        ma_sound_group_set_volume(&m_impl->musicGroup, std::clamp(gain, 0.0F, 1.0F));
    }

    void Audio::setSfxVolume(float gain) {
        ma_sound_group_set_volume(&m_impl->sfxGroup, std::clamp(gain, 0.0F, 1.0F));
    }

    float Audio::musicVolume() const {
        return ma_sound_group_get_volume(&m_impl->musicGroup);
    }

    float Audio::sfxVolume() const {
        return ma_sound_group_get_volume(&m_impl->sfxGroup);
    }

    void Audio::stopMusic() {
        m_impl->unloadMusic();
    }

    bool Audio::musicPlaying() const {
        return m_impl->musicLoaded && ma_sound_is_playing(&m_impl->music) != MA_FALSE &&
               ma_sound_at_end(&m_impl->music) == MA_FALSE;
    }

    std::uint64_t Audio::mixFrames(std::span<float> interleavedStereo) {
        if (!m_impl->noDevice) {
            return 0;
        }
        ma_uint64 framesRead = 0;
        ma_engine_read_pcm_frames(&m_impl->engine, interleavedStereo.data(), interleavedStereo.size() / 2,
                                  &framesRead);
        return framesRead;
    }

}
