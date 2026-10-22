#include "zlib_inflater.hpp"

#include <kr/core/binary_stream.hpp>
#include <kr/data/fntx_file.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <fstream>
#include <limits>
#include <system_error>

namespace kr::data {

    namespace {

        constexpr std::array<std::byte, 4> kMagic = {std::byte{'F'}, std::byte{'N'}, std::byte{'T'},
                                                     std::byte{'X'}};
        constexpr std::size_t kHeaderSize = 4 + 3 * 2 + 1;
        constexpr std::size_t kCodeCount = 65536;
        constexpr std::size_t kGlyphRecordSize = 24;

        FntxError toFntxError(InflateError error) noexcept {
            switch (error) {
            case InflateError::Corrupt:
                return FntxError::CorruptStream;
            case InflateError::OutputLimit:
                return FntxError::LimitExceeded;
            case InflateError::None:
            case InflateError::Truncated:
                break;
            }
            return FntxError::TruncatedData;
        }

        // The file stores texture coordinates as fractions of the atlas; the glyph rectangle is the
        // nearest whole pixel edge. Negative or non-finite input maps to a value the caller rejects.
        std::int64_t toPixelEdge(std::uint32_t coordinateBits, std::uint16_t atlasSide) noexcept {
            const double coordinate = static_cast<double>(std::bit_cast<float>(coordinateBits));
            if (!std::isfinite(coordinate)) {
                return -1;
            }
            return std::llround(coordinate * atlasSide);
        }

        class FontParser {
        public:
            FontParser(std::span<const std::byte> compressed, FntxAtlasSet atlasSet, const FntxLimits& limits)
                : m_inflater(compressed, limits.maxDecompressedBytes), m_atlasSet(atlasSet),
                  m_limits(limits) {}

            FntxError parse(FntxFont& font) {
                std::array<std::byte, kHeaderSize> header{};
                if (!m_inflater.read(header)) {
                    return inflateError();
                }
                if (!std::equal(kMagic.begin(), kMagic.end(), header.begin())) {
                    return FntxError::BadMagic;
                }
                core::BinaryReader headerReader(std::span<const std::byte>(header).subspan(kMagic.size()));
                font.baseHeight = headerReader.readI16();
                font.wordSpacing = headerReader.readI16();
                font.charSpacing = headerReader.readI16();
                font.lineSpacing = headerReader.readU8();

                std::vector<std::uint8_t> used;
                if (!m_inflater.readInto(used, kCodeCount)) {
                    return inflateError();
                }
                std::vector<GlyphRecord> records;
                for (std::size_t code = 0; code < kCodeCount; ++code) {
                    if (used[code] != 0) {
                        GlyphRecord record;
                        if (const FntxError error = readGlyphRecord(record); error != FntxError::None) {
                            return error;
                        }
                        record.glyph.codePoint = static_cast<std::uint16_t>(code);
                        records.push_back(record);
                    }
                }

                std::array<std::byte, 5> atlasHeader{};
                if (!m_inflater.read(atlasHeader)) {
                    return inflateError();
                }
                core::BinaryReader atlasReader(atlasHeader);
                const std::uint8_t atlasCount = atlasReader.readU8();
                font.atlasWidth = atlasReader.readU16();
                font.atlasHeight = atlasReader.readU16();
                if (font.atlasWidth > m_limits.maxAtlasSide || font.atlasHeight > m_limits.maxAtlasSide) {
                    return FntxError::LimitExceeded;
                }
                if (atlasCount > 0 && (font.atlasWidth == 0 || font.atlasHeight == 0)) {
                    return FntxError::InvalidValue;
                }

                // The atlases are the last thing in the stream, so with FirstOnly the reader simply stops
                // after atlas 0; glyphs are still validated against the declared atlas count.
                const std::size_t keptAtlases =
                    m_atlasSet == FntxAtlasSet::FirstOnly ? std::min<std::size_t>(atlasCount, 1) : atlasCount;
                const std::size_t atlasBytes =
                    std::size_t{font.atlasWidth} * std::size_t{font.atlasHeight} * 4;
                font.atlases.resize(keptAtlases);
                for (auto& atlas : font.atlases) {
                    if (!m_inflater.readInto(atlas, atlasBytes)) {
                        return inflateError();
                    }
                }

                font.glyphs.reserve(records.size());
                for (const GlyphRecord& record : records) {
                    if (record.glyph.atlasIndex >= atlasCount) {
                        return FntxError::InvalidValue;
                    }
                    if (record.glyph.atlasIndex >= keptAtlases) {
                        continue;
                    }
                    FntxGlyph glyph = record.glyph;
                    if (!placeGlyph(record, font, glyph)) {
                        return FntxError::InvalidValue;
                    }
                    font.glyphs.push_back(glyph);
                }
                return FntxError::None;
            }

        private:
            struct GlyphRecord {
                FntxGlyph glyph;
                std::uint32_t u1 = 0; // float bit patterns, converted once the atlas size is known
                std::uint32_t v1 = 0;
                std::uint32_t u2 = 0;
                std::uint32_t v2 = 0;
            };

            FntxError inflateError() const noexcept { return toFntxError(m_inflater.error()); }

            FntxError readGlyphRecord(GlyphRecord& record) {
                std::array<std::byte, kGlyphRecordSize> bytes{};
                if (!m_inflater.read(bytes)) {
                    return inflateError();
                }
                core::BinaryReader reader(bytes);
                record.glyph.width = reader.readU16();
                record.glyph.height = reader.readU16();
                record.glyph.yOffset = reader.readI16();
                record.glyph.atlasIndex = reader.readU16();
                record.u1 = reader.readU32();
                record.v1 = reader.readU32();
                record.u2 = reader.readU32();
                record.v2 = reader.readU32();
                return FntxError::None;
            }

            static bool placeGlyph(const GlyphRecord& record, const FntxFont& font, FntxGlyph& glyph) {
                const std::int64_t x1 = toPixelEdge(record.u1, font.atlasWidth);
                const std::int64_t y1 = toPixelEdge(record.v1, font.atlasHeight);
                const std::int64_t x2 = toPixelEdge(record.u2, font.atlasWidth);
                const std::int64_t y2 = toPixelEdge(record.v2, font.atlasHeight);
                if (x1 < 0 || y1 < 0 || x2 < x1 || y2 < y1 || x2 > font.atlasWidth || y2 > font.atlasHeight) {
                    return false;
                }
                glyph.atlasX = static_cast<std::uint16_t>(x1);
                glyph.atlasY = static_cast<std::uint16_t>(y1);
                glyph.atlasWidth = static_cast<std::uint16_t>(x2 - x1);
                glyph.atlasHeight = static_cast<std::uint16_t>(y2 - y1);
                return true;
            }

            ZlibInflater m_inflater;
            FntxAtlasSet m_atlasSet;
            FntxLimits m_limits;
        };

    }

    const FntxGlyph* FntxFont::findGlyph(char32_t codePoint) const noexcept {
        if (codePoint > std::numeric_limits<std::uint16_t>::max()) {
            return nullptr;
        }
        const auto code = static_cast<std::uint16_t>(codePoint);
        const auto it = std::lower_bound(
            glyphs.begin(), glyphs.end(), code,
            [](const FntxGlyph& glyph, std::uint16_t value) { return glyph.codePoint < value; });
        return it != glyphs.end() && it->codePoint == code ? &*it : nullptr;
    }

    std::string_view toString(FntxError error) noexcept {
        switch (error) {
        case FntxError::None:
            return "no error";
        case FntxError::CannotReadFile:
            return "cannot read file";
        case FntxError::CorruptStream:
            return "corrupt zlib stream";
        case FntxError::TruncatedData:
            return "truncated font data";
        case FntxError::BadMagic:
            return "not a .fntx file (missing FNTX signature)";
        case FntxError::InvalidValue:
            return "glyph outside its atlas or pointing at a missing atlas";
        case FntxError::LimitExceeded:
            return "font data exceeds the reader's size limits";
        }
        return "unknown error";
    }

    FntxReadResult parseFntx(std::span<const std::byte> fileBytes, FntxAtlasSet atlasSet,
                             const FntxLimits& limits) {
        FntxReadResult result;
        FontParser parser(fileBytes, atlasSet, limits);
        result.error = parser.parse(result.font);
        if (!result.ok()) {
            result.font = {};
        }
        return result;
    }

    FntxReadResult readFntx(const std::filesystem::path& path, FntxAtlasSet atlasSet,
                            const FntxLimits& limits) {
        FntxReadResult failure;
        failure.error = FntxError::CannotReadFile;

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
        return parseFntx(bytes, atlasSet, limits);
    }

}
