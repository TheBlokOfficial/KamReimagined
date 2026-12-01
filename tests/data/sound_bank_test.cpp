// The effects bank parser on synthetic files built to the layout in docs/research/kam-remake/sound.md
// section 1.
#include <kr/data/sound_bank.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace kr::data;

namespace {

    using Bytes = std::vector<std::uint8_t>;

    void put(Bytes& out, std::uint32_t value, int count) {
        for (int i = 0; i < count; ++i) {
            out.push_back(static_cast<std::uint8_t>(value >> (8 * i)));
        }
    }

    void putText(Bytes& out, const char* text) {
        out.insert(out.end(), text, text + 4);
    }

    // A mono PCM WAV with a LIST chunk after the data, as the game's files have.
    Bytes wav(int bits, int rate, const Bytes& samples) {
        Bytes out;
        putText(out, "RIFF");
        put(out, 0, 4);
        putText(out, "WAVE");
        putText(out, "fmt ");
        put(out, 16, 4);
        put(out, 1, 2);
        put(out, 1, 2);
        put(out, static_cast<std::uint32_t>(rate), 4);
        put(out, static_cast<std::uint32_t>(rate * bits / 8), 4);
        put(out, static_cast<std::uint32_t>(bits / 8), 2);
        put(out, static_cast<std::uint32_t>(bits), 2);
        putText(out, "data");
        put(out, static_cast<std::uint32_t>(samples.size()), 4);
        out.insert(out.end(), samples.begin(), samples.end());
        if ((samples.size() & 1) != 0) {
            out.push_back(0);
        }
        putText(out, "LIST");
        put(out, 4, 4);
        putText(out, "INFO");
        return out;
    }

    // Slot 1: 8-bit, slot 2: empty, slot 3: 16-bit; the props table gives sound 3 another rate.
    Bytes bank() {
        const Bytes first = wav(8, 22050, {128, 255, 0});
        const Bytes third = wav(16, 11025, {0x34, 0x12, 0x00, 0x80});
        Bytes out;
        put(out, 0, 2);
        put(out, 3, 2);
        put(out, static_cast<std::uint32_t>(first.size()), 4);
        put(out, 0, 4);
        put(out, static_cast<std::uint32_t>(third.size()), 4);
        put(out, 0, 6); // Tab2
        put(out, 1, 4);
        out.insert(out.end(), first.begin(), first.end());
        put(out, 1, 4);
        put(out, 1, 4);
        out.insert(out.end(), third.begin(), third.end());
        // Props: one entry; sound S takes the rate of the entry with Id S - 1, so Id 2 is sound 3.
        put(out, 1, 4);
        put(out, 0, 12);
        put(out, 26, 4);
        put(out, 44100, 4);
        put(out, 0, 20);
        put(out, 2, 2);
        return out;
    }

    std::filesystem::path writeTemp(const std::string& name, const Bytes& bytes) {
        const std::filesystem::path path = std::filesystem::temp_directory_path() / name;
        std::ofstream(path, std::ios::binary)
            .write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        return path;
    }

}

TEST_CASE("sound bank: slots are 1-based, 8-bit is widened, the props rate wins", "[data][sound]") {
    const auto path = writeTemp("kr_sound_bank_ok.dat", bank());
    const SoundBankResult result = readSoundBank(path);
    std::filesystem::remove(path);
    REQUIRE(result.bank);
    const SoundBank& sounds = *result.bank;

    REQUIRE(sounds.clips.size() == 3);
    const SoundClip* first = sounds.clip(1);
    REQUIRE(first != nullptr);
    CHECK(first->samples == std::vector<std::int16_t>{0, 127 * 256, -128 * 256});
    CHECK(first->sampleRate == 22050);

    CHECK(sounds.clip(2) == nullptr);
    CHECK(sounds.clip(0) == nullptr);
    CHECK(sounds.clip(4) == nullptr);

    const SoundClip* third = sounds.clip(3);
    REQUIRE(third != nullptr);
    CHECK(third->samples == std::vector<std::int16_t>{0x1234, -32768});
    CHECK(sounds.headerRates[2] == 11025);
    CHECK(third->sampleRate == 44100);
}

TEST_CASE("sound bank: damaged files are errors, not crashes", "[data][sound]") {
    Bytes truncated = bank();
    truncated.resize(40);
    const auto path = writeTemp("kr_sound_bank_bad.dat", truncated);
    const SoundBankResult result = readSoundBank(path);
    std::filesystem::remove(path);
    CHECK_FALSE(result.bank);
    CHECK_FALSE(result.error.empty());

    CHECK_FALSE(readSoundBank("no_such_sounds.dat").bank);
}

TEST_CASE("wav file: reads PCM past a footer, rejects other formats", "[data][sound]") {
    const auto path = writeTemp("kr_click.wav", wav(16, 44100, {1, 0, 2, 0}));
    const SoundClipResult clip = readWavFile(path);
    std::filesystem::remove(path);
    REQUIRE(clip.clip);
    CHECK(clip.clip->samples == std::vector<std::int16_t>{1, 2});
    CHECK(clip.clip->sampleRate == 44100);

    Bytes floating = wav(16, 44100, {1, 0});
    floating[20] = 3; // format tag 3: IEEE float
    const auto floatPath = writeTemp("kr_float.wav", floating);
    CHECK_FALSE(readWavFile(floatPath).clip);
    std::filesystem::remove(floatPath);
}

TEST_CASE("wav file: a zero sample rate is rejected", "[data][sound]") {
    const auto path = writeTemp("kr_rate0.wav", wav(16, 0, {1, 0}));
    CHECK_FALSE(readWavFile(path).clip);
    std::filesystem::remove(path);
}
