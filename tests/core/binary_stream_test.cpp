#include <kr/core/binary_stream.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdint>
#include <string>

using kr::core::BinaryReader;
using kr::core::BinaryWriter;
using kr::core::Fixed;
using kr::core::ReadError;

namespace {
constexpr std::uint32_t kMagic = 0x4B52534DU;
} // namespace

TEST_CASE("BinaryStream round-trips every type", "[core][stream]") {
    BinaryWriter w;
    w.writeU8(0xAB);
    w.writeU16(0xBEEF);
    w.writeU32(0xDEADBEEFU);
    w.writeU64(0x0123456789ABCDEFULL);
    w.writeI8(-5);
    w.writeI16(-1234);
    w.writeI32(INT32_MIN);
    w.writeI64(INT64_MIN);
    w.writeBool(true);
    w.writeBool(false);
    w.writeFixed(Fixed::fromRatio(-7, 3));
    w.writeString("hello");
    w.writeString("");
    const std::array<std::byte, 3> blob{std::byte{1}, std::byte{0}, std::byte{255}};
    w.writeBytes(blob);

    BinaryReader r(w.buffer());
    REQUIRE(r.readU8() == 0xAB);
    REQUIRE(r.readU16() == 0xBEEF);
    REQUIRE(r.readU32() == 0xDEADBEEFU);
    REQUIRE(r.readU64() == 0x0123456789ABCDEFULL);
    REQUIRE(r.readI8() == -5);
    REQUIRE(r.readI16() == -1234);
    REQUIRE(r.readI32() == INT32_MIN);
    REQUIRE(r.readI64() == INT64_MIN);
    REQUIRE(r.readBool());
    REQUIRE_FALSE(r.readBool());
    REQUIRE(r.readFixed() == Fixed::fromRatio(-7, 3));
    REQUIRE(r.readString() == "hello");
    REQUIRE(r.readString().empty());
    const auto bytes = r.readBytes();
    REQUIRE(bytes.size() == 3);
    REQUIRE(bytes[2] == std::byte{255});
    REQUIRE(r.ok());
    REQUIRE(r.remaining() == 0);
    REQUIRE(r.position() == w.buffer().size());
}

TEST_CASE("BinaryStream wire layout is little-endian", "[core][stream]") {
    BinaryWriter w;
    w.writeU32(0x04030201U);
    w.writeU16(0x0605);
    w.writeString("ab");
    const auto& buf = w.buffer();
    const std::array<std::uint8_t, 12> expected{1, 2, 3, 4, 5, 6, 2, 0, 0, 0, 'a', 'b'};
    REQUIRE(buf.size() == expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        REQUIRE(static_cast<std::uint8_t>(buf[i]) == expected[i]);
    }
}

TEST_CASE("BinaryStream header accepts valid and rejects invalid", "[core][stream]") {
    BinaryWriter w;
    w.writeHeader(kMagic, 2);
    {
        BinaryReader r(w.buffer());
        REQUIRE(r.readHeader(kMagic, 3) == 2);
        REQUIRE(r.ok());
    }
    {
        BinaryReader r(w.buffer());
        REQUIRE(r.readHeader(kMagic + 1, 3) == 0);
        REQUIRE(r.error() == ReadError::BadMagic);
    }
    {
        BinaryReader r(w.buffer());
        REQUIRE(r.readHeader(kMagic, 1) == 0); // newer than supported
        REQUIRE(r.error() == ReadError::UnsupportedVersion);
    }
    {
        BinaryWriter zero;
        zero.writeHeader(kMagic, 0);
        BinaryReader r(zero.buffer());
        REQUIRE(r.readHeader(kMagic, 3) == 0);
        REQUIRE(r.error() == ReadError::UnsupportedVersion);
    }
    {
        const std::array<std::byte, 3> shortData{};
        BinaryReader r(shortData);
        REQUIRE(r.readHeader(kMagic, 3) == 0);
        REQUIRE(r.error() == ReadError::Underflow);
    }
}

TEST_CASE("BinaryStream reading past the end is a sticky error", "[core][stream]") {
    BinaryWriter w;
    w.writeU16(7);
    w.writeU8(9);

    BinaryReader r(w.buffer());
    REQUIRE(r.readU16() == 7);
    REQUIRE(r.readU32() == 0); // needs 4, only 1 left
    REQUIRE_FALSE(r.ok());
    REQUIRE(r.error() == ReadError::Underflow);
    REQUIRE(r.position() == 2); // failed read consumed nothing
    // Sticky: even a read that would fit now returns zero/empty and consumes nothing.
    REQUIRE(r.readU8() == 0);
    REQUIRE(r.readString().empty());
    REQUIRE(r.readBytes().empty());
    REQUIRE_FALSE(r.readBool());
    REQUIRE(r.readFixed() == Fixed{});
    REQUIRE(r.position() == 2);
    // The first error is kept.
    r.fail(ReadError::InvalidValue);
    REQUIRE(r.error() == ReadError::Underflow);
}

TEST_CASE("BinaryStream rejects bogus length prefixes and bad bools", "[core][stream]") {
    {
        BinaryWriter w;
        w.writeU32(0xFFFFFFFFU); // claims 4 GiB of string
        w.writeU8(1);
        BinaryReader r(w.buffer());
        REQUIRE(r.readString().empty());
        REQUIRE(r.error() == ReadError::Underflow);
    }
    {
        BinaryWriter w;
        w.writeU8(2);
        BinaryReader r(w.buffer());
        REQUIRE_FALSE(r.readBool());
        REQUIRE(r.error() == ReadError::InvalidValue);
    }
    {
        BinaryReader r(std::span<const std::byte>{});
        REQUIRE(r.readU8() == 0);
        REQUIRE(r.error() == ReadError::Underflow);
    }
}

TEST_CASE("BinaryStream fail() records caller errors and ignores None", "[core][stream]") {
    const std::array<std::byte, 4> data{};
    BinaryReader r(data);
    r.fail(ReadError::None);
    REQUIRE(r.ok());
    r.fail(ReadError::InvalidValue);
    REQUIRE_FALSE(r.ok());
    REQUIRE(r.error() == ReadError::InvalidValue);
    REQUIRE(r.readU32() == 0);
}

TEST_CASE("BinaryStream section markers", "[core][stream]") {
    BinaryWriter w;
    w.writeMarker("units");
    w.writeU8(5);
    w.writeMarker("buildings");

    {
        BinaryReader r(w.buffer());
        REQUIRE(r.expectMarker("units"));
        REQUIRE(r.readU8() == 5);
        REQUIRE(r.expectMarker("buildings"));
        REQUIRE(r.ok());
    }
    {
        BinaryReader r(w.buffer());
        REQUIRE_FALSE(r.expectMarker("unit"));
        REQUIRE(r.error() == ReadError::MarkerMismatch);
    }
    {
        BinaryReader r(w.buffer());
        REQUIRE_FALSE(r.expectMarker("xxxxx"));
        REQUIRE(r.error() == ReadError::MarkerMismatch);
    }
    {
        BinaryReader r(std::span<const std::byte>{});
        REQUIRE_FALSE(r.expectMarker("units"));
        REQUIRE(r.error() == ReadError::Underflow);
    }
}

TEST_CASE("BinaryWriter takeBuffer moves the bytes out", "[core][stream]") {
    BinaryWriter w;
    w.writeU32(1);
    auto bytes = w.takeBuffer();
    REQUIRE(bytes.size() == 4);
    BinaryReader r(bytes);
    REQUIRE(r.readU32() == 1);
}
