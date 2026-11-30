// Music decoding. The track cases run only when KR_KAM_REMAKE_DIR points at a KaM Remake installation
// (ADR-0028 slice A1: miniaudio's dr_mp3 must decode Remake's Layer II .mp2 tracks).

#include <kr/audio/audio.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <vector>

namespace fs = std::filesystem;

using kr::audio::Audio;

namespace {

    fs::path kamRemakeDir() {
        const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
        return dir != nullptr ? fs::path(dir) : fs::path();
    }

    std::unique_ptr<Audio> silentAudio() {
        auto created = Audio::create({.noDevice = true});
        REQUIRE(created.ok());
        return std::move(created.audio);
    }

    // Peak sample of the next `frames` frames of the mix.
    float mixedPeak(Audio& audio, std::size_t frames) {
        std::vector<float> buffer(frames * 2);
        REQUIRE(audio.mixFrames(buffer) == frames);
        float peak = 0.0F;
        for (const float sample : buffer) {
            peak = std::max(peak, std::fabs(sample));
        }
        return peak;
    }

    void requireTrackDecodes(const fs::path& track) {
        auto audio = silentAudio();
        REQUIRE(audio->playMusic(track).empty());
        REQUIRE(audio->musicPlaying());
        // Two seconds at 48 kHz: past the intro silence of any track is not needed, any sound proves
        // decoding.
        REQUIRE(mixedPeak(*audio, 96000) > 0.001F);
        audio->stopMusic();
        REQUIRE_FALSE(audio->musicPlaying());
    }

}

TEST_CASE("a missing music file is an error, not a crash", "[audio]") {
    auto audio = silentAudio();
    REQUIRE_FALSE(audio->playMusic("no/such/track.mp2").empty());
    REQUIRE_FALSE(audio->musicPlaying());
}

TEST_CASE("Remake's MPEG Layer II music decodes", "[audio]") {
    const fs::path dir = kamRemakeDir();
    if (dir.empty()) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    requireTrackDecodes(dir / "Music" / "01 - Spirit.mp2");
}

TEST_CASE("Remake's MP3 music decodes", "[audio]") {
    const fs::path dir = kamRemakeDir();
    if (dir.empty()) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    requireTrackDecodes(dir / "Music" / "23 - Market.mp3");
}
