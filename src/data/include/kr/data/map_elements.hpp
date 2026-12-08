#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>

namespace kr::data {

    // Reader for KaM Remake's map object definitions (data/defines/mapelem.dat),
    // docs/research/kam-remake/sprites-mapelem.md §1.
    //
    // The file is a bare array of 99-byte little-endian records, no header; record i defines map object id i
    // (the id stored in .map tiles). Layout: i16[30] animation steps, i16 frame count, i32 MoveX, i32 MoveY,
    // LongBool CuttableTree, DiagonalBlocked, AllBlocked, WineOrCorn, CanGrow, DontPlantNear, i8 Stump,
    // LongBool CanBeRemoved. MoveX/Y, CuttableTree and CanGrow are unused by KaM Remake and skipped here.
    //
    // The result is a neutral copy of the file, with one exception: object 63 gets the override KaM Remake
    // applies after loading, so the result is what KaM Remake shows, not what the file says.

    inline constexpr std::size_t kMapElementCount = 256; // object ids 0..255
    inline constexpr std::size_t kMapElementRecordBytes = 99;
    inline constexpr std::size_t kMapElementMaxFrames = 30;
    // Reserved ids (KaM Remake KM_TerrainTypes): an invisible wall, an attribute-less object used to clear a
    // tile, and "no object" (data::kMapObjectNone).
    inline constexpr std::uint8_t kMapElementBlock = 61;
    inline constexpr std::uint8_t kMapElementInvisible = 254;
    // The object KaM Remake redefines after loading (see the file comment).
    inline constexpr std::uint8_t kMapElementOverridden = 63;

    // All-zero for ids the file does not define, as in KaM Remake (frameCount 0 = invisible).
    struct MapElement {
        // Animation frames as stored: 0-based indices into Trees.rxx, so the sprite number is step + 1.
        // Entries from frameCount on are zero.
        std::array<std::int16_t, kMapElementMaxFrames> steps{};
        std::uint8_t frameCount = 0; // 0..kMapElementMaxFrames
        bool diagonalBlocked = false;
        bool allBlocked = false; // everything except building is blocked
        bool wineOrCorn = false;
        bool dontPlantNear = false;
        bool canBeRemoved = false; // a house may be built over it
        // -1 for ordinary objects; other values mark a falling tree (KaM Remake only tests for != -1).
        std::int8_t stump = 0;

        friend bool operator==(const MapElement&, const MapElement&) = default;
    };

    // Indexed by object id.
    using MapElements = std::array<MapElement, kMapElementCount>;

    enum class MapElementsError : std::uint8_t {
        None,
        CannotReadFile,    // file missing, unreadable or larger than kMapElementsMaxFileBytes
        InvalidSize,       // size not a multiple of kMapElementRecordBytes
        TooManyRecords,    // more than kMapElementCount records
        InvalidFrameCount, // frame count negative or above kMapElementMaxFrames
    };

    // Far above a valid file, so a bigger one is not worth loading just to report TooManyRecords.
    inline constexpr std::size_t kMapElementsMaxFileBytes = std::size_t{1} << 20;

    [[nodiscard]] std::string_view toString(MapElementsError error) noexcept;

    // No exceptions for format errors: the result carries either the elements or the first error found.
    struct MapElementsResult {
        MapElementsError error = MapElementsError::None;
        std::string message;                                 // empty on success
        std::size_t recordCount = 0;                         // records present in the file (KaM Remake's 254)
        std::array<MapElement, kMapElementCount> elements{}; // meaningful only when ok()

        [[nodiscard]] bool ok() const noexcept { return error == MapElementsError::None; }
    };

    // Parses a whole mapelem.dat held in memory.
    [[nodiscard]] MapElementsResult parseMapElements(std::span<const std::byte> fileBytes);

    // Reads `path` from disk and parses it.
    [[nodiscard]] MapElementsResult readMapElements(const std::filesystem::path& path);

}
