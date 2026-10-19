#include <kr/core/binary_stream.hpp>
#include <kr/data/map_elements.hpp>

#include <fstream>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace kr::data {

    namespace {

        // LongBool is 4 bytes; Delphi treats any non-zero value as true.
        bool readLongBool(core::BinaryReader& reader) noexcept {
            return reader.readU32() != 0;
        }

        // Reads one record; precondition: at least kMapElementRecordBytes remain. Returns the raw frame count
        // so the caller can report it before it is narrowed.
        std::int16_t readRecord(core::BinaryReader& reader, MapElement& element) noexcept {
            for (auto& step : element.steps) {
                step = reader.readI16();
            }
            const std::int16_t frameCount = reader.readI16();
            (void)reader.readI32();     // MoveX
            (void)reader.readI32();     // MoveY
            (void)readLongBool(reader); // CuttableTree
            element.diagonalBlocked = readLongBool(reader);
            element.allBlocked = readLongBool(reader);
            element.wineOrCorn = readLongBool(reader);
            (void)readLongBool(reader); // CanGrow
            element.dontPlantNear = readLongBool(reader);
            element.stump = reader.readI8();
            element.canBeRemoved = readLongBool(reader);
            return frameCount;
        }

        // KaM Remake (KM_ResMapElements.pas LoadFromFile) redefines object 63 as a plain, removable
        // sprite 17.
        void applyRemakeOverride(MapElement& element) noexcept {
            element = MapElement{};
            element.frameCount = 1;
            element.steps[0] = 16;
            element.stump = -1;
            element.canBeRemoved = true;
        }

        MapElementsResult fail(MapElementsError error, std::string message) {
            MapElementsResult result;
            result.error = error;
            result.message = std::move(message);
            return result;
        }

    }

    std::string_view toString(MapElementsError error) noexcept {
        switch (error) {
        case MapElementsError::None:
            return "no error";
        case MapElementsError::CannotReadFile:
            return "cannot read file";
        case MapElementsError::InvalidSize:
            return "file size is not a whole number of records";
        case MapElementsError::TooManyRecords:
            return "too many map element records";
        case MapElementsError::InvalidFrameCount:
            return "map element frame count out of range";
        }
        return "unknown error";
    }

    MapElementsResult parseMapElements(std::span<const std::byte> fileBytes) {
        if (fileBytes.size() % kMapElementRecordBytes != 0) {
            return fail(MapElementsError::InvalidSize,
                        std::to_string(fileBytes.size()) + " bytes is not a multiple of 99");
        }
        const std::size_t count = fileBytes.size() / kMapElementRecordBytes;
        if (count > kMapElementCount) {
            return fail(MapElementsError::TooManyRecords,
                        std::to_string(count) + " records, at most 256 allowed");
        }

        MapElementsResult result;
        result.recordCount = count;
        core::BinaryReader reader(fileBytes);
        for (std::size_t id = 0; id < count; ++id) {
            MapElement& element = result.elements[id];
            const std::int16_t frameCount = readRecord(reader, element);
            if (frameCount < 0 || static_cast<std::size_t>(frameCount) > kMapElementMaxFrames) {
                return fail(MapElementsError::InvalidFrameCount,
                            "object " + std::to_string(id) + ": frame count " + std::to_string(frameCount) +
                                " outside 0..30");
            }
            element.frameCount = static_cast<std::uint8_t>(frameCount);
            // Steps past the frame count are leftovers nobody reads; zero them so equal objects compare
            // equal.
            for (std::size_t i = element.frameCount; i < kMapElementMaxFrames; ++i) {
                element.steps[i] = 0;
            }
        }
        applyRemakeOverride(result.elements[kMapElementOverridden]);
        return result;
    }

    MapElementsResult readMapElements(const std::filesystem::path& path) {
        const auto failure = [&] {
            return fail(MapElementsError::CannotReadFile, "cannot read " + path.string());
        };

        std::error_code ec;
        const std::uintmax_t size = std::filesystem::file_size(path, ec);
        if (ec || size > kMapElementsMaxFileBytes) {
            return failure();
        }
        std::ifstream stream(path, std::ios::binary);
        if (!stream) {
            return failure();
        }
        std::vector<std::byte> bytes(static_cast<std::size_t>(size));
        stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (static_cast<std::size_t>(stream.gcount()) != bytes.size()) {
            return failure();
        }
        return parseMapElements(bytes);
    }

}
