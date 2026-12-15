#pragma once

#include "join_flow.hpp"

#include <kr/data/localized_texts.hpp>

#include <string>

namespace kr::game {

    // The player's text for a join that failed or a lobby the host closed, in Remake's wording: wrong
    // protocol or build (both versions or labels), data files, room full, name taken, game in progress,
    // timed out, kicked, banned, server stopped. `ownLabel` is this build's label, named beside the host's
    // when the builds differ.
    [[nodiscard]] std::string joinFailureText(const JoinError& error, const data::LocalizedTexts& texts,
                                              const std::string& ownLabel);

}
