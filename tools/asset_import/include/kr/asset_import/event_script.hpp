#pragma once

#include <kr/asset_import/campaign_script.hpp>
#include <kr/data/mission_events.hpp>

#include <optional>
#include <string>

namespace kr::asset_import {

    // Reads the time-triggered messages of a campaign mission's OnTick (ADR-0031 slice E1): every
    // `if States.GameTime = N then` block that calls Actions.ShowMsg becomes one event {time >= N, messages}.
    // The other statements of such a block are recognised by the script reader and left for later slices.
    struct EventImportResult {
        std::optional<data::MissionEvents> events;
        std::string error; // empty on success: the source line and the reason

        [[nodiscard]] bool ok() const noexcept { return events.has_value(); }
    };

    [[nodiscard]] EventImportResult importMissionEvents(const CampaignScript& script);

}
