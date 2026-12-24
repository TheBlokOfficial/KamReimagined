#include "close_request.hpp"

#include <catch2/catch_test_macros.hpp>

using kr::game::matchClose;
using kr::game::MatchClose;
using kr::game::MatchCloseState;
using kr::game::ResultsKind;

TEST_CASE("closing the window asks only while the match can still be lost") {
    MatchCloseState state{.hasUi = true};
    CHECK(matchClose(state) == MatchClose::Ask);
    state.results = ResultsKind::Playing;
    CHECK(matchClose(state) == MatchClose::Ask);
    state.results = ResultsKind::Won;
    CHECK(matchClose(state) == MatchClose::Close);
    state.editorMatch = true;
    CHECK(matchClose(state) == MatchClose::LeaveToEditor);

    CHECK(matchClose({.hasUi = true, .desynced = true}) == MatchClose::Close);
    CHECK(matchClose({.hasUi = true, .dropped = true}) == MatchClose::Close);
    CHECK(matchClose({.hasUi = false}) == MatchClose::Close);
}
