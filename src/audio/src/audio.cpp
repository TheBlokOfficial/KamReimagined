#include <kr/audio/audio.hpp>

#include <miniaudio.h>

#include <utility>

namespace kr::audio {

    namespace {

        constexpr ma_uint32 kNoDeviceChannels = 2;
        constexpr ma_uint32 kNoDeviceSampleRate = 48000;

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

    }

    struct Audio::Impl {
        ma_engine engine{};
        ma_decoder decoder{};
        ma_sound music{};
        bool noDevice = false;
        bool musicLoaded = false;

        void unloadMusic() {
            if (musicLoaded) {
                ma_sound_uninit(&music);
                ma_decoder_uninit(&decoder);
                musicLoaded = false;
            }
        }
    };

    Audio::Audio(std::unique_ptr<Impl> impl) : m_impl(std::move(impl)) {
    }

    Audio::~Audio() {
        if (m_impl) {
            m_impl->unloadMusic();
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
        return {std::unique_ptr<Audio>(new Audio(std::move(impl))), {}};
    }

    std::string Audio::playMusic(const std::filesystem::path& file) {
        m_impl->unloadMusic();
        if (!openDecoder(file, m_impl->decoder)) {
            return "cannot decode music file " + file.string();
        }
        // The decoder is the data source, so the file is streamed, not loaded whole.
        const ma_result result =
            ma_sound_init_from_data_source(&m_impl->engine, &m_impl->decoder, 0, nullptr, &m_impl->music);
        if (result != MA_SUCCESS) {
            ma_decoder_uninit(&m_impl->decoder);
            return std::string("cannot play music file ") + file.string() + ": " +
                   ma_result_description(result);
        }
        m_impl->musicLoaded = true;
        if (ma_sound_start(&m_impl->music) != MA_SUCCESS) {
            m_impl->unloadMusic();
            return "cannot start music file " + file.string();
        }
        return {};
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
