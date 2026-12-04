#pragma once

#include <kr/asset_import/campaign_script.hpp>
#include <kr/data/mission_script.hpp>
#include <kr/data/mission_unlocks.hpp>

#include <optional>
#include <string>
#include <string_view>

namespace kr::asset_import {

    // Reads the house locks of a campaign mission out of its Pascal script (docs/research/kam-remake/
    // campaign-house-locks.md section 1) without running it. Only the shared frame is understood: a
    // LockBuildings(iPlayer) that blocks ids 0..29 but 26 and grants the Store, a TraditionalUnlock(iPlayer,
    // iHouseID) that is one `case States.HouseType(iHouseID) of` of HouseUnlock / HouseAllow(.., true) calls,
    // LockBuildings(0) in OnMissionStart, a TraditionalUnlock(0, ..) for every house hand 0 owns at the start
    // and one from OnHouseBuilt guarded by `iOwner = 0`. Anything else, above all a further House call, is
    // an error, so no lock is lost silently.
    //
    // `mission` is the .dat of the same mission; its houses of hand 0 (SET_HOUSE, SET_STOCK) fire their rules
    // at the start, as the script's start loop does, and the result is the start state after that. The rules
    // stay in the file too, for houses completed later.
    struct UnlockImportResult {
        std::optional<data::MissionUnlocks> unlocks;
        std::string error; // empty on success

        [[nodiscard]] bool ok() const noexcept { return unlocks.has_value(); }
    };

    [[nodiscard]] UnlockImportResult importMissionUnlocks(const CampaignScript& script,
                                                          const data::MissionScript& mission);

}
