#pragma once

#include <kr/game/panel_ui.hpp>

#include <cstdint>
#include <optional>

namespace kr::game {

    // What a match knows when the player asks to close the window.
    struct MatchCloseState {
        bool hasUi = false;                      // without the UI files there is no question to show
        std::optional<ResultsKind> results = {}; // the results screen that is up
        bool desynced = false;                   // the match is frozen for good
        bool dropped = false;                    // the host refused to take the player back
        bool editorMatch = false;                // a test match, with the map editor waiting under it
    };

    // Close: nothing to lose. Ask: the match would be lost, so the player is asked first. LeaveToEditor:
    // the match has nothing to lose but the editor under it may, so the match ends and the editor answers
    // the request.
    enum class MatchClose : std::uint8_t { Close, Ask, LeaveToEditor };

    [[nodiscard]] constexpr MatchClose matchClose(const MatchCloseState& state) noexcept {
        if (!state.hasUi) {
            return MatchClose::Close;
        }
        // The results page opened to look at the statistics leads back into the match.
        const bool over =
            (state.results && *state.results != ResultsKind::Playing) || state.desynced || state.dropped;
        if (!over) {
            return MatchClose::Ask;
        }
        return state.editorMatch ? MatchClose::LeaveToEditor : MatchClose::Close;
    }

}
