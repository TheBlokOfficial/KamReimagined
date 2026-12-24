#pragma once

#include <kr/mapgen/plan.hpp>

#include <cstdint>
#include <string>
#include <vector>

// The layout of a map composed as a whole: one large body of rock or water, the towns round it and the
// mountains their mines need, decided before any terrain.
namespace kr::mapgen::compose {

    enum class Role : std::uint8_t { Body, TownMountain };

    struct Settings {
        std::uint64_t seed = 0;
        std::int32_t width = 128; // tiles, 96..256, as `height` is
        std::int32_t height = 128;
        std::int32_t players = 2; // 2..12
        std::int32_t teams = 0;   // 0: free for all, else 2..players; players are dealt to teams in order

        [[nodiscard]] std::int32_t teamOf(std::int32_t player) const noexcept {
            return teams == 0 ? player : player * teams / players;
        }
        friend bool operator==(const Settings&, const Settings&) = default;
    };

    struct Numbers {
        std::int32_t weightMax = 140;    // of the body, per mille of the map
        std::int32_t massPermille = 180; // of the map that body and town mountains may take together
        std::int32_t bodyWidth = 5;      // tiles, the narrowest the body gets
        std::int32_t mountainTiles = 300;
        std::int32_t townsApart = 50;     // tiles
        std::int32_t roomRadius = 33;     // tiles round a town that count as its room
        std::int32_t roomTiles = 1300;    // buildable tiles a town needs within that radius
        std::int32_t balancePercent = 15; // a team's means may differ this much from the mean of teams
        std::int32_t allyPercent = 130;   // the nearest ally may be this far, against the nearest enemy
        std::int32_t townPlacements = 12;
    };

    // What the map is about. The values are drawn independently of each other.
    struct Intent {
        Material material = Material::Rock; // of the body
        std::int32_t weight = 0;            // of the body, per mille of the map, 0..Numbers::weightMax
        std::int32_t anchorX = 0;           // a point the body grows from, per mille of the width
        std::int32_t anchorY = 0;
        std::int32_t heading = 0; // the way it grows from there, 0..63 of a turn, 0 east, 16 south

        friend bool operator==(const Intent&, const Intent&) = default;
    };

    // A stroke of rock or water: everything within the radius of its spine, which changes evenly from one
    // point to the next. Spine points lie inside the map; the radius may reach past its edge.
    struct Mass {
        Role role = Role::Body;
        Material material = Material::Rock;
        std::vector<Point> spine{};
        std::vector<std::int32_t> radius{}; // one per spine point, in sub-units
        std::int32_t player = -1;           // town mountains: the first player it serves

        friend bool operator==(const Mass&, const Mass&) = default;
    };

    // The south foot of rock where a player's mines go, north of their town.
    struct MineFoot {
        std::int32_t player = -1;
        std::int32_t mass = -1; // index into Layout::masses
        Point west{};
        Point east{};

        friend bool operator==(const MineFoot&, const MineFoot&) = default;
    };

    struct Layout {
        Settings settings{};
        Intent intent{};
        std::vector<Point> homes{}; // by player
        std::vector<Mass> masses{};
        std::vector<MineFoot> feet{};
        std::vector<std::string> failures{}; // unmet conditions; empty when the layout passes

        friend bool operator==(const Layout&, const Layout&) = default;
    };

    // Deterministic: equal settings and numbers give an equal layout on every machine. Settings out of
    // range give an empty layout with one failure. A layout that fails a condition is returned all the
    // same, with the reasons.
    [[nodiscard]] Layout composeLayout(const Settings& settings, const Numbers& numbers);

}
