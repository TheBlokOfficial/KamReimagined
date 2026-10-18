#pragma once

#include <kr/core/fixed.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace kr::core {

    // Wire format shared by BinaryWriter and BinaryReader (identical on every platform and build type):
    // - integers: two's complement, little-endian, exactly the named width
    // - bool: one byte, 0 or 1 (any other value is a read error)
    // - Fixed: its int32 raw value
    // - string / byte span: u32 byte length, then the bytes (strings are not NUL-terminated)
    // - header: u32 magic, u32 version
    // - marker: a string holding the section name. Markers are written and verified in EVERY build type so
    // that
    //   a stream produced by a debug build loads in a release build and vice versa (saves, replays, MP
    //   joins).

    class BinaryWriter {
    public:
        void writeU8(std::uint8_t value);
        void writeU16(std::uint16_t value);
        void writeU32(std::uint32_t value);
        void writeU64(std::uint64_t value);
        void writeI8(std::int8_t value);
        void writeI16(std::int16_t value);
        void writeI32(std::int32_t value);
        void writeI64(std::int64_t value);
        void writeBool(bool value);
        void writeFixed(Fixed value);

        // Precondition: size fits in u32 (asserted).
        void writeString(std::string_view text);
        void writeBytes(std::span<const std::byte> bytes);

        void writeHeader(std::uint32_t magic, std::uint32_t version);
        void writeMarker(std::string_view sectionName);

        [[nodiscard]] const std::vector<std::byte>& buffer() const noexcept { return m_buffer; }
        [[nodiscard]] std::vector<std::byte> takeBuffer() noexcept { return std::move(m_buffer); }

    private:
        void writeLittleEndian(std::uint64_t value, std::size_t byteCount);
        void writeLength(std::size_t length);

        std::vector<std::byte> m_buffer;
    };

    enum class ReadError : std::uint8_t {
        None,
        Underflow,          // fewer bytes left than the value needs
        BadMagic,           // header magic differs from the expected one
        UnsupportedVersion, // header version is 0 or newer than the reader supports
        MarkerMismatch,     // section marker name differs from the expected one
        InvalidValue,       // bytes are present but not a valid encoding (bool not 0/1), or set by the caller
    };

    // Reads the format above from a non-owning view; the viewed bytes must outlive the reader and any span
    // returned by readBytes().
    //
    // Error model: no exceptions. The first failure is recorded and is sticky: from then on every read
    // returns a zero / empty value and consumes nothing, so a loader can read a whole structure and check
    // ok() once at the end. A read never touches memory outside the view; a value that does not fit in the
    // remaining bytes is an Underflow and consumes nothing.
    class BinaryReader {
    public:
        explicit BinaryReader(std::span<const std::byte> data) noexcept : m_data(data) {}

        [[nodiscard]] std::uint8_t readU8() noexcept;
        [[nodiscard]] std::uint16_t readU16() noexcept;
        [[nodiscard]] std::uint32_t readU32() noexcept;
        [[nodiscard]] std::uint64_t readU64() noexcept;
        [[nodiscard]] std::int8_t readI8() noexcept;
        [[nodiscard]] std::int16_t readI16() noexcept;
        [[nodiscard]] std::int32_t readI32() noexcept;
        [[nodiscard]] std::int64_t readI64() noexcept;
        [[nodiscard]] bool readBool() noexcept;
        [[nodiscard]] Fixed readFixed() noexcept;

        // The length prefix is validated against the remaining bytes before anything is allocated.
        [[nodiscard]] std::string readString();
        [[nodiscard]] std::span<const std::byte> readBytes() noexcept;

        // Returns the version in [1, maxSupportedVersion], or 0 with the error set (BadMagic /
        // UnsupportedVersion).
        [[nodiscard]] std::uint32_t readHeader(std::uint32_t expectedMagic,
                                               std::uint32_t maxSupportedVersion) noexcept;

        // Returns false (and sets MarkerMismatch, or Underflow) if the next marker is not `sectionName`.
        bool expectMarker(std::string_view sectionName) noexcept;

        // Lets loaders report domain errors (e.g. an enum value out of range) through the same sticky state.
        // Keeps the first error; None is ignored.
        void fail(ReadError error) noexcept;

        [[nodiscard]] bool ok() const noexcept { return m_error == ReadError::None; }
        [[nodiscard]] ReadError error() const noexcept { return m_error; }
        [[nodiscard]] std::size_t position() const noexcept { return m_position; }
        [[nodiscard]] std::size_t remaining() const noexcept { return m_data.size() - m_position; }

    private:
        // Returns the next `count` bytes and advances, or an empty span after recording Underflow.
        std::span<const std::byte> take(std::size_t count) noexcept;
        std::uint64_t readLittleEndian(std::size_t byteCount) noexcept;
        std::span<const std::byte> readLengthPrefixed() noexcept;

        std::span<const std::byte> m_data;
        std::size_t m_position = 0;
        ReadError m_error = ReadError::None;
    };

}
