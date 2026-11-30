#pragma once

#include <kr/data/house_types.hpp>

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace kr::data {

    // The per-mission unlock file the asset import generates from a campaign mission's script
    // (ADR-0026, docs/design/house-unlock.md "Map data"): for each hand the lock mode of every house type
    // at the start and the rules "completing house `when` sets the lock of `type`". House types are KaM
    // script ids (0..kHouseScriptIdCount - 1, without the unused one), as in the mission .dat, so the file
    // is independent of our type numbering. Layout, one object per file:
    //   {"version": 1, "hands": [{"hand": 0, "blocked": [ids], "default": [ids], "granted": [ids],
    //                             "rules": [{"when": id, "type": id, "mode": "granted" | "default"}]}]}
    // Every id except kHouseScriptIdUnused is in exactly one of the three lists.

    inline constexpr int kMissionUnlocksVersion = 1;

    enum class UnlockMode : std::uint8_t { Default, Blocked, Granted };

    struct UnlockRule {
        std::uint8_t when = 0;                 // the house whose completion fires the rule
        std::uint8_t type = 0;                 // the house type whose lock it sets
        UnlockMode mode = UnlockMode::Default; // Default or Granted

        friend bool operator==(const UnlockRule&, const UnlockRule&) = default;
    };

    struct HandUnlocks {
        std::uint8_t hand = 0;
        std::array<UnlockMode, kHouseScriptIdCount> start{}; // by script id; the unused id stays Default
        std::vector<UnlockRule> rules;                       // in script order

        friend bool operator==(const HandUnlocks&, const HandUnlocks&) = default;
    };

    struct MissionUnlocks {
        std::vector<HandUnlocks> hands; // ascending by hand, each at most once

        friend bool operator==(const MissionUnlocks&, const MissionUnlocks&) = default;
    };

    struct MissionUnlocksResult {
        std::optional<MissionUnlocks> unlocks;
        std::string error; // empty on success: the file position and the reason

        [[nodiscard]] bool ok() const noexcept { return unlocks.has_value(); }
    };

    // Strict: an unknown key, a repeated or missing id, an id out of range or a rule that names a house not
    // in 0..kHouseScriptIdCount - 1 is an error.
    [[nodiscard]] MissionUnlocksResult parseMissionUnlocks(std::string_view text);
    [[nodiscard]] MissionUnlocksResult readMissionUnlocks(const std::filesystem::path& path);

    // The file's text; the inverse of parseMissionUnlocks.
    [[nodiscard]] std::string writeMissionUnlocks(const MissionUnlocks& unlocks);

}
