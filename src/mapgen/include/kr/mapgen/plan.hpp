#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

// The plan of a generated map: what each part of it is for, decided before any terrain.
namespace kr::mapgen {

    // Sub-units per vertex spacing of the plan's points.
    inline constexpr std::int32_t kSub = 16;

    // A point of the plan in 1/kSub of a tile; vertex (x, y) is at (x * kSub, y * kSub).
    struct Point {
        std::int32_t x = 0;
        std::int32_t y = 0;

        friend bool operator==(const Point&, const Point&) = default;
    };

    // Per mille values drawn by the seed; they divide one budget of the map's ground.
    struct Character {
        std::int32_t openness = 500;   // width and frequency of openings, closed share of borders
        std::int32_t wetness = 500;    // share of the barriers that is water
        std::int32_t ruggedness = 500; // breadth of barriers and bend of borders
        std::int32_t unevenness = 0;   // difference in home spacing
        std::int32_t middle = 0;       // size of a shared middle; below 400 there is none
    };

    // Element is the ground of the map's main feature: nobody's, with no borders against it.
    enum class RegionKind : std::uint8_t { Home, Field, Middle, Element };

    struct Region {
        RegionKind kind = RegionKind::Home;
        std::int32_t player = -1;   // homes only
        std::int32_t team = -1;     // homes and fields; -1 for the middle
        std::vector<Point> seeds{}; // the vertices the region grew from
        std::int32_t vertices = 0;
    };

    enum class Material : std::uint8_t { Water, Rock };

    // A part of a border that a barrier closes: path points `first`..`last` of the border.
    struct ClosedStretch {
        std::size_t first = 0;
        std::size_t last = 0;
        Material material = Material::Rock;
        std::int32_t radius = 0;    // of the barrier's core at `first`, in sub-units
        std::int32_t endRadius = 0; // the same at `last`; between the two it changes evenly
    };

    // The straight way across a river, along columns or rows of vertices: a stone bridge, or a strip of
    // bare land (a ford through a narrow stream, or where no bridge fits). "Lines" lie side by side across
    // its width, "ends" along its length; all are vertex coordinates, inclusive. A bridge's parapets are
    // walkable and count into its width; its faces stand one tile outside `firstLine` and `lastLine`, except
    // that one running east-west has none on its far side, where the water comes up to the deck.
    struct Crossing {
        bool bridge = false;        // stone bridge; false: bare land
        bool northSouth = false;    // the strip runs north-south: lines are columns, ends are rows
        std::int32_t firstLine = 0; // last - first walkable tiles lie between the lines
        std::int32_t lastLine = 0;  //
        std::int32_t from = 0;      // dry vertex at the north or west end, beyond the water on every line
        std::int32_t to = 0;        // the same at the south or east end
        std::int32_t water = 0;     // longest run of water vertices a line crossed; 0: no strip
        std::int32_t skew = 0;      // most vertices one bank's edge differs between two lines
    };

    // A stretch of a border left open for passage.
    struct Opening {
        Point centre;
        std::size_t index = 0;  // the path point at the centre
        std::int32_t width = 0; // walkable tiles
        std::int32_t gap = 0;   // half the length of the path the passage takes, in sub-units
        bool river = false;     // a crossing of a river, which the water runs up to from both sides
        Crossing crossing{};    // of a river; all zero elsewhere
    };

    enum class Relation : std::uint8_t { Enemy, Ally, Neutral };

    // The ordered path shared by two regions. A path ends at the map edge or where borders meet.
    struct Border {
        std::int32_t regionA = 0;
        std::int32_t regionB = 0;
        Relation relation = Relation::Enemy;
        std::vector<Point> path{};
        std::vector<ClosedStretch> closed{};
        std::vector<Opening> openings{};
    };

    // A polyline from a region's centre to one of its openings, on which nothing blocking is written
    // within `width` tiles.
    struct Way {
        std::int32_t region = 0;
        std::vector<Point> points{};
        std::int32_t width = 0;
    };

    // Where a river rises: on the map edge or at a mountain. None for a ridge.
    enum class Source : std::uint8_t { None, Edge, Rock };
    // Where a river goes: off the map edge or into another river. None for a ridge.
    enum class Mouth : std::uint8_t { None, Edge, River };

    // A long river or ridge along whole borders, each continuing where the one before ends.
    struct Chain {
        std::vector<std::int32_t> borders{};  // indices into Plan::borders, from source to mouth
        std::vector<std::uint8_t> reversed{}; // per border: 1 when its path runs against the chain
        Material material = Material::Rock;
        Source source = Source::None;
        Mouth mouth = Mouth::None;
        bool dominant = false;   // the map's main feature, wider than the rest
        std::int32_t radius = 0; // mean radius of its core, in sub-units
    };

    // A scene of the composition: the ground about its centre has one character, which passes into its
    // neighbours' without a line.
    struct Place {
        Point centre;             // may lie off the map, where the place only lends its values to the rim
        std::int32_t stone = 0;   // 0..255: how much rock rises
        std::int32_t rough = 0;   // 0..255: hills and scarps
        std::int32_t player = -1; // whose town stands on it; -1 for none
    };

    // Two places whose areas touch, as indices into Sketch::places.
    struct Link {
        std::int32_t a = 0;
        std::int32_t b = 0;
    };

    // The map's main feature: a stretch of water or rock that towns and regions stay out of.
    struct Element {
        Material material = Material::Rock;
        std::vector<Point> spine{}; // the line it grew from
        // Per vertex, the sketch's width + 1 per row: 1 inside. Empty when the map has no main feature.
        std::vector<std::uint8_t> area{};
    };

    // What composes the map as a whole, drawn before any terrain.
    struct Sketch {
        std::int32_t width = 0;   // in tiles
        std::int32_t height = 0;  // in tiles
        std::int32_t spacing = 0; // tiles between two places, at least
        std::vector<Place> places{};
        std::vector<Link> links{};
        Element element{};
        // The places' values blended at every vertex, row-major, width + 1 per row.
        std::vector<std::uint8_t> stone{};
        std::vector<std::uint8_t> rough{};
    };

    struct Plan {
        std::int32_t size = 0; // map edge in tiles
        Character character;
        Sketch sketch;
        std::vector<Point> homes; // by player, vertex aligned
        std::vector<Region> regions;
        std::vector<Border> borders;
        std::vector<Way> ways;
        std::vector<std::uint8_t> regionOf; // row-major, (size + 1) per row
        // The main river and ridge and the river's side arms; deterministic for equal settings. Every
        // water barrier of the map belongs to one.
        std::vector<Chain> chains;
    };

    // The points of the chain's middle line from its source to its mouth, about a tile apart, so the order
    // is the direction a river flows. The openings across it are not left out. `chain` must be one of
    // `plan`.
    [[nodiscard]] std::vector<Point> course(const Plan& plan, const Chain& chain);

    // A square field of one byte per vertex, row-major.
    struct VertexMask {
        std::int32_t side = 0; // vertices per row
        std::vector<std::uint8_t> values;

        VertexMask() = default;
        explicit VertexMask(std::int32_t vertices)
            : side(vertices),
              values(static_cast<std::size_t>(vertices) * static_cast<std::size_t>(vertices), 0) {}

        [[nodiscard]] bool contains(std::int32_t x, std::int32_t y) const noexcept {
            return x >= 0 && y >= 0 && x < side && y < side;
        }
        // Precondition: contains(x, y).
        [[nodiscard]] std::uint8_t& at(std::int32_t x, std::int32_t y) noexcept {
            return values[static_cast<std::size_t>(y) * static_cast<std::size_t>(side) +
                          static_cast<std::size_t>(x)];
        }
        [[nodiscard]] std::uint8_t at(std::int32_t x, std::int32_t y) const noexcept {
            return values[static_cast<std::size_t>(y) * static_cast<std::size_t>(side) +
                          static_cast<std::size_t>(x)];
        }
    };

    // Writes `value` to every vertex within `radius` sub-units of the segment from `a` to `b`. With a
    // radius of kSub * 3 / 2 or more along a connected path the marked vertices leave no way across, along
    // the diagonals too, when they are water. Rock closes two tiles less, so it needs 2 * kSub or more.
    void stampSegment(VertexMask& mask, Point a, Point b, std::int32_t radius, std::uint8_t value);

    // stampSegment along every segment of `path`; a single point is a disc.
    void stampPath(VertexMask& mask, std::span<const Point> path, std::int32_t radius, std::uint8_t value);

}
