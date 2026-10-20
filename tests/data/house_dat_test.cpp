#include <kr/data/house_dat.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using kr::data::HouseAction;
using kr::data::HouseDatError;
using kr::data::kHouseDatFileBytes;
using kr::data::parseHouseDat;

namespace {

    // The bytes are poked at the offsets of sprites-houses.md §1 rather than written in field order, so the
    // test checks the parser against the documented layout, not against itself.
    constexpr std::size_t kRecordsStart = 2100;

    constexpr std::size_t recordAt(std::size_t id) {
        return kRecordsStart + id * kr::data::kHouseDatRecordBytes;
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
        std::vector<std::byte> bytes(kHouseDatFileBytes);
        // Beast loop [stables][beast 4][age 2] = index 29, the last one.
        put16(bytes, 29 * 70, 1981);
        put16(bytes, 29 * 70 + 60, 30);
        put32(bytes, 29 * 70 + 62, -93);
        put32(bytes, 29 * 70 + 66, -88);

        const std::size_t r = recordAt(1);
        put16(bytes, r + 0, 101);
        put16(bytes, r + 2, 102);
        put16(bytes, r + 4, 103);
        put16(bytes, r + 6, -1);
        put16(bytes, r + 8 + (2 * 5 + 2) * 2, 555);  // supplyIn slot 2, amount 3
        put16(bytes, r + 48 + (3 * 5 + 4) * 2, 666); // supplyOut slot 3, amount 5
        const std::size_t flag1 = r + 88 + 8 * 70;
        put16(bytes, flag1, 1179);
        put16(bytes, flag1 + 58, 7); // step 30, past the count
        put16(bytes, flag1 + 60, 10);
        put32(bytes, flag1 + 62, -80);
        put32(bytes, flag1 + 66, -33);
        put16(bytes, r + 88 + 18 * 70 + 60, 6); // Fire8 count
        put32(bytes, r + 88 + 18 * 70 + 66, -40);
        put16(bytes, r + 1418, 23);
        put16(bytes, r + 1420, 140);
        put16(bytes, r + 1422, 0x7777); // a1, skipped
        put8(bytes, r + 1424, -1);
        put8(bytes, r + 1425, 2);
        put8(bytes, r + 1426, -5);
        put8(bytes, r + 1427, 7);
        put8(bytes, r + 1428 + 1, -1); // buildArea[0][1]
        put8(bytes, r + 1428 + 99, 1); // buildArea[9][9]
        put8(bytes, r + 1528, 5);
        put8(bytes, r + 1529, 6);
        put32(bytes, r + 1530 + (6 + 5) * 8, -55); // stone, level 6
        put32(bytes, r + 1530 + (6 + 5) * 8 + 4, 15);
        fill(bytes, r + 1626, r + 1634, std::byte{0x7F}); // a5, SizeArea, SizeX.. sy2
        put16(bytes, r + 1634, 3);
        put16(bytes, r + 1636, 8);
        put8(bytes, r + 1638, 4);
        put8(bytes, r + 1641, -1);
        put8(bytes, r + 1642, 7);
        put8(bytes, r + 1646, 2);
        put16(bytes, r + 1647, 550);
        put16(bytes, r + 1649, 10);
        put8(bytes, r + 1651, 9);
        fill(bytes, r + 1652, r + 1688, std::byte{0x7F}); // Foot1, Foot2

        // The unused slot holds garbage (counts of 0xFFFF) that must not be read.
        fill(bytes, recordAt(26), recordAt(27), std::byte{0xFF});
        put16(bytes, recordAt(28) + 1647, 400);
        return bytes;
    }

}

TEST_CASE("parseHouseDat reads beasts and records at the documented offsets", "[data][houses]") {
    const auto result = parseHouseDat(sampleFile());
    INFO(result.message);
    REQUIRE(result.ok());
    const auto& file = result.file;

    const auto& beast = file.beasts[kr::data::houseDatBeastIndex(1, 4, 2)];
    CHECK(beast.steps[0] == 1981);
    CHECK(beast.count == 30);
    CHECK(beast.moveX == -93);
    CHECK(beast.moveY == -88);
    CHECK(file.beasts[0] == kr::data::HouseAnimLoop{});

    for (std::size_t id = 0; id < kr::data::kHouseDatRecordCount; ++id) {
        INFO("record " << id);
        CHECK(file.records[id].has_value() == (id != kr::data::kHouseDatUnusedRecord));
    }

    REQUIRE(file.records[1]);
    const auto& record = *file.records[1];
    CHECK(record.stonePic == 101);
    CHECK(record.woodPic == 102);
    CHECK(record.woodPal == 103);
    CHECK(record.stonePal == -1);
    CHECK(record.supplyIn[2][2] == 555);
    CHECK(record.supplyOut[3][4] == 666);
    const auto& flag1 = record.anim(HouseAction::Flag1);
    CHECK(flag1.steps[0] == 1179);
    CHECK(flag1.steps[29] == 7);
    CHECK(flag1.count == 10);
    CHECK(flag1.moveX == -80);
    CHECK(flag1.moveY == -33);
    CHECK(record.anim(HouseAction::Fire8).count == 6);
    CHECK(record.anim(HouseAction::Fire8).moveY == -40);
    CHECK(record.anim(HouseAction::Work1) == kr::data::HouseAnimLoop{});
    CHECK(record.woodPicSteps == 23);
    CHECK(record.stonePicSteps == 140);
    CHECK(record.entranceOffsetX == -1);
    CHECK(record.entranceOffsetY == 2);
    CHECK(record.entranceOffsetXpx == -5);
    CHECK(record.entranceOffsetYpx == 7);
    CHECK(record.buildArea[0][1] == -1);
    CHECK(record.buildArea[9][9] == 1);
    CHECK(record.woodCost == 5);
    CHECK(record.stoneCost == 6);
    CHECK(record.buildSupply[1][5].moveX == -55);
    CHECK(record.buildSupply[1][5].moveY == 15);
    CHECK(record.buildSupply[0][0] == kr::data::HouseBuildSupplyOffset{});
    CHECK(record.workerWork == 3);
    CHECK(record.workerRest == 8);
    CHECK(record.wareInput[0] == 4);
    CHECK(record.wareInput[3] == -1);
    CHECK(record.wareOutput[0] == 7);
    CHECK(record.resProductionX == 2);
    CHECK(record.maxHealth == 550);
    CHECK(record.sight == 10);
    CHECK(record.workerType == 9);

    REQUIRE(file.records[28]);
    CHECK(file.records[28]->maxHealth == 400);
}

TEST_CASE("parseHouseDat rejects malformed files", "[data][houses]") {
    std::vector<std::byte> bytes = sampleFile();
    bytes.pop_back();
    CHECK(parseHouseDat(bytes).error == HouseDatError::InvalidSize);
    bytes.resize(kHouseDatFileBytes + 1);
    CHECK(parseHouseDat(bytes).error == HouseDatError::InvalidSize);
    CHECK(parseHouseDat({}).error == HouseDatError::InvalidSize);

    bytes = sampleFile();
    put16(bytes, recordAt(3) + 88 + 60, 31); // Work1 of the coal mine
    const auto tooLong = parseHouseDat(bytes);
    CHECK(tooLong.error == HouseDatError::InvalidAnimCount);
    CHECK(tooLong.message.find("house 3 action 0") != std::string::npos);

    bytes = sampleFile();
    put16(bytes, 5 * 70 + 60, -1); // a negative count is out of range too
    const auto negative = parseHouseDat(bytes);
    CHECK(negative.error == HouseDatError::InvalidAnimCount);
    CHECK(negative.message.find("beast loop 5") != std::string::npos);

    bytes = sampleFile();
    put16(bytes, recordAt(3) + 88 + 60, 30);
    CHECK(parseHouseDat(bytes).ok());

    CHECK(kr::data::readHouseDat("does/not/exist/houses.dat").error == HouseDatError::CannotReadFile);
}
