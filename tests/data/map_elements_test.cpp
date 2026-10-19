#include <kr/core/binary_stream.hpp>
#include <kr/data/map_elements.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <vector>

namespace fs = std::filesystem;

using kr::data::kMapElementCount;
using kr::data::kMapElementRecordBytes;
using kr::data::MapElement;
using kr::data::MapElementsError;
using kr::data::parseMapElements;
using kr::data::readMapElements;

namespace {

    struct Record {
        std::vector<std::int16_t> steps;
        std::int16_t frameCount = 0;
        std::array<std::uint32_t, 6> flags{}; // CuttableTree .. DontPlantNear as stored
        std::int8_t stump = -1;
        std::uint32_t canBeRemoved = 0;
    };

    void writeRecord(kr::core::BinaryWriter& writer, const Record& record) {
        for (std::size_t i = 0; i < 30; ++i) {
            writer.writeI16(i < record.steps.size() ? record.steps[i] : std::int16_t{0x55});
        }
        writer.writeI16(record.frameCount);
        writer.writeI32(-7); // MoveX
        writer.writeI32(9);  // MoveY
        for (const std::uint32_t flag : record.flags) {
            writer.writeU32(flag);
        }
        writer.writeI8(record.stump);
        writer.writeU32(record.canBeRemoved);
    }

    std::vector<std::byte> fileOf(const std::vector<Record>& records) {
        kr::core::BinaryWriter writer;
        for (const Record& record : records) {
            writeRecord(writer, record);
        }
        return writer.takeBuffer();
    }

}

TEST_CASE("parseMapElements reads 99-byte records and leaves missing ids empty", "[data][mapelem]") {
    Record tree{
        .steps = {243, 244, 245}, .frameCount = 3, .flags = {1, 0, 0xFFFFFFFFU, 0, 1, 0}, .stump = 37};
    Record field{.steps = {57}, .frameCount = 1, .flags = {0, 0, 0, 1, 0, 2}, .canBeRemoved = 1};
    const std::vector<std::byte> bytes = fileOf({tree, field});
    REQUIRE(bytes.size() == 2 * kMapElementRecordBytes);

    const auto result = parseMapElements(bytes);
    INFO(result.message);
    REQUIRE(result.ok());
    CHECK(result.recordCount == 2);

    const MapElement& first = result.elements[0];
    CHECK(first.frameCount == 3);
    CHECK(first.steps[0] == 243);
    CHECK(first.steps[2] == 245);
    CHECK(first.steps[3] == 0); // file filler past the frame count is dropped
    CHECK(first.diagonalBlocked == false);
    CHECK(first.allBlocked == true); // any non-zero LongBool is true
    CHECK(first.wineOrCorn == false);
    CHECK(first.dontPlantNear == false);
    CHECK(first.stump == 37);
    CHECK(first.canBeRemoved == false);

    const MapElement& second = result.elements[1];
    CHECK(second.frameCount == 1);
    CHECK(second.wineOrCorn == true);
    CHECK(second.dontPlantNear == true);
    CHECK(second.stump == -1);
    CHECK(second.canBeRemoved == true);

    CHECK(result.elements[2] == MapElement{});
    CHECK(result.elements[255] == MapElement{});
}

TEST_CASE("parseMapElements applies KaM Remake's object 63 override", "[data][mapelem]") {
    std::vector<Record> records(64, Record{.steps = {1, 2}, .frameCount = 2, .flags = {1, 1, 1, 1, 1, 1}});
    const auto result = parseMapElements(fileOf(records));
    REQUIRE(result.ok());
    const MapElement& overridden = result.elements[kr::data::kMapElementOverridden];
    CHECK(overridden.frameCount == 1);
    CHECK(overridden.steps[0] == 16);
    CHECK(overridden.steps[1] == 0);
    CHECK_FALSE(overridden.diagonalBlocked);
    CHECK_FALSE(overridden.allBlocked);
    CHECK(overridden.stump == -1);
    CHECK(overridden.canBeRemoved);
    CHECK(result.elements[62].allBlocked);

    // Applied even when the file is too short to define object 63, as in KaM Remake.
    const auto empty = parseMapElements({});
    REQUIRE(empty.ok());
    CHECK(empty.recordCount == 0);
    CHECK(empty.elements[63].frameCount == 1);
}

TEST_CASE("parseMapElements rejects malformed files", "[data][mapelem]") {
    std::vector<std::byte> bytes = fileOf({Record{}});
    bytes.pop_back();
    CHECK(parseMapElements(bytes).error == MapElementsError::InvalidSize);

    const std::vector<Record> tooMany(kMapElementCount + 1);
    CHECK(parseMapElements(fileOf(tooMany)).error == MapElementsError::TooManyRecords);
    CHECK(parseMapElements(fileOf(std::vector<Record>(kMapElementCount))).ok());

    for (const std::int16_t frameCount : {std::int16_t{-1}, std::int16_t{31}}) {
        const auto result =
            parseMapElements(fileOf({Record{}, Record{.steps = {}, .frameCount = frameCount}}));
        CHECK(result.error == MapElementsError::InvalidFrameCount);
        CHECK(result.message.find("object 1") != std::string::npos);
    }
    CHECK(parseMapElements(fileOf({Record{.steps = {}, .frameCount = 30}})).ok());

    CHECK(readMapElements("does/not/exist/mapelem.dat").error == MapElementsError::CannotReadFile);
}

// Opt-in: runs only when KR_KAM_REMAKE_DIR points at a KaM Remake installation.
TEST_CASE("KaM Remake mapelem.dat parses", "[data][mapelem][kam-remake]") {
    const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
    if (dir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR not set");
    }
    const fs::path path = fs::path(dir) / "data" / "defines" / "mapelem.dat";
    const auto result = readMapElements(path);
    INFO(result.message);
    REQUIRE(result.ok());
    CHECK(result.recordCount == 254);
    CHECK(result.elements[69].steps[0] == 244);
    CHECK(result.elements[63].frameCount == 1);
    CHECK(result.elements[63].steps[0] == 16);
    CHECK(result.elements[254] == MapElement{});

    // Falling-tree objects of KaM Remake's CHOPABLE_TREES: Stump is the stump object id of its table row.
    constexpr std::array<int, 13> kFalling = {91, 96, 101, 106, 111, 115, 120, 125, 152, 156, 161, 166, 171};
    constexpr std::array<int, 13> kStumps = {37, 49, 41, 45, 41, 25, 25, 64, 29, 29, 33, 33, 33};
    for (std::size_t i = 0; i < kFalling.size(); ++i) {
        INFO("object " << kFalling[i]);
        CHECK(int{result.elements[static_cast<std::size_t>(kFalling[i])].stump} == kStumps[i]);
    }

    // The file writes LongBool true as 1, read straight from the bytes.
    std::ifstream stream(path, std::ios::binary);
    const std::vector<char> raw{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    std::set<std::uint32_t> longBools;
    constexpr std::array<std::size_t, 7> kOffsets = {70, 74, 78, 82, 86, 90, 95};
    for (std::size_t record = 0; record < result.recordCount; ++record) {
        for (const std::size_t offset : kOffsets) {
            const std::size_t at = record * kMapElementRecordBytes + offset;
            std::uint32_t value = 0;
            for (std::size_t b = 0; b < 4; ++b) {
                value |= std::uint32_t{static_cast<unsigned char>(raw[at + b])} << (8 * b);
            }
            longBools.insert(value);
        }
    }
    CHECK(longBools == std::set<std::uint32_t>{0, 1});
}
