#pragma once

#include <kr/data/anim_loop.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace kr::data {

    // Reader for KaM Remake's unit definitions (data/defines/unit.dat),
    // docs/research/kam-remake/sprites-units.md §2-§3.
    //
    // Little-endian, packed: 28 x 8 serf carry loops (15680 bytes), then 41 unit records of 7898 bytes
    // indexed by file slot (0 = serf ... 37 = duck). Each record holds 22 bytes of stats, 14 actions x 8
    // directions of animation loops, and 36 bytes KaM Remake reads but never uses (skipped here). Sprite
    // indices are 0-based into Units.rxx (sprite number = value + 1).
    //
    // The result is a neutral copy of the file: slots 28, 29 and 38..40, which KaM Remake skips, are read
    // like the rest, and no post-load fix is applied.

    inline constexpr std::size_t kUnitDirectionCount = 8;
    inline constexpr std::size_t kUnitActionCount = 14;
    inline constexpr std::size_t kUnitDatCarryWares = 28; // trunk .. fish
    inline constexpr std::size_t kUnitDatRecordCount = 41;
    inline constexpr std::size_t kUnitDatStatsBytes = 22;
    inline constexpr std::size_t kUnitDatRecordBytes = 7898;
    inline constexpr std::size_t kUnitDatCarryBytes =
        kUnitDatCarryWares * kUnitDirectionCount * kAnimLoopBytes;
    inline constexpr std::size_t kUnitDatFileBytes =
        kUnitDatCarryBytes + kUnitDatRecordCount * kUnitDatRecordBytes; // 339498

    // Table column order (KaM Remake dirN..dirNW).
    enum class UnitDirection : std::uint8_t { N, NE, E, SE, S, SW, W, NW };

    // Animation of a unit, in the order of the record's loops (KaM Remake TKMUnitActionType minus 120).
    enum class UnitAction : std::uint8_t {
        Walk,
        Work,
        Special,
        Die,
        Work1,
        Work2,
        WorkEnd,
        Eat,
        WalkArm,
        WalkTool,
        WalkBooty,
        WalkTool2,
        WalkBooty2,
        Unknown,
    };

    // TKMUnitSpecLegacy; the x* fields have no known meaning and are kept for completeness.
    struct UnitStats {
        std::int16_t hitPoints = 0;
        std::int16_t attack = 0;
        std::int16_t attackHorse = 0;
        std::int16_t x4 = 0;
        std::int16_t defence = 0;
        std::int16_t speed = 0;
        std::int16_t x7 = 0;
        std::int16_t sight = 0;
        std::int8_t x9 = 0;
        std::int8_t x10 = 0;
        std::int16_t canWalkOut = 0;
        std::int16_t x11 = 0;

        friend bool operator==(const UnitStats&, const UnitStats&) = default;
    };

    using UnitDirectionLoops = std::array<AnimLoop, kUnitDirectionCount>; // indexed by UnitDirection

    struct UnitDatRecord {
        UnitStats stats;
        std::array<UnitDirectionLoops, kUnitActionCount> anims{}; // [UnitAction][UnitDirection]; move unused

        [[nodiscard]] const AnimLoop& anim(UnitAction action, UnitDirection direction) const noexcept {
            return anims[static_cast<std::size_t>(action)][static_cast<std::size_t>(direction)];
        }

        friend bool operator==(const UnitDatRecord&, const UnitDatRecord&) = default;
    };

    struct UnitDatFile {
        // [ware][UnitDirection]; ware = KaM Remake TKMWareType - 1. moveX/moveY offset the load from the
        // serf.
        std::array<UnitDirectionLoops, kUnitDatCarryWares> serfCarry{};
        // By file slot, kUnitDatRecordCount entries once parsed. A vector because the records total ~330 KB.
        std::vector<UnitDatRecord> records;

        friend bool operator==(const UnitDatFile&, const UnitDatFile&) = default;
    };

    enum class UnitDatError : std::uint8_t {
        None,
        CannotReadFile,   // file missing or unreadable
        InvalidSize,      // size is not kUnitDatFileBytes
        InvalidAnimCount, // an animation loop's count is above kAnimLoopMaxSteps
    };

    [[nodiscard]] std::string_view toString(UnitDatError error) noexcept;

    // No exceptions for format errors: the result carries either the file or the first error found.
    struct UnitDatResult {
        UnitDatError error = UnitDatError::None;
        std::string message; // empty on success
        UnitDatFile file;    // meaningful only when ok()

        [[nodiscard]] bool ok() const noexcept { return error == UnitDatError::None; }
    };

    // Parses a whole unit.dat held in memory.
    [[nodiscard]] UnitDatResult parseUnitDat(std::span<const std::byte> fileBytes);

    // Reads `path` from disk and parses it.
    [[nodiscard]] UnitDatResult readUnitDat(const std::filesystem::path& path);

}
