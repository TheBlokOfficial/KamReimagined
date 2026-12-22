#include "match_saver.hpp"

namespace kr::game {

    void fillNetMatch(content::SaveNetMatch& match, const net::MatchStart& start, std::uint64_t stateHash,
                      const std::function<bool(std::uint8_t hand)>& inMatch) {
        match.mapKey = start.mapKey;
        match.mapHash = start.mapHash;
        match.speedTenths = start.speedTenths;
        match.stateHash = stateHash;
        for (const net::MatchStartSlot& slot : start.slots) {
            if (slot.kind == net::LobbySlotKind::Human) {
                match.hands.push_back({.hand = slot.hand,
                                       .location = slot.location,
                                       .team = slot.team,
                                       .color = slot.color,
                                       .name = slot.name,
                                       .inMatch = inMatch(slot.hand)});
            }
        }
    }

}
