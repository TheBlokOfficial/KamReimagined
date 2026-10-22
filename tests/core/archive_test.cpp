#include <kr/core/archive.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <vector>

using kr::core::BinaryReader;
using kr::core::BinaryWriter;
using kr::core::Fixed;
using kr::core::HashArchive;
using kr::core::LoadArchive;
using kr::core::ReadError;
using kr::core::SaveArchive;
using kr::core::SchemaArchive;
using kr::core::StateHasher;

namespace {

    enum class Mode : std::uint16_t { Idle = 7, Busy = 900 };

    // Every value kind once; visit() is the single description used by all three archives.
    struct Sample {
        std::int8_t i8 = 0;
        std::uint16_t u16 = 0;
        std::int32_t i32 = 0;
        std::uint64_t u64 = 0;
        bool flag = false;
        Fixed fixed;
        Mode mode = Mode::Idle;
        std::vector<std::uint8_t> blob;

        template <class Ar, class Self> static void visit(Ar& ar, Self& self) {
            ar.marker("sample");
            ar.value(self.i8);
            ar.value(self.u16);
            ar.value(self.i32);
            ar.value(self.u64);
            ar.value(self.flag);
            ar.value(self.fixed);
            ar.value(self.mode);
            ar.bytes(self.blob, 16);
        }
    };

    template <class Ar, class T>
    concept ArchivesValue = requires(Ar ar, T v) { ar.value(v); };
    static_assert(ArchivesValue<SaveArchive, std::int32_t> && ArchivesValue<SaveArchive, Mode>);
    static_assert(ArchivesValue<LoadArchive, bool> && ArchivesValue<HashArchive, Fixed>);
    static_assert(!ArchivesValue<SaveArchive, long> && !ArchivesValue<LoadArchive, char>);
    static_assert(!ArchivesValue<HashArchive, double> && !ArchivesValue<SaveArchive, float>);

    Sample filledSample() {
        return {.i8 = -5,
                .u16 = 0xBEEF,
                .i32 = -123456,
                .u64 = 0x0102030405060708ULL,
                .flag = true,
                .fixed = Fixed::fromRaw(-77),
                .mode = Mode::Busy,
                .blob = {1, 2, 3}};
    }

    std::vector<std::byte> save(const Sample& sample) {
        BinaryWriter writer;
        SaveArchive archive(writer);
        Sample::visit(archive, sample);
        return writer.takeBuffer();
    }

    std::uint64_t hashOf(const Sample& sample) {
        StateHasher hasher;
        HashArchive archive(hasher);
        Sample::visit(archive, sample);
        return hasher.value();
    }

}

TEST_CASE("Archive round-trips every value kind", "[core][archive]") {
    const Sample original = filledSample();
    const auto bytes = save(original);

    BinaryReader reader(bytes);
    LoadArchive archive(reader);
    Sample loaded;
    Sample::visit(archive, loaded);
    REQUIRE(archive.ok());
    CHECK(reader.remaining() == 0);
    CHECK(loaded.i8 == original.i8);
    CHECK(loaded.u16 == original.u16);
    CHECK(loaded.i32 == original.i32);
    CHECK(loaded.u64 == original.u64);
    CHECK(loaded.flag == original.flag);
    CHECK(loaded.fixed == original.fixed);
    CHECK(loaded.mode == original.mode);
    CHECK(loaded.blob == original.blob);
    CHECK(save(loaded) == bytes);
    CHECK(hashOf(loaded) == hashOf(original));
}

TEST_CASE("HashArchive feeds values in order, skips markers and prefixes byte arrays", "[core][archive]") {
    Sample sample;
    sample.blob = {9, 8};
    StateHasher expected;
    expected.add(sample.i8);
    expected.add(sample.u16);
    expected.add(sample.i32);
    expected.add(sample.u64);
    expected.add(sample.flag);
    expected.add(sample.fixed);
    expected.add(sample.mode);
    expected.add(std::uint32_t{2});
    expected.add(std::uint8_t{9});
    expected.add(std::uint8_t{8});
    CHECK(hashOf(sample) == expected.value());

    // The length prefix keeps adjacent arrays from trading bytes.
    StateHasher split;
    StateHasher joined;
    HashArchive splitArchive(split);
    HashArchive joinedArchive(joined);
    splitArchive.bytes({1}, 4);
    splitArchive.bytes({2}, 4);
    joinedArchive.bytes({1, 2}, 4);
    joinedArchive.bytes({}, 4);
    CHECK(split.value() != joined.value());
}

TEST_CASE("LoadArchive rejects a wrong marker", "[core][archive]") {
    BinaryWriter writer;
    writer.writeMarker("other");
    BinaryReader reader(writer.buffer());
    LoadArchive archive(reader);
    archive.marker("sample");
    CHECK(reader.error() == ReadError::MarkerMismatch);
}

TEST_CASE("LoadArchive rejects a count over its limit or over the bytes left", "[core][archive]") {
    BinaryWriter writer;
    writer.writeU32(5);
    writer.writeU32(0);
    {
        BinaryReader reader(writer.buffer());
        LoadArchive archive(reader);
        std::uint32_t n = 99;
        archive.count(n, 4);
        CHECK(n == 0);
        CHECK(reader.error() == ReadError::InvalidValue);
    }
    {
        // 5 elements of at least one byte each cannot fit in the 4 bytes that follow.
        BinaryReader reader(writer.buffer());
        LoadArchive archive(reader);
        std::uint32_t n = 99;
        archive.count(n, 1000);
        CHECK(n == 0);
        CHECK(reader.error() == ReadError::InvalidValue);
    }
    {
        writer.writeU8(0); // now 5 bytes follow the count
        BinaryReader reader(writer.buffer());
        LoadArchive archive(reader);
        std::uint32_t n = 0;
        archive.count(n, 5);
        CHECK(n == 5);
        CHECK(archive.ok());
    }
}

TEST_CASE("LoadArchive rejects a byte array over its limit", "[core][archive]") {
    Sample sample;
    sample.blob.assign(17, 1);
    BinaryWriter writer;
    SaveArchive saver(writer);
    saver.bytes(sample.blob, 17);

    BinaryReader reader(writer.buffer());
    LoadArchive archive(reader);
    std::vector<std::uint8_t> loaded{4, 4};
    archive.bytes(loaded, 16);
    CHECK(reader.error() == ReadError::InvalidValue);
    CHECK(loaded.empty());
}

TEST_CASE("LoadArchive fails on a truncated stream", "[core][archive]") {
    auto bytes = save(filledSample());
    bytes.pop_back();
    BinaryReader reader(bytes);
    LoadArchive archive(reader);
    Sample loaded;
    Sample::visit(archive, loaded);
    CHECK(reader.error() == ReadError::Underflow);
}

TEST_CASE("SchemaArchive fingerprints the layout, not the values", "[core][archive]") {
    const auto layout = [](auto&& visit) {
        StateHasher hasher;
        SchemaArchive archive(hasher);
        visit(archive);
        return archive.fingerprint();
    };

    Sample other = filledSample();
    other.blob = {7, 7, 7, 7, 7, 7}; // another length, same place
    const auto sampleSchema = [](const Sample& s) { return [&s](auto& ar) { Sample::visit(ar, s); }; };
    CHECK(layout(sampleSchema(Sample{})) == layout(sampleSchema(filledSample())));
    CHECK(layout(sampleSchema(filledSample())) == layout(sampleSchema(other)));

    const std::int32_t i32 = 0;
    const std::uint32_t u32 = 0;
    const std::int16_t i16 = 0;
    const std::uint8_t u8 = 0;
    const std::vector<std::uint8_t> blob;
    const auto base = layout([&](auto& ar) { ar.value(i32); });
    CHECK(base != layout([&](auto& ar) { ar.value(i16); }));     // width
    CHECK(base != layout([&](auto& ar) { ar.value(u32); }));     // kind
    CHECK(base != layout([&](auto& ar) { ar.count(0, 1); }));    // value -> count
    CHECK(base != layout([&](auto& ar) { ar.bytes(blob, 1); })); // value -> bytes
    CHECK(layout([&](auto& ar) { ar.value(u8); }) != layout([&](auto& ar) { ar.value(true); }));
    CHECK(base != layout([&](auto& ar) { ar.value(Fixed{}); })); // same width, other kind
    const std::uint16_t u16 = 0;
    CHECK(layout([&](auto& ar) { ar.value(Mode::Idle); }) != layout([&](auto& ar) { ar.value(u16); }));

    CHECK(layout([&](auto& ar) {
              ar.value(i32);
              ar.value(i16);
          }) != layout([&](auto& ar) {
              ar.value(i16);
              ar.value(i32);
          })); // order
    CHECK(layout([&](auto& ar) { ar.marker("ab"); }) != layout([&](auto& ar) { ar.marker("ac"); }));
    CHECK(layout([&](auto& ar) {
              ar.marker("a");
              ar.marker("bc");
          }) != layout([&](auto& ar) {
              ar.marker("ab");
              ar.marker("c");
          }));
}

TEST_CASE("check() fails a load but is ignored by save and hash", "[core][archive]") {
    BinaryWriter writer;
    SaveArchive saver(writer);
    saver.check(false);
    CHECK(saver.ok());

    StateHasher hasher;
    HashArchive hashArchive(hasher);
    hashArchive.check(false);
    CHECK(hashArchive.ok());
    CHECK(hasher.value() == StateHasher{}.value());

    BinaryReader reader(writer.buffer());
    LoadArchive loader(reader);
    loader.check(true);
    CHECK(loader.ok());
    loader.check(false);
    CHECK(reader.error() == ReadError::InvalidValue);
}
