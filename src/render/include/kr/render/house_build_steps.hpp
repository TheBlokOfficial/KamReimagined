#pragma once

#include <cstdint>

namespace kr::render {

    // Fraction of a house body sprite revealed, in 0..kBuildStepOne.
    inline constexpr std::uint32_t kBuildStepOne = 65535;

    struct HouseBuildSteps {
        std::uint32_t wood = 0;
        std::uint32_t stone = 0;
    };

    // Reveal steps of the wood and stone body sprites of a house under construction. `progress` grows by 50
    // per ware and 5 per hammer hit; the wood phase ends, and the stone phase starts, at woodCost * 50.
    // Progress 0 draws nothing. A cost of 0 makes its phase empty (wood full, or stone full), and progress
    // past the total saturates.
    [[nodiscard]] constexpr HouseBuildSteps houseBuildSteps(std::uint32_t progress, std::uint32_t woodCost,
                                                            std::uint32_t stoneCost) {
        const std::uint64_t woodUnits = std::uint64_t{woodCost} * 50;
        const std::uint64_t stoneUnits = std::uint64_t{stoneCost} * 50;
        const auto fraction = [](std::uint64_t done, std::uint64_t total) {
            if (total == 0 || done >= total) {
                return kBuildStepOne;
            }
            return static_cast<std::uint32_t>(done * kBuildStepOne / total);
        };
        if (progress == 0) {
            return {};
        }
        if (progress < woodUnits) {
            return {fraction(progress, woodUnits), 0};
        }
        return {kBuildStepOne, fraction(progress - woodUnits, stoneUnits)};
    }

}
