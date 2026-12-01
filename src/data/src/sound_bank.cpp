#include <kr/data/sound_bank.hpp>

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>

namespace kr::data {

    namespace {

        constexpr std::size_t kPropsEntrySize = 26;
        constexpr std::size_t kMaxSlots = 4096;

        std::uint32_t le32(std::span<const std::uint8_t> bytes, std::size_t at) {
            return static_cast<std::uint32_t>(bytes[at]) | static_cast<std::uint32_t>(bytes[at + 1]) << 8 |
                   static_cast<std::uint32_t>(bytes[at + 2]) << 16 |
                   static_cast<std::uint32_t>(bytes[at + 3]) << 24;
        }

        std::uint32_t le16(std::span<const std::uint8_t> bytes, std::size_t at) {
            return static_cast<std::uint32_t>(bytes[at]) | static_cast<std::uint32_t>(bytes[at + 1]) << 8;
        }

        bool readAll(const std::filesystem::path& file, std::vector<std::uint8_t>& bytes) {
            std::ifstream stream(file, std::ios::binary);
            if (!stream) {
                return false;
            }
            bytes.assign(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
            return true;
        }

        // Walks the RIFF chunks for `fmt ` and `data`, so footers (LIST INFO) and odd chunk orders are fine.
        std::optional<SoundClip> parseWav(std::span<const std::uint8_t> wav, std::string& error) {
            if (wav.size() < 12 || std::memcmp(wav.data(), "RIFF", 4) != 0 ||
                std::memcmp(wav.data() + 8, "WAVE", 4) != 0) {
                error = "not a RIFF WAVE";
                return std::nullopt;
            }
            std::size_t channels = 0;
            SoundClip clip;
            bool haveFormat = false;
            for (std::size_t at = 12; at + 8 <= wav.size();) {
                const std::size_t size = le32(wav, at + 4);
                const std::size_t body = at + 8;
                if (std::memcmp(wav.data() + at, "fmt ", 4) == 0 && size >= 16 && body + 16 <= wav.size()) {
                    channels = le16(wav, body + 2);
                    clip.sampleRate = static_cast<int>(le32(wav, body + 4));
                    clip.sourceBits = static_cast<int>(le16(wav, body + 14));
                    haveFormat = le16(wav, body) == 1 && channels >= 1 && clip.sampleRate > 0 &&
                                 (clip.sourceBits == 8 || clip.sourceBits == 16);
                } else if (std::memcmp(wav.data() + at, "data", 4) == 0) {
                    if (!haveFormat) {
                        error = "unsupported WAV format (need 8 or 16 bit PCM)";
                        return std::nullopt;
                    }
                    const std::size_t length = std::min(size, wav.size() - body);
                    const std::size_t bytesPerSample = static_cast<std::size_t>(clip.sourceBits) / 8;
                    const std::size_t frame = bytesPerSample * channels;
                    for (std::size_t p = body; p + frame <= body + length; p += frame) {
                        clip.samples.push_back(
                            bytesPerSample == 1
                                ? static_cast<std::int16_t>((static_cast<int>(wav[p]) - 128) * 256)
                                : static_cast<std::int16_t>(le16(wav, p)));
                    }
                    return clip;
                }
                at = body + size + (size & 1);
            }
            error = "WAV has no data chunk";
            return std::nullopt;
        }

    }

    SoundBankResult readSoundBank(const std::filesystem::path& file) {
        std::vector<std::uint8_t> bytes;
        if (!readAll(file, bytes)) {
            return {std::nullopt, "cannot read " + file.string()};
        }
        const std::span<const std::uint8_t> all(bytes);
        const auto bad = [&file](const char* what) {
            return SoundBankResult{std::nullopt, file.string() + ": " + what};
        };
        if (all.size() < 4) {
            return bad("truncated header");
        }
        const std::size_t count = le16(all, 2);
        if (count == 0 || count > kMaxSlots) {
            return bad("implausible sound count");
        }
        std::size_t at = 4;
        if (at + count * 6 > all.size()) {
            return bad("truncated size table");
        }
        std::vector<std::size_t> wavSizes(count);
        for (std::size_t i = 0; i < count; ++i) {
            wavSizes[i] = le32(all, at + i * 4);
        }
        at += count * 4 + count * 2; // the sizes, then Tab2 (meaning unknown, unused)

        SoundBank bank;
        bank.clips.resize(count);
        bank.headerRates.assign(count, 0);
        for (std::size_t i = 0; i < count; ++i) {
            if (at + 4 > all.size()) {
                return bad("truncated sound list");
            }
            at += 4; // flag, always 1
            if (wavSizes[i] == 0) {
                continue;
            }
            if (wavSizes[i] > all.size() - at) {
                return bad("sound runs past the end of the file");
            }
            std::string error;
            auto clip = parseWav(all.subspan(at, wavSizes[i]), error);
            if (!clip) {
                return bad(error.c_str());
            }
            bank.headerRates[i] = clip->sampleRate;
            bank.clips[i] = std::move(*clip);
            at += wavSizes[i];
        }

        // Props: n, three more i32, the entry size, then n entries; sound S plays at the rate of the entry
        // whose Id is S - 1, because the header rate is wrong for some sounds.
        if (at + 20 <= all.size() && le32(all, at + 16) == kPropsEntrySize) {
            const std::size_t entries =
                std::min<std::size_t>(le32(all, at), (all.size() - at - 20) / kPropsEntrySize);
            const std::size_t first = at + 20;
            std::vector<bool> rated(count, false);
            for (std::size_t e = 0; e < entries; ++e) {
                const std::size_t id = le16(all, first + e * kPropsEntrySize + 24) + 1;
                const int rate = static_cast<int>(le32(all, first + e * kPropsEntrySize));
                if (id <= count && rate > 0 && !rated[id - 1]) {
                    bank.clips[id - 1].sampleRate = rate;
                    rated[id - 1] = true;
                }
            }
        }
        return {std::move(bank), {}};
    }

    SoundClipResult readWavFile(const std::filesystem::path& file) {
        std::vector<std::uint8_t> bytes;
        if (!readAll(file, bytes)) {
            return {std::nullopt, "cannot read " + file.string()};
        }
        std::string error;
        auto clip = parseWav(bytes, error);
        if (!clip) {
            return {std::nullopt, file.string() + ": " + error};
        }
        return {std::move(clip), {}};
    }

}
