#include <kr/core/binary_stream.hpp>

#include <algorithm>
#include <cassert>
#include <limits>

namespace kr::core {

    // --- BinaryWriter
    // ---------------------------------------------------------------------------------------

    void BinaryWriter::writeLittleEndian(std::uint64_t value, std::size_t byteCount) {
        for (std::size_t i = 0; i < byteCount; ++i) {
            m_buffer.push_back(static_cast<std::byte>(value & 0xFFU));
            value >>= 8U;
        }
    }

    void BinaryWriter::writeLength(std::size_t length) {
        assert(length <= std::numeric_limits<std::uint32_t>::max() &&
               "BinaryWriter: block longer than 4 GiB");
        writeU32(static_cast<std::uint32_t>(length));
    }

    void BinaryWriter::writeU8(std::uint8_t value) {
        writeLittleEndian(value, 1);
    }

    void BinaryWriter::writeU16(std::uint16_t value) {
        writeLittleEndian(value, 2);
    }

    void BinaryWriter::writeU32(std::uint32_t value) {
        writeLittleEndian(value, 4);
    }

    void BinaryWriter::writeU64(std::uint64_t value) {
        writeLittleEndian(value, 8);
    }

    // Signed -> unsigned conversion is modular, which yields the two's complement bit pattern.
    void BinaryWriter::writeI8(std::int8_t value) {
        writeU8(static_cast<std::uint8_t>(value));
    }

    void BinaryWriter::writeI16(std::int16_t value) {
        writeU16(static_cast<std::uint16_t>(value));
    }

    void BinaryWriter::writeI32(std::int32_t value) {
        writeU32(static_cast<std::uint32_t>(value));
    }

    void BinaryWriter::writeI64(std::int64_t value) {
        writeU64(static_cast<std::uint64_t>(value));
    }

    void BinaryWriter::writeBool(bool value) {
        writeU8(value ? 1U : 0U);
    }

    void BinaryWriter::writeFixed(Fixed value) {
        writeI32(value.raw());
    }

    void BinaryWriter::writeString(std::string_view text) {
        writeLength(text.size());
        for (const char c : text) {
            m_buffer.push_back(static_cast<std::byte>(c));
        }
    }

    void BinaryWriter::writeBytes(std::span<const std::byte> bytes) {
        writeLength(bytes.size());
        m_buffer.insert(m_buffer.end(), bytes.begin(), bytes.end());
    }

    void BinaryWriter::writeHeader(std::uint32_t magic, std::uint32_t version) {
        writeU32(magic);
        writeU32(version);
    }

    void BinaryWriter::writeMarker(std::string_view sectionName) {
        writeString(sectionName);
    }

    // --- BinaryReader
    // ---------------------------------------------------------------------------------------

    std::span<const std::byte> BinaryReader::take(std::size_t count) noexcept {
        if (!ok()) {
            return {};
        }
        if (count > remaining()) {
            fail(ReadError::Underflow);
            return {};
        }
        const auto bytes = m_data.subspan(m_position, count);
        m_position += count;
        return bytes;
    }

    std::uint64_t BinaryReader::readLittleEndian(std::size_t byteCount) noexcept {
        const auto bytes = take(byteCount);
        std::uint64_t value = 0;
        // Empty on failure, so the result is 0 as documented.
        for (std::size_t i = bytes.size(); i > 0; --i) {
            value = (value << 8U) | static_cast<std::uint64_t>(bytes[i - 1]);
        }
        return value;
    }

    std::span<const std::byte> BinaryReader::readLengthPrefixed() noexcept {
        const std::size_t start = m_position;
        const std::uint32_t length = readU32();
        const auto bytes = take(length);
        if (!ok()) {
            // Do not leave the length prefix half-consumed.
            m_position = start;
        }
        return bytes;
    }

    std::uint8_t BinaryReader::readU8() noexcept {
        return static_cast<std::uint8_t>(readLittleEndian(1));
    }

    std::uint16_t BinaryReader::readU16() noexcept {
        return static_cast<std::uint16_t>(readLittleEndian(2));
    }

    std::uint32_t BinaryReader::readU32() noexcept {
        return static_cast<std::uint32_t>(readLittleEndian(4));
    }

    std::uint64_t BinaryReader::readU64() noexcept {
        return readLittleEndian(8);
    }

    // Unsigned -> signed conversion is modular since C++20, which reinterprets the two's complement pattern.
    std::int8_t BinaryReader::readI8() noexcept {
        return static_cast<std::int8_t>(readU8());
    }

    std::int16_t BinaryReader::readI16() noexcept {
        return static_cast<std::int16_t>(readU16());
    }

    std::int32_t BinaryReader::readI32() noexcept {
        return static_cast<std::int32_t>(readU32());
    }

    std::int64_t BinaryReader::readI64() noexcept {
        return static_cast<std::int64_t>(readU64());
    }

    bool BinaryReader::readBool() noexcept {
        const std::uint8_t value = readU8();
        if (value > 1U) {
            fail(ReadError::InvalidValue);
            return false;
        }
        return value == 1U;
    }

    Fixed BinaryReader::readFixed() noexcept {
        return Fixed::fromRaw(readI32());
    }

    std::string BinaryReader::readString() {
        const auto bytes = readLengthPrefixed();
        std::string text(bytes.size(), '\0');
        std::transform(bytes.begin(), bytes.end(), text.begin(),
                       [](std::byte b) { return static_cast<char>(b); });
        return text;
    }

    std::span<const std::byte> BinaryReader::readBytes() noexcept {
        return readLengthPrefixed();
    }

    std::uint32_t BinaryReader::readHeader(std::uint32_t expectedMagic,
                                           std::uint32_t maxSupportedVersion) noexcept {
        const std::uint32_t magic = readU32();
        const std::uint32_t version = readU32();
        if (!ok()) {
            return 0;
        }
        if (magic != expectedMagic) {
            fail(ReadError::BadMagic);
            return 0;
        }
        if (version == 0 || version > maxSupportedVersion) {
            fail(ReadError::UnsupportedVersion);
            return 0;
        }
        return version;
    }

    bool BinaryReader::expectMarker(std::string_view sectionName) noexcept {
        const auto bytes = readLengthPrefixed();
        if (!ok()) {
            return false;
        }
        const bool matches = std::equal(bytes.begin(), bytes.end(), sectionName.begin(), sectionName.end(),
                                        [](std::byte b, char c) { return b == static_cast<std::byte>(c); });
        if (!matches) {
            fail(ReadError::MarkerMismatch);
        }
        return matches;
    }

    void BinaryReader::fail(ReadError error) noexcept {
        if (m_error == ReadError::None) {
            m_error = error;
        }
    }

}
