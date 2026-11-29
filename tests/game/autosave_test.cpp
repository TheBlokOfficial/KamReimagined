#include <kr/game/autosave.hpp>

#include <catch2/catch_test_macros.hpp>

#include <vector>

using kr::game::AutosaveStep;

TEST_CASE("Autosave files are named by place, newest first", "[game][autosave]") {
    CHECK(kr::game::autosaveName(1) == "autosave01");
    CHECK(kr::game::autosaveName(5) == "autosave05");
}

TEST_CASE("The rotation of three autosaves drops the oldest and makes the fresh one newest",
          "[game][autosave]") {
    const std::vector<AutosaveStep> expected{{"autosave03", ""},
                                             {"autosave02", "autosave03"},
                                             {"autosave01", "autosave02"},
                                             {"autosave", "autosave01"}};
    CHECK(kr::game::autosaveRotation(3) == expected);
}

TEST_CASE("The default rotation keeps five autosaves", "[game][autosave]") {
    const std::vector<AutosaveStep> expected{{"autosave05", ""},           {"autosave04", "autosave05"},
                                             {"autosave03", "autosave04"}, {"autosave02", "autosave03"},
                                             {"autosave01", "autosave02"}, {"autosave", "autosave01"}};
    CHECK(kr::game::autosaveRotation(kr::game::kAutosaveCount) == expected);
}

TEST_CASE("The rotation of one autosave replaces the previous one", "[game][autosave]") {
    const std::vector<AutosaveStep> expected{{"autosave01", ""}, {"autosave", "autosave01"}};
    CHECK(kr::game::autosaveRotation(1) == expected);
}
