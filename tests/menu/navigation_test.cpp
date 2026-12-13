#include <kr/menu/navigation.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>

using kr::menu::Page;

TEST_CASE("every page but Main and Loading has a back target that leads to Main", "[menu]") {
    for (std::size_t i = 0; i < static_cast<std::size_t>(Page::Count); ++i) {
        const auto page = static_cast<Page>(i);
        if (page == Page::Main || page == Page::Loading) {
            CHECK_FALSE(kr::menu::backTarget(page).has_value());
            continue;
        }
        Page at = page;
        std::size_t steps = 0;
        while (at != Page::Main) {
            const auto target = kr::menu::backTarget(at);
            REQUIRE(target.has_value());
            at = *target;
            REQUIRE(++steps < static_cast<std::size_t>(Page::Count));
        }
    }
}

TEST_CASE("Esc never leaves the lobby and never leaves under a modal popup", "[menu]") {
    CHECK_FALSE(kr::menu::escapeLeaves(Page::Lobby, false));
    CHECK(kr::menu::escapeLeaves(Page::ServerList, false));
    CHECK_FALSE(kr::menu::escapeLeaves(Page::Main, false));
    for (std::size_t i = 0; i < static_cast<std::size_t>(Page::Count); ++i) {
        CHECK_FALSE(kr::menu::escapeLeaves(static_cast<Page>(i), true));
    }
}
