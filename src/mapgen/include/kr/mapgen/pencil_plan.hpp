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

    struct Line {
        LineKind kind = LineKind::River;
        std::vector<Point> points{};        // inside the map; a river flows from the first to the last
        std::vector<std::int32_t> widths{}; // per point, tiles
        std::array<LineEnd, 2> ends{LineEnd::Edge, LineEnd::Edge};
        std::int32_t joins = -1; // the line an end of kind Line rests on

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
        std::array<std::uint32_t, kStages> draws{};
        std::vector<std::string> failures{}; // empty: the plan passed
        std::vector<std::string> notes{};

        friend bool operator==(const Plan&, const Plan&) = default;
    };

    // Composes the plan of one map. Never throws for bad settings: they, and a stage that finds no place for
    // a thing it needs, are reported in `failures`, and the plan holds what was made up to there.
    [[nodiscard]] Plan composePlan(const Settings& settings, const Numbers& numbers = {});

}
