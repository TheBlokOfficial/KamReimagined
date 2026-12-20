#pragma once

#include "join_flow.hpp"

#include <kr/data/localized_texts.hpp>

#include <string>

namespace kr::game {

    enum class GuestMatchError : std::uint8_t;

    inline constexpr std::uint32_t kHostQuitText = 610;

    // The player's text for a join that failed or a lobby the host closed, in Remake's wording: wrong
    // protocol or build (both versions or labels), data files, room full, name taken, game in progress,
    // timed out, kicked, banned, server stopped. `ownLabel` is this build's label, named beside the host's
    // when the builds differ.
    [[nodiscard]] std::string joinFailureText(const JoinError& error, const data::LocalizedTexts& texts,
                                              const std::string& ownLabel);

    // The failed-reconnection text followed by the localized reason.
    [[nodiscard]] std::string rejoinFailureText(const data::LocalizedTexts& texts,
                                                net::RejoinRefusedReason reason);

    // The menu error for a closed host link or a match that can no longer be rejoined.
    [[nodiscard]] std::string guestMatchErrorText(const data::LocalizedTexts& texts, GuestMatchError error,
                                                  std::string_view hostName);

}
