// The hand's name in the owner hint (docs/research/kam-remake/combat-ui-hp-owner.md 3): the local hand is
// "You" (text 272), any other "Classic AI N" (text 1217) with N = hand + 1.

#include <kr/data/libx_file.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/game/hand_name.hpp>

#include <catch2/catch_test_macros.hpp>

#include <vector>

TEST_CASE("handOwnerName: the local hand is You, any other Classic AI with hand + 1", "[game][hand]") {
    const kr::data::LocalizedTexts texts(
        std::vector<kr::data::TextLibrary>{kr::data::parseLibx("272:You\n1217:Classic AI %d\n")});
    CHECK(kr::game::handOwnerName(0, 0, texts) == "You");
    CHECK(kr::game::handOwnerName(2, 0, texts) == "Classic AI 3");
    CHECK(kr::game::handOwnerName(0, 1, texts) == "Classic AI 1");
}
