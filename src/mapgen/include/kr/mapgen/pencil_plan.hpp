#pragma once

#include <kr/mapgen/point.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// A map as named things with tasks and relations, made before any terrain. Integers only: equal settings
// and numbers give the same plan on every machine. Lengths are in tiles, points in 1/kSub of a tile,
// things are referred to by their index in the plan's vectors.
namespace kr::mapgen::pencil {

    // Edge of a cell of the plan's grid, in tiles.
    inline constexpr std::int32_t kCellTiles = 2;
    // Radius of the lake a river begins or ends in, in tiles.
    inline constexpr std::int32_t kLakeRadius = 8;
    // Map tiles every player needs; a map with fewer is refused.
    inline constexpr std::int32_t kTilesPerPlayer = 3500;

    struct Settings {
        std::uint64_t seed = 0;
        std::int32_t width = 128; // 96..256
        std::int32_t height = 128;
        std::int32_t players = 2; // 2..12
        std::int32_t teams = 0;   // below 2 or from `players` up: everyone for themselves

        friend bool operator==(const Settings&, const Settings&) = default;
    };

    // Sizes the plan reserves ground for.
    struct Numbers {
        std::int32_t coalTiles = 370; // per player
        std::int32_t stoneTiles = 86;
    };

    enum class Lead : std::uint8_t { River, Range, Both };
    enum class Manner : std::uint8_t { Tight, Broad };
    enum class LineKind : std::uint8_t { River, Range };

    // The map's one idea.
    struct Intent {
        Lead lead = Lead::River;
        Manner manner = Manner::Tight;
        LineKind firstKind = LineKind::River; // of the first long line
        std::int32_t gapWidth = 0;
        std::int32_t calm = 0;       // 0..1000
        std::int32_t rangeWidth = 0; // thickness of the map's ranges
        std::int32_t lineCount = 0;  // long lines wanted, 1..3
        // The manner of the settlements' own mountains: how far they run on beyond the mines' feet (tiles),
        // how their ends turn (64ths of a turn, negative north, positive south), how many of 1000 have a
        // spur to the north, and whether iron and gold stand on a mountain each.
        std::int32_t mountainReach = 0;
        std::int32_t mountainBend = 0;
        std::int32_t mountainArm = 0;
        bool mountainSplit = false;

        bool marsh = false; // one river may spread into a marsh that troops wade

        friend bool operator==(const Intent&, const Intent&) = default;
    };

    enum class NodeKind : std::uint8_t { Settlement, Place };

    // Settlements come first, by player: node i is player i's.
    struct Node {
        NodeKind kind = NodeKind::Settlement;
        Point centre;
        std::int32_t player = -1; // settlements only
        std::int32_t team = -1;   // settlements only

        friend bool operator==(const Node&, const Node&) = default;
    };

    // What a line's end rests on: the map's edge or another line; or, inside the map, open ground a range
    // runs out into, and the lake or marsh a river begins or ends in. A line with both ends on the edge
    // cuts the whole map; any other can be walked round.
    enum class LineEnd : std::uint8_t { Edge, Line, Open, Lake, Marsh };

    // What a line is there for: it parts enemies, shields a settlement's side, feeds a lake in the middle or
    // carries mines.
    enum class LineTask : std::uint8_t { Part, Shield, Feed, Carry };

    struct Line {
        LineKind kind = LineKind::River;
        std::vector<Point> points{};        // inside the map; a river flows from the first to the last
        std::vector<std::int32_t> widths{}; // per point, tiles
        std::array<LineEnd, 2> ends{LineEnd::Edge, LineEnd::Edge};
        std::int32_t joins = -1; // the line an end of kind Line rests on

        LineTask task = LineTask::Part;
        // Task Part: bit p is set for each player p on the other side of the line from player 0.
        std::uint32_t parted = 0;
        std::int32_t shields = -1; // task Shield: the settlement node

        friend bool operator==(const Line&, const Line&) = default;
    };

    // Ground two regions share. `line` is the line between them, or -1 where they touch over open ground.
    struct Border {
        std::int32_t a = 0; // node indices, a < b
        std::int32_t b = 0;
        std::int32_t line = -1;
        std::vector<std::int32_t> cells{}; // open cells of the edge, or the line's cells where its sides meet

        friend bool operator==(const Border&, const Border&) = default;
    };

    enum class MassKind : std::uint8_t { Mountain, Lake, Wood, Outcrop };

    struct Mass {
        MassKind kind = MassKind::Mountain;
        std::vector<std::int32_t> cells{};
        std::int32_t settlement = -1; // node it stands there for; one of them where two share it

        friend bool operator==(const Mass&, const Mass&) = default;
    };

    enum class DepositKind : std::uint8_t { Iron, Gold, Coal, Stone };

    // A player's starting deposit. Iron and gold lie at the south foot of `line` or `mass`, from `at` to
    // `end`; coal and stone lie on `cells`, reserved ground about `at`.
    struct Deposit {
        DepositKind kind = DepositKind::Iron;
        std::int32_t player = 0;
        Point at{};
        Point end{};
        std::int32_t line = -1;
        std::int32_t mass = -1;
        std::vector<std::int32_t> cells{};

        friend bool operator==(const Deposit&, const Deposit&) = default;
    };

    enum class QuarterKind : std::uint8_t { Industrial, Stone, Wood, Fields };

    // A part of a start on its own ground: industry (the mines' feet and coal), stone, the wood (its cells
    // are the trees) or open ground for fields.
    struct Quarter {
        QuarterKind kind = QuarterKind::Industrial;
        std::int32_t settlement = 0; // node
        Point centre{};
        std::vector<std::int32_t> cells{};

        friend bool operator==(const Quarter&, const Quarter&) = default;
    };

    // The room a settlement's town has: ground reached from the storehouse within a walk of 38 round rock,
    // water and deposits, through passages at least 4 wide, and nearer to it than to another storehouse.
    struct Town {
        std::int32_t tiles = 0;      // the woods not counted
        std::int32_t fieldTiles = 0; // of `tiles`, in the fields quarter
        std::vector<std::int32_t> cells{};

        friend bool operator==(const Town&, const Town&) = default;
    };

    // What closes a cell of the grid.
    enum class Closed : std::uint8_t { None, Line, Mass };

    struct Cell {
        Closed closed = Closed::None;
        std::int32_t owner = -1;  // index of the line or mass that closes it
        std::int32_t region = -1; // node whose region an open cell belongs to; -1: none reaches it

        friend bool operator==(const Cell&, const Cell&) = default;
    };

    // How a line is got through. A bridge, a ford and a marsh cross a river, a pass and a break a range. A
    // marsh is a stretch where the river spreads into shallow arms, too wide for one troop to hold.
    enum class CrossingKind : std::uint8_t { Bridge, Ford, Marsh, Pass, Break };

    // What a way is to an army: the front to an enemy, the flank round it, the link to an ally, or a way
    // at a settlement's back. A smaller value matters more.
    enum class Role : std::uint8_t { Front, Flank, Link, Rear };

    struct Crossing {
        std::int32_t line = 0;
        CrossingKind kind = CrossingKind::Ford;
        Role role = Role::Rear;            // of the most important way through it
        Point at{};                        // on the line's course
        Point axis{};                      // the direction of walking through it, kSub long
        std::int32_t width = 0;            // tiles along the line that are walked
        std::vector<std::int32_t> cells{}; // the line's cells that are open here; closing them shuts it

        friend bool operator==(const Crossing&, const Crossing&) = default;
    };

    enum class WayKind : std::uint8_t { Road, Path, Open };

    // One leg of the network, from a node to a neighbouring one or from the map's edge.
    struct Way {
        std::int32_t from = -1; // node, or -1: the map's edge
        std::int32_t to = -1;   // node
        WayKind kind = WayKind::Path;
        Role role = Role::Rear; // of the most important route along it
        bool longRoad = false;
        std::vector<Point> points{};           // walks no closed cell; from `from` to `to`
        std::vector<std::int32_t> crossings{}; // in walking order

        friend bool operator==(const Way&, const Way&) = default;
    };

    // What an army walks from one end to the other: a chain of ways.
    struct Route {
        Role role = Role::Front;
        std::int32_t from = -1; // node, or -1: the map's edge
        std::int32_t to = -1;   // node
        std::vector<std::int32_t> ways{};

        friend bool operator==(const Route&, const Route&) = default;
    };

    // What the finished plan is judged by beyond its towns' room: the open width in tiles of each
    // settlement's own borders, and of the narrowest ground further out that parts it from all its
    // enemies (-1: none does), by player.
    struct Measures {
        std::vector<std::int32_t> home{};
        std::vector<std::int32_t> outer{};

        friend bool operator==(const Measures&, const Measures&) = default;
    };

    // Attempts at one map before the best failed one is returned.
    inline constexpr std::int32_t kAttempts = 48;

    // Stages of composing that draw at random, each with a draw index of its own.
    inline constexpr std::size_t kStages = 10;

    struct Plan {
        Settings settings;
        Intent intent;
        std::int32_t spacing = 0; // tiles kept between settlements, at least
        std::vector<Node> nodes{};
        std::vector<Line> lines{}; // the first long line is line 0
        std::vector<Mass> masses{};
        std::vector<Deposit> deposits{};
        std::vector<Quarter> quarters{};
        std::vector<Town> towns{}; // by player
        std::vector<Border> borders{};
        std::int32_t cellsWide = 0;
        std::int32_t cellsHigh = 0;
        std::vector<Cell> cells{}; // row-major, cellsWide per row

        std::vector<Crossing> crossings{};
        std::vector<Way> ways{};
        std::vector<Route> routes{};

        Measures measures{};

        std::int32_t attempt = 0; // the attempt that made this plan, from 0
        std::array<std::uint32_t, kStages> draws{};
        std::vector<std::string> failures{}; // empty: the plan passed
        std::vector<std::string> notes{};

        friend bool operator==(const Plan&, const Plan&) = default;
    };

    // Composes the plan of one map, trying again with other draws while it fails, up to `attempts` times;
    // then the attempt that got furthest is returned. Never throws for bad settings: they, a stage that
    // finds no place for a thing it needs and a measure the plan does not meet are reported in `failures`,
    // each starting "stage N:", and the plan holds what was made up to there.
    [[nodiscard]] Plan composePlan(const Settings& settings, const Numbers& numbers = {},
                                   std::int32_t attempts = kAttempts);

}
