#pragma once

#include <kr/data/libx_file.hpp>
#include <kr/menu/server_list_page.hpp>
#include <kr/net/beacon.hpp>
#include <kr/net/lan_client.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace kr::game {

    // A name or map label of a LAN reply as the single-line plain text the details widgets draw: every pipe
    // becomes a space and the opening bracket of a colour or reset tag ("[$" and "[]") becomes "(".
    [[nodiscard]] std::string lanDisplayText(std::string_view text);

    // The details panel's model of a LAN reply. The speed is 1 + step / 10 for both phases; the colour index
    // is resolved through menu::kMpColors and a language flag the local `locales` do not know is dropped.
    [[nodiscard]] menu::GameInfo lanGameInfo(const net::LanDetails& details,
                                             std::span<const data::LocaleInfo> locales);

    // Follows the selected LAN room and keeps its latest details and ping. The room must be re-listed
    // through apply() every time the list is rebuilt so that a beacon repaint keeps the result.
    class LanRoomDetails {
    public:
        // A null socket leaves every result empty.
        explicit LanRoomDetails(std::unique_ptr<net::BeaconSocket> socket);

        // `selected` is the page's selected room (null for none) and `entries` the live beacon rows. A room
        // that is no longer among them, or whose lock, ports or first-heard time changed, drops its result.
        // Returns true when what apply() would write changed since the last call.
        [[nodiscard]] bool update(std::uint64_t nowMs, const menu::ServerRoom* selected,
                                  std::span<const net::BeaconEntry> entries);

        // Writes the result into the matching room: ping and, when the room is open, the details.
        void apply(std::vector<menu::ServerRoom>& rooms, std::span<const data::LocaleInfo> locales) const;

    private:
        net::LanDetailsClient m_client;
        std::optional<net::LanTarget> m_target;
        std::optional<net::LanProbe> m_probe;
    };
}
