#include "anim_loop_reader.hpp"

#include <kr/core/binary_stream.hpp>
#include <kr/data/unit_dat.hpp>

#include <cassert>
#include <fstream>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace kr::data {

    namespace {

        void readStats(core::BinaryReader& reader, UnitStats& stats) noexcept {
            stats.hitPoints = reader.readI16();
            stats.attack = reader.readI16();
            stats.attackHorse = reader.readI16();
            stats.x4 = reader.readI16();
            stats.defence = reader.readI16();
            stats.speed = reader.readI16();
            stats.x7 = reader.readI16();
            stats.sight = reader.readI16();
            stats.x9 = reader.readI8();
            stats.x10 = reader.readI8();
            stats.canWalkOut = reader.readI16();
            stats.x11 = reader.readI16();
        }

        // Precondition: the reader holds exactly one record.
        void readRecord(core::BinaryReader& reader, UnitDatRecord& record) noexcept {
            readStats(reader, record.stats);
            for (auto& action : record.anims) {
                for (auto& loop : action) {
                    readAnimLoop(reader, loop);
                }
            }
            // TKMUnitSprite2 (i16[18]) closes the record; KaM Remake never uses it.
        }

        UnitDatResult fail(UnitDatError error, std::string message) {
            UnitDatResult result;
            result.error = error;
            result.message = std::move(message);
            return result;
        }

        UnitDatResult badCount(const std::string& where, std::size_t direction, const AnimLoop& loop) {
            return fail(UnitDatError::InvalidAnimCount, where + " direction " + std::to_string(direction) +
                                                            ": animation count " +
                                                            std::to_string(loop.count) + " outside 0..30");
        }

    }

    std::string_view toString(UnitDatError error) noexcept {
        switch (error) {
        case UnitDatError::None:
            return "no error";
        case UnitDatError::CannotReadFile:
            return "cannot read file";
        case UnitDatError::InvalidSize:
            return "file size is not 339498 bytes";
        case UnitDatError::InvalidAnimCount:
            return "unit animation count out of range";
        }
        return "unknown error";
    }

    UnitDatResult parseUnitDat(std::span<const std::byte> fileBytes) {
        if (fileBytes.size() != kUnitDatFileBytes) {
            return fail(UnitDatError::InvalidSize,
                        std::to_string(fileBytes.size()) + " bytes, expected 339498");
        }

        UnitDatResult result;
        core::BinaryReader carryReader(fileBytes.first(kUnitDatCarryBytes));
        for (std::size_t ware = 0; ware < kUnitDatCarryWares; ++ware) {
            for (std::size_t dir = 0; dir < kUnitDirectionCount; ++dir) {
                AnimLoop& loop = result.file.serfCarry[ware][dir];
                readAnimLoop(carryReader, loop);
                if (!animCountInRange(loop)) {
                    return badCount("serf carry ware " + std::to_string(ware), dir, loop);
                }
            }
        }
        assert(carryReader.ok()); // the size check guarantees all carry loops fit

        result.file.records.resize(kUnitDatRecordCount);
        std::size_t offset = kUnitDatCarryBytes;
        for (std::size_t slot = 0; slot < kUnitDatRecordCount; ++slot, offset += kUnitDatRecordBytes) {
            core::BinaryReader reader(fileBytes.subspan(offset, kUnitDatRecordBytes));
            UnitDatRecord& record = result.file.records[slot];
            readRecord(reader, record);
            assert(reader.ok()); // the record span always holds a whole record
            for (std::size_t action = 0; action < kUnitActionCount; ++action) {
                for (std::size_t dir = 0; dir < kUnitDirectionCount; ++dir) {
                    if (!animCountInRange(record.anims[action][dir])) {
                        return badCount("unit slot " + std::to_string(slot) + " action " +
                                            std::to_string(action),
                                        dir, record.anims[action][dir]);
                    }
                }
            }
        }
        return result;
    }

    UnitDatResult readUnitDat(const std::filesystem::path& path) {
        const auto failure = [&] {
            return fail(UnitDatError::CannotReadFile, "cannot read " + path.string());
        };

        std::error_code ec;
        const std::uintmax_t size = std::filesystem::file_size(path, ec);
        if (ec) {
            return failure();
        }
        if (size != kUnitDatFileBytes) {
            return fail(UnitDatError::InvalidSize,
                        path.string() + ": " + std::to_string(size) + " bytes, expected 339498");
        }
        std::ifstream stream(path, std::ios::binary);
        if (!stream) {
            return failure();
        }
        std::vector<std::byte> bytes(kUnitDatFileBytes);
        stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (static_cast<std::size_t>(stream.gcount()) != bytes.size()) {
            return failure();
        }
        return parseUnitDat(bytes);
    }

}
