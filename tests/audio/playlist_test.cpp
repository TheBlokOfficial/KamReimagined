// The music order (ADR-0028 slice A9; Remake KM_Music.pas: next and previous wrap, shuffle keeps slot 0 and
// the playing track).

#include <kr/audio/playlist.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <vector>

using kr::audio::Playlist;

TEST_CASE("the playlist starts at the menu track and wraps both ways", "[audio]") {
    Playlist list(3);
    REQUIRE_FALSE(list.active());
    list.start();
    REQUIRE(list.track() == 0);
    list.previous();
    REQUIRE(list.track() == 2);
    list.next();
    list.next();
    REQUIRE(list.track() == 1);
    list.stop();
    REQUIRE_FALSE(list.active());
}

TEST_CASE("an empty playlist never becomes active", "[audio]") {
    Playlist list(0);
    list.start();
    list.next();
    REQUIRE_FALSE(list.active());
}

TEST_CASE("shuffle keeps slot 0 and the playing track, and unshuffle restores name order", "[audio]") {
    Playlist list(24);
    list.start();
    for (int i = 0; i < 7; ++i) {
        list.next();
    }
    REQUIRE(list.track() == 7);
    list.shuffle(12345);
    REQUIRE(list.track() == 7);
    // One full lap visits every track once.
    std::vector<std::size_t> seen{list.track()};
    for (int i = 1; i < 24; ++i) {
        list.next();
        seen.push_back(list.track());
    }
    std::sort(seen.begin(), seen.end());
    for (std::size_t i = 0; i < seen.size(); ++i) {
        REQUIRE(seen[i] == i);
    }
    // Slot 0 is still the menu track.
    list.start();
    REQUIRE(list.track() == 0);
    list.next();
    const std::size_t playing = list.track();
    list.unshuffle();
    REQUIRE(list.track() == playing); // the current track survives
    list.next();
    REQUIRE(list.track() == (playing + 1) % 24);
}
