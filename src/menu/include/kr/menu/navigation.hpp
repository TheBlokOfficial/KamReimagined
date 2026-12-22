#pragma once

#include <cstdint>
#include <optional>

namespace kr::menu {

    // The pages of the main menu. Count is the number of pages, never a page.
    enum class Page : std::uint8_t {
        Main,
        SinglePlayer,
        SingleMap,
        Options,
        Loading,
        Error,
        Load,
        Campaigns,
        CampaignMap,
        ServerList,
        Lobby,
        MapEditor,
        Count
    };

    // The page Back (and Esc) returns to from `page`; none for the pages that cannot be left backwards (Main,
    // Loading). Following the targets from any page reaches Main. Pure.
    [[nodiscard]] std::optional<Page> backTarget(Page page) noexcept;

    // Whether Esc leaves `page` through backTarget(). False while a modal popup is open (Esc closes the
    // popup), on the lobby (as in Remake only its Back button leaves) and on pages without a target. Pure.
    [[nodiscard]] bool escapeLeaves(Page page, bool modalActive) noexcept;

}
