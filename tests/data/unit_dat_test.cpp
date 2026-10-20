#include <kr/data/unit_dat.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using kr::data::AnimLoop;
using kr::data::kUnitDatFileBytes;
using kr::data::parseUnitDat;
using kr::data::UnitAction;
using kr::data::UnitDatError;
using kr::data::UnitDirection;

namespace {

    // The bytes are poked at the offsets of sprites-units.md §2 rather than written in field order, so the
    // test checks the parser against the documented layout, not against itself.
    constexpr std::size_t kRecordsStart = 15680;

    constexpr std::size_t recordAt(std::size_t slot) {
        return kRecordsStart + slot * 7898;
    }

    constexpr std::size_t loopAt(std::size_t slot, std::size_t action, std::size_t direction) {
        return recordAt(slot) + 22 + (action * 8 + direction) * 70;
    }

    void put8(std::vector<std::byte>& bytes, std::size_t at, int value) {
        bytes[at] = static_cast<std::byte>(value & 0xFF);
    }

    void put16(std::vector<std::byte>& bytes, std::size_t at, int value) {
        put8(bytes, at, value);
        put8(bytes, at + 1, value >> 8);
    }

    void put32(std::vector<std::byte>& bytes, std::size_t at, std::int32_t value) {
        const auto bits = static_cast<std::uint32_t>(value);
        for (std::size_t i = 0; i < 4; ++i) {
            put8(bytes, at + i, static_cast<int>((bits >> (8 * i)) & 0xFF));
        }
    }

    void fill(std::vector<std::byte>& bytes, std::size_t from, std::size_t to, std::byte value) {
        for (std::size_t at = from; at < to; ++at) {
            bytes[at] = value;
        }
    }

    std::vector<std::byte> sampleFile() {
        std::vector<std::byte> bytes(kUnitDatFileBytes);
        // Serf carry [fish = 27][NW = 7], the last carry loop.
        const std::size_t carry = (27 * 8 + 7) * 70;
        put16(bytes, carry, 6000);
        put16(bytes, carry + 60, 8);
        put32(bytes, carry + 62, -3);
        put32(bytes, carry + 66, -17);

        const std::size_t r = recordAt(15);
        put16(bytes, r + 0, 200);  // hitPoints
        put16(bytes, r + 2, 40);   // attack
        put16(bytes, r + 4, 60);   // attackHorse
        put16(bytes, r + 6, 1);    // x4
        put16(bytes, r + 8, 3);    // defence
        put16(bytes, r + 10, 12);  // speed
        put16(bytes, r + 12, -2);  // x7
        put16(bytes, r + 14, 9);   // sight
        put8(bytes, r + 16, -4);   // x9
        put8(bytes, r + 17, 5);    // x10
        put16(bytes, r + 18, 1);   // canWalkOut
        put16(bytes, r + 20, 777); // x11

        const std::size_t walkSw = loopAt(15, 0, 5);
        put16(bytes, walkSw, 1234);
        put16(bytes, walkSw + 2, -1);
        put16(bytes, walkSw + 58, 99); // step 30, past the count
        put16(bytes, walkSw + 60, 8);
        put32(bytes, walkSw + 62, 11);
        put32(bytes, walkSw + 66, -12);
        put16(bytes, loopAt(15, 13, 7) + 60, 30); // Unknown/NW, the last loop of the record
        fill(bytes, recordAt(15) + 7862, recordAt(16), std::byte{0x7F}); // TKMUnitSprite2, skipped

        // Slots KaM Remake skips are still read.
        put16(bytes, recordAt(40), 5);
        put16(bytes, loopAt(40, 3, 0), 9269);
        return bytes;
    }

}

TEST_CASE("parseUnitDat reads carry loops and records at the documented offsets", "[data][units]") {
    STATIC_REQUIRE(kUnitDatFileBytes == 339498);
    const auto result = parseUnitDat(sampleFile());
    INFO(result.message);
    REQUIRE(result.ok());
    const auto& file = result.file;
    REQUIRE(file.records.size() == kr::data::kUnitDatRecordCount);

    const auto& carry = file.serfCarry[27][static_cast<std::size_t>(UnitDirection::NW)];
    CHECK(carry.steps[0] == 6000);
    CHECK(carry.count == 8);
    CHECK(carry.moveX == -3);
    CHECK(carry.moveY == -17);
    CHECK(file.serfCarry[0][0] == AnimLoop{});

    const auto& record = file.records[15];
    CHECK(record.stats.hitPoints == 200);
    CHECK(record.stats.attack == 40);
    CHECK(record.stats.attackHorse == 60);
    CHECK(record.stats.x4 == 1);
    CHECK(record.stats.defence == 3);
    CHECK(record.stats.speed == 12);
    CHECK(record.stats.x7 == -2);
    CHECK(record.stats.sight == 9);
    CHECK(record.stats.x9 == -4);
    CHECK(record.stats.x10 == 5);
    CHECK(record.stats.canWalkOut == 1);
    CHECK(record.stats.x11 == 777);

    const auto& walk = record.anim(UnitAction::Walk, UnitDirection::SW);
    CHECK(walk.steps[0] == 1234);
    CHECK(walk.steps[1] == -1);
    CHECK(walk.steps[29] == 99);
    CHECK(walk.count == 8);
    CHECK(walk.moveX == 11);
    CHECK(walk.moveY == -12);
    CHECK(record.anim(UnitAction::Walk, UnitDirection::W) == AnimLoop{});
    CHECK(record.anim(UnitAction::Unknown, UnitDirection::NW).count == 30);

    CHECK(file.records[40].stats.hitPoints == 5);
    CHECK(file.records[40].anim(UnitAction::Die, UnitDirection::N).steps[0] == 9269);
    CHECK(file.records[0] == kr::data::UnitDatRecord{});
}

TEST_CASE("parseUnitDat rejects malformed files", "[data][units]") {
    std::vector<std::byte> bytes = sampleFile();
    bytes.pop_back();
    CHECK(parseUnitDat(bytes).error == UnitDatError::InvalidSize);
    bytes.resize(kUnitDatFileBytes + 1);
    CHECK(parseUnitDat(bytes).error == UnitDatError::InvalidSize);
    CHECK(parseUnitDat({}).error == UnitDatError::InvalidSize);

    bytes = sampleFile();
    put16(bytes, loopAt(4, 1, 2) + 60, 31); // farmer, Work, E
    const auto tooLong = parseUnitDat(bytes);
    CHECK(tooLong.error == UnitDatError::InvalidAnimCount);
    CHECK(tooLong.message.find("unit slot 4 action 1 direction 2") != std::string::npos);

    bytes = sampleFile();
    put16(bytes, (5 * 8 + 3) * 70 + 60, -1); // a negative count is out of range too
    const auto negative = parseUnitDat(bytes);
    CHECK(negative.error == UnitDatError::InvalidAnimCount);
    CHECK(negative.message.find("serf carry ware 5 direction 3") != std::string::npos);

    CHECK(kr::data::readUnitDat("does/not/exist/unit.dat").error == UnitDatError::CannotReadFile);
}
