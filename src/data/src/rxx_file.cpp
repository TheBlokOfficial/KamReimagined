#include "zlib_inflater.hpp"

#include <kr/core/binary_stream.hpp>
#include <kr/data/rxx_file.hpp>

#include <algorithm>
#include <array>
#include <fstream>
#include <limits>
#include <string>
#include <system_error>
#include <utility>

namespace kr::data {

    namespace {

        // "RXX1" / "RXX2" read as a little-endian u32.
        constexpr std::uint32_t kMagicRxx1 = 0x31585852U;
        constexpr std::uint32_t kMagicRxx2 = 0x32585852U;
        constexpr std::size_t kRxx1MetadataSize = 32;

        // Variable-size blocks are inflated in pieces of this size, so a corrupt size field cannot make us
        // allocate much more than the stream really holds.
        constexpr std::size_t kReadChunk = std::size_t{1} << 20;

        struct Header {
            RxxFormat format = RxxFormat::Headerless;
            std::string metadata;
            std::size_t payloadOffset = 0; // where the zlib stream starts
        };

        // KaM Remake only recognises 78 DA (maximum compression) as headerless; any valid zlib header is
        // accepted here, which is a strict superset and can never match "RX".
        bool looksLikeZlib(std::span<const std::byte> bytes) noexcept {
            if (bytes.size() < 2) {
                return false;
            }
            const auto cmf = static_cast<unsigned>(bytes[0]);
            const auto flg = static_cast<unsigned>(bytes[1]);
            const bool deflate = (cmf & 0x0FU) == 8U && (cmf >> 4U) <= 7U;
            return deflate && (cmf * 256U + flg) % 31U == 0U;
        }

        std::string readText(core::BinaryReader& reader, std::size_t length) {
            std::string text;
            for (std::size_t i = 0; i < length && reader.ok(); ++i) {
                text.push_back(static_cast<char>(reader.readU8()));
            }
            return text;
        }

        RxxError parseHeader(std::span<const std::byte> bytes, Header& header) {
            core::BinaryReader reader(bytes);
            const std::uint32_t magic = reader.readU32();
            if (reader.ok() && magic == kMagicRxx1) {
                header.format = RxxFormat::Rxx1;
                header.metadata = readText(reader, kRxx1MetadataSize);
            } else if (reader.ok() && magic == kMagicRxx2) {
                header.format = RxxFormat::Rxx2;
                const std::uint16_t length = reader.readU16();
                header.metadata = readText(reader, length);
            } else if (looksLikeZlib(bytes)) {
                header.format = RxxFormat::Headerless;
                return RxxError::None;
            } else {
                return RxxError::UnknownFormat;
            }
            if (!reader.ok()) {
                return RxxError::TruncatedHeader;
            }
            header.payloadOffset = reader.position();
            return RxxError::None;
        }

        RxxError toRxxError(InflateError error) noexcept {
            switch (error) {
            case InflateError::Corrupt:
                return RxxError::CorruptStream;
            case InflateError::OutputLimit:
                return RxxError::LimitExceeded;
            case InflateError::None:
            case InflateError::Truncated:
                break;
            }
            return RxxError::TruncatedData;
        }

        // Inflates exactly `count` bytes into `out` (replacing its contents).
        bool readBlock(ZlibInflater& inflater, std::vector<std::uint8_t>& out, std::size_t count) {
            out.clear();
            while (out.size() < count) {
                const std::size_t offset = out.size();
                out.resize(offset + std::min(kReadChunk, count - offset));
                if (!inflater.read(std::as_writable_bytes(std::span(out).subspan(offset)))) {
                    return false;
                }
            }
            return true;
        }

        // Fixed-size records are inflated into small arrays and decoded with core::BinaryReader; each array
        // is exactly as large as what is read from it, so those readers cannot fail.
        class PayloadParser {
        public:
            PayloadParser(std::span<const std::byte> compressed, RxxLayout layout, const RxxLimits& limits)
                : m_inflater(compressed, limits.maxDecompressedBytes), m_layout(layout), m_limits(limits) {}

            RxxError parse(std::vector<RxxSprite>& sprites) {
                std::array<std::byte, 4> countRecord{};
                if (!m_inflater.read(countRecord)) {
                    return inflateError();
                }
                const std::int32_t count = core::BinaryReader(countRecord).readI32();
                if (count < 0) {
                    return RxxError::InvalidValue;
                }
                if (static_cast<std::uint32_t>(count) > m_limits.maxSpriteCount) {
                    return RxxError::LimitExceeded;
                }

                std::vector<std::uint8_t> flags;
                if (!readBlock(m_inflater, flags, static_cast<std::size_t>(count))) {
                    return inflateError();
                }

                sprites.resize(flags.size());
                for (std::size_t i = 0; i < flags.size(); ++i) {
                    RxxSprite& sprite = sprites[i];
                    sprite.index = static_cast<std::int32_t>(i + 1);
                    if (flags[i] > 1) {
                        return RxxError::InvalidValue;
                    }
                    if (flags[i] == 1) {
                        if (const RxxError error = parseSprite(sprite); error != RxxError::None) {
                            return error;
                        }
                    }
                }
                // Bytes after the last sprite are ignored, as KaM Remake does.
                return RxxError::None;
            }

        private:
            RxxError inflateError() const noexcept { return toRxxError(m_inflater.error()); }

            RxxError parseSprite(RxxSprite& sprite) {
                sprite.present = true;

                std::array<std::byte, 8> sizeRecord{};
                if (!m_inflater.read(sizeRecord)) {
                    return inflateError();
                }
                core::BinaryReader sizeReader(sizeRecord);
                sprite.width = sizeReader.readU16();
                sprite.height = sizeReader.readU16();
                sprite.pivotX = sizeReader.readI16();
                sprite.pivotY = sizeReader.readI16();

                if (m_layout == RxxLayout::WithBodyBounds) {
                    std::array<std::byte, 8> boundsRecord{};
                    if (!m_inflater.read(boundsRecord)) {
                        return inflateError();
                    }
                    core::BinaryReader boundsReader(boundsRecord);
                    SpriteBounds bounds;
                    bounds.left = boundsReader.readI16();
                    bounds.top = boundsReader.readI16();
                    bounds.right = boundsReader.readI16();
                    bounds.bottom = boundsReader.readI16();
                    sprite.bodyBounds = bounds;
                }

                if (sprite.width > m_limits.maxSpriteSide || sprite.height > m_limits.maxSpriteSide) {
                    return RxxError::LimitExceeded;
                }
                // Both sides are u16, so the byte count fits in 34 bits; the check keeps 32-bit size_t builds
                // safe.
                const std::size_t pixelCount = std::size_t{sprite.width} * std::size_t{sprite.height};
                if (pixelCount > std::numeric_limits<std::size_t>::max() / 4) {
                    return RxxError::LimitExceeded;
                }
                if (!readBlock(m_inflater, sprite.rgba, pixelCount * 4)) {
                    return inflateError();
                }

                std::array<std::byte, 1> maskFlag{};
                if (!m_inflater.read(maskFlag)) {
                    return inflateError();
                }
                const auto hasMask = static_cast<std::uint8_t>(maskFlag[0]);
                if (hasMask > 1) {
                    return RxxError::InvalidValue;
                }
                sprite.hasTeamMask = hasMask == 1;
                if (sprite.hasTeamMask && !readBlock(m_inflater, sprite.teamMask, pixelCount)) {
                    return inflateError();
                }
                return RxxError::None;
            }

            ZlibInflater m_inflater;
            RxxLayout m_layout;
            RxxLimits m_limits;
        };

    }

    std::string_view toString(RxxError error) noexcept {
        switch (error) {
        case RxxError::None:
            return "no error";
        case RxxError::CannotReadFile:
            return "cannot read file";
        case RxxError::UnknownFormat:
            return "unknown format (no RXX1/RXX2 header, no zlib stream)";
        case RxxError::TruncatedHeader:
            return "truncated header";
        case RxxError::CorruptStream:
            return "corrupt zlib stream";
        case RxxError::TruncatedData:
            return "truncated sprite data";
        case RxxError::InvalidValue:
            return "invalid value in sprite data";
        case RxxError::LimitExceeded:
            return "sprite data exceeds the reader's size limits";
        }
        return "unknown error";
    }

    RxxReadResult parseRxx(std::span<const std::byte> fileBytes, RxxLayout layout, const RxxLimits& limits) {
        RxxReadResult result;
        Header header;
        result.error = parseHeader(fileBytes, header);
        if (!result.ok()) {
            return result;
        }

        PayloadParser parser(fileBytes.subspan(header.payloadOffset), layout, limits);
        result.error = parser.parse(result.file.sprites);
        if (!result.ok()) {
            result.file = {};
            return result;
        }
        result.file.format = header.format;
        result.file.metadata = std::move(header.metadata);
        return result;
    }

    RxxReadResult readRxx(const std::filesystem::path& path, RxxLayout layout, const RxxLimits& limits) {
        RxxReadResult failure;
        failure.error = RxxError::CannotReadFile;

        std::error_code ec;
        const std::uintmax_t size = std::filesystem::file_size(path, ec);
        if (ec || size > std::numeric_limits<std::size_t>::max()) {
            return failure;
        }
        std::ifstream stream(path, std::ios::binary);
        if (!stream) {
            return failure;
        }
        std::vector<std::byte> bytes(static_cast<std::size_t>(size));
        stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (static_cast<std::size_t>(stream.gcount()) != bytes.size()) {
            return failure;
        }
        return parseRxx(bytes, layout, limits);
    }

}
