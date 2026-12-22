#pragma once

#include <cstdint>

namespace kr::game {

    // Where a match was started from. Lobby is a match hosted from the room (a guest's match is Menu);
    // CommandLine is --map or --scenario.
    enum class MatchOrigin : std::uint8_t { Menu, Lobby, Editor, CommandLine };

    // Where the player lands when a match ends.
    enum class Destination : std::uint8_t { SinglePlayer, MainMenu, CampaignMap, Lobby, Editor };

    // Editor and Lobby matches go back where they came from; a campaign mission goes to the campaign map
    // when `toCampaign` and to the main menu otherwise; every other match goes to the single player page.
    [[nodiscard]] constexpr Destination destinationOf(MatchOrigin origin, bool campaign,
                                                      bool toCampaign) noexcept {
        if (origin == MatchOrigin::Editor) {
            return Destination::Editor;
        }
        if (origin == MatchOrigin::Lobby) {
            return Destination::Lobby;
        }
        if (campaign) {
            return toCampaign ? Destination::CampaignMap : Destination::MainMenu;
        }
        return Destination::SinglePlayer;
    }

}
