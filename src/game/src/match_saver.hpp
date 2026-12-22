#pragma once

#include <kr/content/save_file.hpp>
#include <kr/net/message.hpp>

#include <cstdint>
#include <functional>

namespace kr::game {

    // Fills the network part of a save from the match's `start`: map identity, speed, `stateHash` and one
    // row per human hand, in slot order, appended after the rows `match` already holds. `inMatch` says for
    // a hand whether its player is still playing.
    void fillNetMatch(content::SaveNetMatch& match, const net::MatchStart& start, std::uint64_t stateHash,
                      const std::function<bool(std::uint8_t hand)>& inMatch);

}
