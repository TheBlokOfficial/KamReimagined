#pragma once

#include <kr/mapgen/generate.hpp>

#include <cstdint>
#include <string>
#include <vector>

// The layout of a map composed as a whole: the towns, a main form that has a task between their sides, and
// the areas of rock and water that carry the towns' deposits, decided before any terrain.
namespace kr::mapgen::compose {

    // What the main form does for the players: parts the sides, guards the flanks of an open middle, leads
    // the ways round it, or nothing, when the ground between the sides carries the map.
    enum class Task : std::uint8_t { Part, Flanks, Lead, None };

    // Form: the main form. Range: a mountain that bounds a town's ground and carries mines. Area: a massif
    // or sea over ground at the map's edge that serves nobody.
    enum class Role : std::uint8_t { Form, Range, Area };

    enum class Metal : std::uint8_t { Iron, Gold };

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

        std::int32_t townsApart = 50;     // tiles
        std::int32_t roomRadius = 33;     // tiles round a town that count as its room
        std::int32_t roomTiles = 1300;    // buildable tiles a town needs within that radius
        std::int32_t balancePercent = 15; // a team's means may differ this much from the mean of teams
        std::int32_t allyPercent = 130;   // the nearest ally may be this far, against the nearest enemy
        std::int32_t townPlacements = 12;
        std::int32_t attempts = 20;
    };

    // What the map is about. The values are drawn independently of each other.
    struct Intent {
        Task task = Task::None;
        Material material = Material::Rock; // of the main form
        // The manner of every mountain of the map: how far one runs and half its breadth, in tiles, and
        // the way it runs, 0..31 of half a turn from east by south.
        std::int32_t rangeLength = 0;
        std::int32_t rangeHalf = 0;
        std::int32_t rangeHeading = 0;

        friend bool operator==(const Intent&, const Intent&) = default;
    };

    // A stroke of rock or water: everything within the radius of its spine, which changes evenly from one
    // point to the next. Spine points lie inside the map; the radius may reach past its edge.
    struct Mass {
        Role role = Role::Form;
        Material material = Material::Rock;
        std::vector<Point> spine{};
        std::vector<std::int32_t> radius{}; // one per spine point, in sub-units

        friend bool operator==(const Mass&, const Mass&) = default;
    };

    // A way through a mass: a pass through rock, a crossing of water.
    struct Cut {
        std::int32_t mass = -1; // index into Layout::masses
        Point centre{};
        Point aside{};          // from the centre to either end of the way, in sub-units
        std::int32_t width = 0; // tiles

        friend bool operator==(const Cut&, const Cut&) = default;
    };

    // The southern slope of rock where a player's mines go: ore lies in it and coal before it, and the rock
    // nearest to it is of its metal.
    struct MineFoot {
        std::int32_t player = -1;
        Metal metal = Metal::Gold;
        Point centre{}; // at the edge of the rock

        friend bool operator==(const MineFoot&, const MineFoot&) = default;
    };

    struct Wood {
        Point centre{};
        std::int32_t radius = 0; // sub-units

        friend bool operator==(const Wood&, const Wood&) = default;
    };

    struct Layout {
        Settings settings{};
        Intent intent{};
        std::vector<Point> homes{}; // by player
        std::vector<Mass> masses{};
        std::vector<Cut> cuts{};
        std::vector<MineFoot> feet{};
        std::vector<Wood> woods{};
        std::vector<std::vector<Point>> roads{}; // each from a town to its nearest ally or enemy
        std::vector<std::string> failures{};     // unmet conditions; empty when the layout passes

        friend bool operator==(const Layout&, const Layout&) = default;
    };

    // Deterministic: equal settings and numbers give an equal layout on every machine. Settings out of
    // range give an empty layout with one failure. A layout that fails a condition is returned all the
    // same, with the reasons.
    [[nodiscard]] Layout composeLayout(const Settings& settings, const Numbers& numbers);

    // Ford is water with a way across it; ore is the rock that holds a deposit.
    enum class Cover : std::uint8_t {
        Meadow,
        Earth,
        Wood,
        Water,
        Ford,
        IronRock,
        GoldRock,
        IronOre,
        GoldOre,
        Coal,
        Stone
    };

    // What covers every vertex of a square of `side` vertices, row-major. The map lies in its north west
    // corner; past it everything is meadow.
    struct Covers {
        std::int32_t side = 0;
        std::vector<Cover> values{};

        [[nodiscard]] Cover at(std::int32_t x, std::int32_t y) const {
            return values[static_cast<std::size_t>(y * side + x)];
        }
        friend bool operator==(const Covers&, const Covers&) = default;
    };

    [[nodiscard]] constexpr bool isRock(Cover cover) noexcept {
        return cover >= Cover::IronRock && cover <= Cover::GoldOre;
    }
    // Whether nobody walks there: water without a ford, rock and stone.
    [[nodiscard]] constexpr bool isClosed(Cover cover) noexcept {
        return cover == Cover::Water || isRock(cover) || cover == Cover::Stone;
    }

    // The layout with natural edges, every player's deposits, and a walkable way between any two towns.
    // Empty for a layout without towns. Deterministic, as composeLayout().
    [[nodiscard]] Covers paintCovers(const Layout& layout);

    // The finished terrain of the covers, square as they are, with starts and teams. The layout must have
    // towns, and the covers must be its own.
    [[nodiscard]] content::MapDocument buildMap(const Layout& layout, const Covers& covers,
                                                const GeneratorRules& rules);

}
