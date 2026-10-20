#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace kr::data {

    // Reader for KaM Remake's house definitions (data/defines/houses.dat),
    // docs/research/kam-remake/sprites-houses.md §1.
    //
    // Little-endian, packed: 30 animal animation loops (2100 bytes), then 29 house records of 1688 bytes in
    // KaM script id order (0 = sawmill ... 28 = vineyard). Record 26 is an unused slot that KaM Remake skips;
    // the marketplace (script id 29) has no record at all. Sprite indices are 0-based into Houses.rxx (sprite
    // number = value + 1) and -1 means "no sprite".
    //
    // The result is a neutral copy of the file: KaM Remake's post-load fixes (sprites-houses.md §5.2) are not
    // applied, and the fields KaM Remake never reads (a1, a5, SizeArea, SizeX/Y, sx2, sy2, Foot1, Foot2) are
    // skipped.

    inline constexpr std::size_t kHouseAnimMaxSteps = 30;
    inline constexpr std::size_t kHouseAnimLoopBytes = 70;
    inline constexpr std::size_t kHouseDatBeastLoops = 30; // [house 2][beast 5][age 3]
    inline constexpr std::size_t kHouseDatRecordCount = 29;
    inline constexpr std::size_t kHouseDatRecordBytes = 1688;
    inline constexpr std::size_t kHouseDatFileBytes =
        kHouseDatBeastLoops * kHouseAnimLoopBytes + kHouseDatRecordCount * kHouseDatRecordBytes; // 51052
    inline constexpr std::uint8_t kHouseDatUnusedRecord = 26;
    inline constexpr std::size_t kHouseActionCount = 19;
    inline constexpr std::size_t kHouseWareSlots = 4;
    inline constexpr std::size_t kHouseWareStackSprites = 5; // one sprite per amount 1..5
    inline constexpr std::size_t kHouseBuildSupplyLevels = 6;

    // Animation of a house, in the order of the record's loops (KaM Remake TKMHouseActionType).
    enum class HouseAction : std::uint8_t {
        Work1,
        Work2,
        Work3,
        Work4,
        Work5,
        Smoke,
        Flagpole,
        Idle,
        Flag1,
        Flag2,
        Flag3,
        Fire1,
        Fire2,
        Fire3,
        Fire4,
        Fire5,
        Fire6,
        Fire7,
        Fire8,
    };

    struct HouseAnimLoop {
        std::array<std::int16_t, kHouseAnimMaxSteps> steps{}; // as stored, including entries past `count`
        std::uint16_t count = 0;                              // 0..kHouseAnimMaxSteps; 0 = no animation
        std::int32_t moveX = 0;                               // pixels relative to the house anchor
        std::int32_t moveY = 0;

        friend bool operator==(const HouseAnimLoop&, const HouseAnimLoop&) = default;
    };

    struct HouseBuildSupplyOffset {
        std::int32_t moveX = 0;
        std::int32_t moveY = 0;

        friend bool operator==(const HouseBuildSupplyOffset&, const HouseBuildSupplyOffset&) = default;
    };

    using HouseWareSprites = std::array<std::array<std::int16_t, kHouseWareStackSprites>, kHouseWareSlots>;

    struct HouseDatRecord {
        std::int16_t stonePic = 0;    // finished house
        std::int16_t woodPic = 0;     // wooden frame shown while building
        std::int16_t woodPal = 0;     // build order of woodPic (the sprite itself is not in Houses.rxx)
        std::int16_t stonePal = 0;    // build order of stonePic
        HouseWareSprites supplyIn{};  // [slot][amount - 1]
        HouseWareSprites supplyOut{}; // [slot][amount - 1]
        std::array<HouseAnimLoop, kHouseActionCount> anims{}; // indexed by HouseAction
        std::uint16_t woodPicSteps = 0;
        std::uint16_t stonePicSteps = 0;
        std::int8_t entranceOffsetX = 0; // entrance tile = position + (entranceOffsetX, 0)
        std::int8_t entranceOffsetY = 0; // unused by KaM Remake
        std::int8_t entranceOffsetXpx = 0;
        std::int8_t entranceOffsetYpx = 0;
        std::array<std::array<std::int8_t, 10>, 10> buildArea{}; // ignored by KaM Remake, which uses PlanYX
        std::uint8_t woodCost = 0;
        std::uint8_t stoneCost = 0;
        // [0] = timber, [1] = stone; [level - 1] for the 6 stack levels.
        std::array<std::array<HouseBuildSupplyOffset, kHouseBuildSupplyLevels>, 2> buildSupply{};
        std::int16_t workerWork = 0;
        std::int16_t workerRest = 0;
        std::array<std::int8_t, kHouseWareSlots> wareInput{};
        std::array<std::int8_t, kHouseWareSlots> wareOutput{};
        std::int8_t resProductionX = 0;
        std::int16_t maxHealth = 0;
        std::int16_t sight = 0;
        std::int8_t workerType = 0; // index into KaM's unit id table

        [[nodiscard]] const HouseAnimLoop& anim(HouseAction action) const noexcept {
            return anims[static_cast<std::size_t>(action)];
        }

        friend bool operator==(const HouseDatRecord&, const HouseDatRecord&) = default;
    };

    struct HouseDatFile {
        std::array<HouseAnimLoop, kHouseDatBeastLoops> beasts{}; // index: houseDatBeastIndex
        std::array<std::optional<HouseDatRecord>, kHouseDatRecordCount> records{}; // by script id; 26 empty
    };

    // house: 0 = swine farm, 1 = stables; beast 0..4; age 0..2.
    [[nodiscard]] constexpr std::size_t houseDatBeastIndex(std::size_t house, std::size_t beast,
                                                           std::size_t age) noexcept {
        return (house * 5 + beast) * 3 + age;
    }

    enum class HouseDatError : std::uint8_t {
        None,
        CannotReadFile,   // file missing or unreadable
        InvalidSize,      // size is not kHouseDatFileBytes
        InvalidAnimCount, // an animation loop's count is above kHouseAnimMaxSteps
    };

    [[nodiscard]] std::string_view toString(HouseDatError error) noexcept;

    // No exceptions for format errors: the result carries either the file or the first error found.
    struct HouseDatResult {
        HouseDatError error = HouseDatError::None;
        std::string message; // empty on success
        HouseDatFile file;   // meaningful only when ok()

        [[nodiscard]] bool ok() const noexcept { return error == HouseDatError::None; }
    };

    // Parses a whole houses.dat held in memory.
    [[nodiscard]] HouseDatResult parseHouseDat(std::span<const std::byte> fileBytes);

    // Reads `path` from disk and parses it.
    [[nodiscard]] HouseDatResult readHouseDat(const std::filesystem::path& path);

}
