#include "lan_room.hpp"

#include "lobby_session.hpp"

#include <algorithm>
#include <utility>

namespace kr::game {
    namespace {
        // The widgets turn "|" into a line break and "[$" or "[]" into colour changes, so a hostile name
        // could reshape the panel.
        bool opensTag(std::string_view text, std::size_t at) {
            return text[at] == '[' && at + 1 < text.size() && (text[at + 1] == '$' || text[at + 1] == ']');
        }

        menu::RoomPlayer roomPlayer(const net::LanPlayer& wire, std::span<const data::LocaleInfo> locales) {
            menu::RoomPlayer player;
            player.name = lanDisplayText(wire.name);
            player.colorAbgr = menuColor(wire.color);
            if (player.colorAbgr == 0) {
                player.colorAbgr = 0xFFFFFFFFU;
            }
            player.team = wire.team;
            player.host = wire.host;
            const bool known = std::ranges::any_of(locales, [&](const data::LocaleInfo& locale) {
                return wire.flag != 0 && locale.flagSpriteId > 0 &&
                       static_cast<std::uint32_t>(locale.flagSpriteId) == wire.flag;
            });
            player.flagSprite = known ? static_cast<int>(wire.flag) : 0;
            return player;
        }
    }

    std::string lanDisplayText(std::string_view text) {
        std::string out(text);
        for (std::size_t i = 0; i < out.size(); ++i) {
            if (out[i] == '|') {
                out[i] = ' ';
            } else if (opensTag(text, i)) {
                out[i] = '(';
            }
        }
        return out;
    }

    menu::GameInfo lanGameInfo(const net::LanDetails& details, std::span<const data::LocaleInfo> locales) {
        menu::GameInfo info;
        info.mapName = lanDisplayText(details.mapName);
        info.speedPeace = 1.0F + static_cast<float>(details.speedStep) / 10.0F;
        info.speedAfter = info.speedPeace;
        for (const net::LanPlayer& wire : details.players) {
            info.players.push_back(roomPlayer(wire, locales));
        }
        return info;
    }

    LanRoomDetails::LanRoomDetails(std::unique_ptr<net::BeaconSocket> socket) : m_client(std::move(socket)) {
    }

    bool LanRoomDetails::update(std::uint64_t nowMs, const menu::ServerRoom* selected,
                                std::span<const net::BeaconEntry> entries) {
        std::optional<net::LanTarget> target;
        if (selected != nullptr && selected->beaconInstanceId) {
            const auto entry = std::ranges::find_if(entries, [&](const net::BeaconEntry& candidate) {
                return candidate.address == selected->address &&
                       candidate.instanceId == *selected->beaconInstanceId;
            });
            if (entry != entries.end()) {
                target = net::LanTarget{{entry->address, entry->sourcePort},
                                        entry->instanceId,
                                        entry->snapshot.gamePort,
                                        entry->snapshot.locked,
                                        entry->firstHeardMs};
            }
        }
        m_client.update(nowMs, target);
        const bool changed = target != m_target || m_client.result() != m_probe;
        m_target = std::move(target);
        m_probe = m_client.result();
        return changed;
    }

    void LanRoomDetails::apply(std::vector<menu::ServerRoom>& rooms,
                               std::span<const data::LocaleInfo> locales) const {
        if (!m_target || !m_probe) {
            return;
        }
        for (menu::ServerRoom& room : rooms) {
            if (room.address != m_target->endpoint.address || room.beaconInstanceId != m_target->instanceId) {
                continue;
            }
            room.ping = static_cast<int>(m_probe->pingMs);
            if (!m_target->locked) {
                room.info = lanGameInfo(m_probe->details, locales);
                room.detailsKnown = true;
            }
        }
    }
}
