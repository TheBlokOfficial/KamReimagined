#include <kr/core/binary_stream.hpp>
#include <kr/data/house_dat.hpp>

#include <cassert>
#include <fstream>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace kr::data {

    namespace {

        void readAnimLoop(core::BinaryReader& reader, HouseAnimLoop& loop) noexcept {
            for (auto& step : loop.steps) {
                step = reader.readI16();
            }
            loop.count = reader.readU16(); // i16 in the file; a negative count shows up as > 30
            loop.moveX = reader.readI32();
            loop.moveY = reader.readI32();
        }

        void readWareSprites(core::BinaryReader& reader, HouseWareSprites& sprites) noexcept {
            for (auto& slot : sprites) {
                for (auto& sprite : slot) {
                    sprite = reader.readI16();
                }
            }
        }

        // Precondition: the reader holds exactly one record.
        void readRecord(core::BinaryReader& reader, HouseDatRecord& record) noexcept {
            record.stonePic = reader.readI16();
            record.woodPic = reader.readI16();
            record.woodPal = reader.readI16();
            record.stonePal = reader.readI16();
            readWareSprites(reader, record.supplyIn);
            readWareSprites(reader, record.supplyOut);
            for (auto& anim : record.anims) {
                readAnimLoop(reader, anim);
            }
            record.woodPicSteps = reader.readU16();
            record.stonePicSteps = reader.readU16();
            (void)reader.readI16(); // a1
            record.entranceOffsetX = reader.readI8();
            record.entranceOffsetY = reader.readI8();
            record.entranceOffsetXpx = reader.readI8();
            record.entranceOffsetYpx = reader.readI8();
            for (auto& row : record.buildArea) {
                for (auto& cell : row) {
                    cell = reader.readI8();
                }
            }
            record.woodCost = reader.readU8();
            record.stoneCost = reader.readU8();
            for (auto& material : record.buildSupply) {
                for (auto& level : material) {
                    level.moveX = reader.readI32();
                    level.moveY = reader.readI32();
                }
            }
            (void)reader.readI16(); // a5
            (void)reader.readI16(); // SizeArea
            (void)reader.readU32(); // SizeX, SizeY, sx2, sy2
            record.workerWork = reader.readI16();
            record.workerRest = reader.readI16();
            for (auto& ware : record.wareInput) {
                ware = reader.readI8();
            }
            for (auto& ware : record.wareOutput) {
                ware = reader.readI8();
            }
            record.resProductionX = reader.readI8();
            record.maxHealth = reader.readI16();
            record.sight = reader.readI16();
            record.workerType = reader.readI8();
            // Foot1 (i8[12]) and Foot2 (i16[12]) close the record.
        }

        bool countInRange(const HouseAnimLoop& loop) noexcept {
            return loop.count <= kHouseAnimMaxSteps;
        }

        HouseDatResult fail(HouseDatError error, std::string message) {
            HouseDatResult result;
            result.error = error;
            result.message = std::move(message);
            return result;
        }

        HouseDatResult badCount(const std::string& where, const HouseAnimLoop& loop) {
            return fail(HouseDatError::InvalidAnimCount,
                        where + ": animation count " + std::to_string(loop.count) + " outside 0..30");
        }

    }

    std::string_view toString(HouseDatError error) noexcept {
        switch (error) {
        case HouseDatError::None:
            return "no error";
        case HouseDatError::CannotReadFile:
            return "cannot read file";
        case HouseDatError::InvalidSize:
            return "file size is not 51052 bytes";
        case HouseDatError::InvalidAnimCount:
            return "house animation count out of range";
        }
        return "unknown error";
    }

    HouseDatResult parseHouseDat(std::span<const std::byte> fileBytes) {
        if (fileBytes.size() != kHouseDatFileBytes) {
            return fail(HouseDatError::InvalidSize,
                        std::to_string(fileBytes.size()) + " bytes, expected 51052");
        }

        HouseDatResult result;
        core::BinaryReader beastReader(fileBytes.first(kHouseDatBeastLoops * kHouseAnimLoopBytes));
        for (std::size_t i = 0; i < kHouseDatBeastLoops; ++i) {
            readAnimLoop(beastReader, result.file.beasts[i]);
            if (!countInRange(result.file.beasts[i])) {
                return badCount("beast loop " + std::to_string(i), result.file.beasts[i]);
            }
        }
        assert(beastReader.ok()); // the size check guarantees all beast loops fit

        std::size_t offset = kHouseDatBeastLoops * kHouseAnimLoopBytes;
        for (std::size_t id = 0; id < kHouseDatRecordCount; ++id, offset += kHouseDatRecordBytes) {
            if (id == kHouseDatUnusedRecord) {
                continue; // KaM Remake skips this slot; its bytes are never read
            }
            core::BinaryReader reader(fileBytes.subspan(offset, kHouseDatRecordBytes));
            HouseDatRecord& record = result.file.records[id].emplace();
            readRecord(reader, record);
            assert(reader.ok()); // the record span always holds a whole record
            for (std::size_t action = 0; action < kHouseActionCount; ++action) {
                if (!countInRange(record.anims[action])) {
                    return badCount("house " + std::to_string(id) + " action " + std::to_string(action),
                                    record.anims[action]);
                }
            }
        }
        return result;
    }

    HouseDatResult readHouseDat(const std::filesystem::path& path) {
        const auto failure = [&] {
            return fail(HouseDatError::CannotReadFile, "cannot read " + path.string());
        };

        std::error_code ec;
        const std::uintmax_t size = std::filesystem::file_size(path, ec);
        if (ec) {
            return failure();
        }
        if (size != kHouseDatFileBytes) {
            return fail(HouseDatError::InvalidSize,
                        path.string() + ": " + std::to_string(size) + " bytes, expected 51052");
        }
        std::ifstream stream(path, std::ios::binary);
        if (!stream) {
            return failure();
        }
        std::vector<std::byte> bytes(kHouseDatFileBytes);
        stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (static_cast<std::size_t>(stream.gcount()) != bytes.size()) {
            return failure();
        }
        return parseHouseDat(bytes);
    }

}
