// World sound limits: 32 slots without stealing and the 32-tile cut (ADR-0028 slice A4,
// docs/research/kam-remake/sound.md section 2).

#include <kr/audio/audio.hpp>

#include <catch2/catch_test_macros.hpp>

#include <vector>

using namespace kr::audio;

TEST_CASE("admit: the last slot is free, the 33rd sound is dropped", "[audio]") {
    CHECK(admit(31, false, 0.0F));
    CHECK_FALSE(admit(32, false, 0.0F));
    CHECK_FALSE(admit(32, true, 1.0F));
}

TEST_CASE("admit: a world sound 32 tiles away is never started", "[audio]") {
    CHECK(admit(0, true, 31.9F));
    CHECK_FALSE(admit(0, true, 32.0F));
    CHECK(admit(0, false, 100.0F)); // a click has no position
}

TEST_CASE("clampedGain: gain above 1 is kept until volume x attenuation x gain reaches 1", "[audio]") {
    CHECK(clampedGain(4.0F, 0.5F, 1.0F) == 2.0F); // 0.5 * 2 = 1
    CHECK(clampedGain(1.5F, 0.5F, 1.0F) == 1.5F); // 0.75, not cut to 1
    CHECK(clampedGain(100.0F, 1.0F, 0.0F) == kMaxGain);
    CHECK(clampedGain(4.0F, 0.5F, distanceAttenuation(24.0F)) == 4.0F);
    CHECK(distanceAttenuation(4.0F) == 1.0F);
}

TEST_CASE("Audio: world sounds fill 32 slots and the cut keeps far ones out", "[audio]") {
    auto created = Audio::create({.noDevice = true});
    REQUIRE(created.ok());
    Audio& audio = *created.audio;
    const std::vector<std::int16_t> samples(48000, 1000); // one second at 48 kHz
    const SoundId sound = audio.addSound(samples, 48000);
    audio.setListener(100.0F, 100.0F);

    CHECK_FALSE(audio.playSoundAt(sound, 132.0F, 100.0F)); // 2D distance 32
    CHECK(audio.activeSounds() == 0);
    for (std::size_t i = 0; i < kAttenuatedLimit; ++i) {
        CHECK(audio.playSoundAt(sound, 100.0F + static_cast<float>(i % 8), 100.0F));
    }
    CHECK_FALSE(audio.playSoundAt(sound, 100.0F, 100.0F)); // the last slots are kept for clicks
    for (std::size_t i = kAttenuatedLimit; i < kMaxVoices; ++i) {
        audio.playSound(sound);
    }
    CHECK(audio.activeSounds() == kMaxVoices);
}

TEST_CASE("admit: attenuated sounds stop at 24 active, far ones at 16", "[audio]") {
    CHECK(admit(23, true, 1.0F));
    CHECK_FALSE(admit(24, true, 1.0F));
    CHECK(admit(24, false, 0.0F)); // clicks keep the last slots
    CHECK(admit(15, true, 20.0F));
    CHECK_FALSE(admit(16, true, 20.0F));
    CHECK(admit(16, true, 15.9F));
    CHECK_FALSE(admit(16, true, 16.0F));
}

TEST_CASE("admitNotice: a repeat within 100 ms is dropped", "[audio]") {
    CHECK(admitNotice(0, 100));
    CHECK_FALSE(admitNotice(0, 99));
    CHECK(admitNotice(INT64_MIN / 2, 0));
}
