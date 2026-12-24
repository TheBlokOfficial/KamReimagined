#pragma once

#include <kr/core/isqrt.hpp>
#include <kr/core/random.hpp>
#include <kr/core/value_noise.hpp>
#include <kr/data/tile_look.hpp>
#include <kr/mapgen/generate.hpp>
#include <kr/sim/rng_domain.hpp>
#include <kr/sim/terrain.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <queue>
#include <string>
#include <utility>
#include <vector>

// What the passes of one run share. All grids are row-major; vertex grids have size + 1 vertices per row,
// tile grids size tiles.
namespace kr::mapgen::detail {

    // The salt of each pass's random draws, so that a change of one pass leaves the others' draws alone.
    enum class Pass : std::uint16_t {
        Character = 1,
        Layout,
        Relief,
        Space,
        Barriers,
        Homes,
        Ground,
        Groves,
        Sketch,
        Scenes,
        Scenery,
    };

    // Lattice cells at least this wide are also warped: cut at a level, their squares would show.
    inline constexpr std::int32_t kWarpedCell = 13;

    // Noise over `width` by `height` vertices whose lattice is turned and shifted by draws of the seed,
    // each channel of a pass at its own angle, so that no rows or columns show in the map.
    [[nodiscard]] inline core::ValueNoise fieldNoise(std::uint64_t seed, std::uint32_t nonce, Pass pass,
                                                     std::int32_t channel, std::int32_t cell,
                                                     std::int32_t width, std::int32_t height) {
        core::RngKey key{.seed = seed,
                         .domain = static_cast<std::uint16_t>(sim::RngDomain::MapGen),
                         .salt = 0x8000,
                         .nonce = nonce};
        const std::int32_t first = core::RandomStream(key).below(core::NoiseLay::kTurns);
        key.salt = static_cast<std::uint16_t>(0x8000 | (static_cast<std::int32_t>(pass) << 8) | channel);
        core::RandomStream shift(key);
        const core::NoiseLay lay{.turn = 1 + (first + static_cast<std::int32_t>(pass) * 3 + channel) %
                                                 core::NoiseLay::kTurns,
                                 .offsetX = shift.below(4096),
                                 .offsetY = shift.below(4096),
                                 .warp = cell >= kWarpedCell ? cell / 3 : 0};
        key.salt = static_cast<std::uint16_t>((static_cast<std::int32_t>(pass) << 8) | channel);
        return {key, cell, width, height, lay};
    }

    struct Context {
        const GeneratorRules& rules;
        const GeneratorNumbers& numbers;
        std::uint64_t seed = 0;
        std::int32_t size = 0;
        std::int32_t players = 0;
        std::int32_t teams = 0; // sides; players in a free for all
        std::int32_t attempt = 0;
        std::int32_t candidate = 0;

        [[nodiscard]] std::int32_t side() const noexcept { return size + 1; }
        [[nodiscard]] std::int32_t teamOf(std::int32_t player) const noexcept {
            return player * teams / players;
        }
        [[nodiscard]] std::uint32_t nonce() const noexcept {
            return static_cast<std::uint32_t>(attempt * 256 + candidate);
        }
        [[nodiscard]] core::RandomStream random(Pass pass, std::int32_t subject) const noexcept {
            return core::RandomStream({.seed = seed,
                                       .domain = static_cast<std::uint16_t>(sim::RngDomain::MapGen),
                                       .salt = static_cast<std::uint16_t>(pass),
                                       .subject = static_cast<std::uint32_t>(subject),
                                       .nonce = nonce()});
        }
        // Noise over the vertex grid; `channel` tells the fields of one pass apart.
        [[nodiscard]] core::ValueNoise noise(Pass pass, std::int32_t channel, std::int32_t cell) const {
            return fieldNoise(seed, nonce(), pass, channel, cell, side(), side());
        }
    };

    [[nodiscard]] inline std::size_t cell(std::int32_t side, std::int32_t x, std::int32_t y) noexcept {
        return static_cast<std::size_t>(y) * static_cast<std::size_t>(side) + static_cast<std::size_t>(x);
    }
    [[nodiscard]] inline std::size_t at(std::int32_t i) noexcept {
        return static_cast<std::size_t>(i);
    }

    [[nodiscard]] inline std::int32_t length(std::int32_t dx, std::int32_t dy) {
        return static_cast<std::int32_t>(
            core::isqrt(static_cast<std::uint64_t>(std::int64_t{dx} * dx + std::int64_t{dy} * dy)));
    }

    // Distance along the path to each of its points, in sub-units.
    [[nodiscard]] inline std::vector<std::int32_t> arcs(const std::vector<Point>& path) {
        std::vector<std::int32_t> result{0};
        for (std::size_t i = 1; i < path.size(); ++i) {
            result.push_back(result.back() + length(path[i].x - path[i - 1].x, path[i].y - path[i - 1].y));
        }
        return result;
    }

    // Cheapest costs over a square grid with 8 neighbours. `cost` holds a value of 0 or more at every seed
    // and kUnreached elsewhere. `step(from, to, dx, dy)` gives the cost of one step, negative where it may
    // not be taken; `taken(from, to)` is told of every improvement.
    inline constexpr std::int32_t kUnreached = -1;

    template <typename Step, typename Taken>
    void flood(std::int32_t side, std::vector<std::int32_t>& cost, const Step& step, const Taken& taken) {
        using Entry = std::pair<std::int32_t, std::int32_t>;
        std::priority_queue<Entry, std::vector<Entry>, std::greater<>> open;
        for (std::size_t i = 0; i < cost.size(); ++i) {
            if (cost[i] != kUnreached) {
                open.emplace(cost[i], static_cast<std::int32_t>(i));
            }
        }
        while (!open.empty()) {
            const auto [reached, from] = open.top();
            open.pop();
            if (reached != cost[at(from)]) {
                continue;
            }
            const std::int32_t x = from % side;
            const std::int32_t y = from / side;
            for (std::int32_t dy = -1; dy <= 1; ++dy) {
                for (std::int32_t dx = -1; dx <= 1; ++dx) {
                    const std::int32_t nx = x + dx;
                    const std::int32_t ny = y + dy;
                    if ((dx == 0 && dy == 0) || nx < 0 || ny < 0 || nx >= side || ny >= side) {
                        continue;
                    }
                    const std::int32_t to = ny * side + nx;
                    const std::int32_t add = step(from, to, dx, dy);
                    if (add < 0) {
                        continue;
                    }
                    if (cost[at(to)] == kUnreached || reached + add < cost[at(to)]) {
                        cost[at(to)] = reached + add;
                        open.emplace(reached + add, to);
                        taken(from, to);
                    }
                }
            }
        }
    }

    // Whether the vertex kind, a sim::TerrainKind, is a mountain's: plain rock, barren ore or ore.
    [[nodiscard]] inline bool isMount(std::uint8_t kind) noexcept {
        switch (static_cast<sim::TerrainKind>(kind)) {
        case sim::TerrainKind::Stone:
        case sim::TerrainKind::IronMount:
        case sim::TerrainKind::GoldMount:
        case sim::TerrainKind::Iron:
        case sim::TerrainKind::Gold:
            return true;
        default:
            return false;
        }
    }

    inline constexpr std::uint8_t kNoBarrier = 0;
    inline constexpr std::uint8_t kWater = 1;
    inline constexpr std::uint8_t kRock = 2;

    inline constexpr std::int32_t kShoreStep = 6; // the shore steps down to the water by about this much

    // What Masks::stamped holds where something is laid: coal, which is walked over, a mountain or
    // outcrop, or a mine's free front, which is walked over too and is the one stamp coal may cover.
    inline constexpr std::uint8_t kWalked = 1;
    inline constexpr std::uint8_t kBlocking = 2;
    inline constexpr std::uint8_t kFront = 3;

    // Tiles from a start location within which a deposit counts as that player's.
    inline constexpr std::int32_t kNearby = 45;

    // Vertex masks the later passes read.
    struct Masks {
        VertexMask barrier;  // kNoBarrier, kWater or kRock
        VertexMask keepOpen; // openings, home cores, mine fronts and ways: nothing blocking
        VertexMask stamped;  // deposits and mine feet with their room: no other stamp, no tree
        VertexMask bare;     // the earth coal lies on, which stays earth
    };

    // What Content::pinned holds on the crest of a bank that stands above the water on purpose, so that
    // the water beside it is not raised towards it.
    inline constexpr std::uint8_t kPinnedCrest = 2;

    // The terrain of a map before it is written to a document. Heights are in KaM Remake units (0..100).
    struct Content {
        std::vector<std::uint8_t> kind;   // per vertex: sim::TerrainKind of the surface
        std::vector<std::uint8_t> ground; // per vertex: the plain kind under it
        std::vector<std::uint8_t> height; // per vertex
        std::vector<std::uint8_t> under;  // per vertex: height under a mountain, else `height`
        std::vector<std::uint8_t> pinned; // per vertex: not 0 where the ground must not be moved
        std::vector<std::uint8_t> object; // per tile
        std::vector<std::uint8_t> deposit;
        // Per tile: 1 + the quarter turns clockwise of the tile's picture, 0 where it may be any.
        std::vector<std::uint8_t> turn;
        // Per tile: its own picture, which also decides who walks and builds there; baseTile
        // data::kNoSavedLook where the tile follows its corner kinds. Empty until the crossings are paved.
        std::vector<data::TileLook> looks;
        // Runs of vertices to be cobbled, each outwards from the end of a bridge.
        std::vector<std::vector<std::size_t>> paving;
        // Vertices at the end of a bridge where a patch of bare earth runs off it instead of paving.
        std::vector<std::size_t> wornEnds;
    };

    // What the sketch asks of the passes at vertex `vertex` of its grid. The relief's scale of local rise
    // and fall, per cent; what is added to the dirt field and to the wood density, of 0..255; and the
    // share of the usual stray trees, per cent.
    [[nodiscard]] std::int32_t reliefScale(const mapgen::Sketch& sketch, std::size_t vertex);
    [[nodiscard]] std::int32_t dirtBias(const mapgen::Sketch& sketch, std::size_t vertex);
    [[nodiscard]] std::int32_t woodBias(const mapgen::Sketch& sketch, std::size_t vertex);
    [[nodiscard]] std::int32_t strayPercent(const mapgen::Sketch& sketch, std::size_t vertex);

    // Closes the area of the sketch's main feature in the barrier mask, outside what is kept open.
    void stampElement(const mapgen::Sketch& sketch, Masks& masks);

    // Home centres, round the sketch's main feature, by player. False when the homes of this candidate
    // stand too close, one is open to enemies all round or stands alone among them; `spacing` is then the
    // nearest distance between two homes, held below the least allowed. The plan has its homes only.
    bool layoutHomes(const Context& context, Plan& plan, std::int32_t& spacing);
    void partition(const Context& context, Plan& plan);
    // The long rivers and ridges over the plan's borders, whose paths and relations must be final.
    [[nodiscard]] std::vector<Chain> chooseChains(const Context& context, const Plan& plan);
    // Chains, closed stretches, openings and materials of the borders.
    void closeBorders(const Context& context, Plan& plan);
    // The barrier mask, and the keep-open mask of openings and home cores.
    void rasterise(const Context& context, Plan& plan, Masks& masks);
    // Finds for every river opening a place along its river where a bridge along a row or a column fits,
    // narrowing the water there if none does, and a strip of bare land where not even that works. Cuts
    // the crossing into the barrier mask and moves the opening onto it, possibly to another border of the
    // same river. The water mask must be final but for this.
    void layCrossings(const Context& context, Plan& plan, Masks& masks);
    // Gives every vertex of water one surface of soft swells over a calmed level, the same for rivers,
    // lakes and seas. Moves no dry vertex. Goes before the crossings are paved, which level the water
    // round a bridge.
    void shapeWater(const Context& context, Content& content);
    // Fits the finished shores to each other: dry ground near water rises gently from its level, and no
    // water vertex stands above a dry neighbour. Takes the final vertex kinds and the bridge tiles.
    void settleShores(const Context& context, const Masks& masks, Content& content);
    // The ground and tiles of the river crossings: a bridge with its paved ends, or a level causeway,
    // each with a worn track.
    void paveCrossings(const Context& context, const Plan& plan, Content& content);
    // Per vertex near a river, 1 + the quarter turn that makes water drift down its course; 0 elsewhere.
    [[nodiscard]] VertexMask flowTurns(const Context& context, const Plan& plan);
    // Fills `content` with grass on the base ground: landforms, valleys along the water barriers, slopes
    // up to the rock barriers and level ground round every start.
    void buildRelief(const Context& context, const Plan& plan, const Masks& masks, Content& content);
    // Evens out the ground under the surfaces until neighbouring vertices, diagonal ones too, differ by
    // at most the numbers' step, leaving the pinned vertices where they are.
    void limitSlopes(const Context& context, Content& content);
    // How the coal of one map lies, the same for all its players. Walks are in tiles from a player's
    // nearest iron or gold mine.
    struct CoalTendency {
        std::int32_t nearest = 0; // no coal lies closer than this
        std::int32_t target = 0;  // fields are sought about this far off
        std::int32_t reach = 0;   // the farthest a field may begin
        std::int32_t parts = 1;   // fields of one player where the ground has room: 1 to 3
        std::array<std::int32_t, 2>
            share{}; // of the first and second field, percent; the last takes the rest
    };

    // Depends on the seed and the numbers alone, not on the attempt.
    [[nodiscard]] CoalTendency coalTendency(const Context& context);

    // Raises every stone outcrop that is neither a ridge nor part of a mine massif into a hill over the
    // ground under it, its outermost vertices left on that ground. Takes the final vertex kinds.
    void raiseStone(const Context& context, const Masks& masks, Content& content);
    // Relief, barrier terrain, start cores and every player's deposits.
    void buildHomes(const Context& context, const Plan& plan, Masks& masks, Content& content);
    // A way from every region's seed to each of its openings, round the deposits; widens the keep-open mask.
    void routeWays(const Context& context, Plan& plan, Masks& masks);
    void buildGround(const Context& context, const Plan& plan, const Masks& masks, Content& content);
    // Reshapes the vertex kinds until no tile holds three, save soft ground where two mountains of
    // different rock meet, or two the tile set has no transition between, and no legal mine place is left
    // without ore, then settles the mountain heights on those final kinds. Deposits stay where they are;
    // water and rock stay shut.
    void separateKinds(const Context& context, const Masks& masks, Content& content);
    // Removes south edge vertices of mountains until no legal mine plan is left without ore in the
    // rectangle its miner digs in. Mountain only shrinks, and only along edges facing down the map. True
    // when a vertex was removed; the grass put there may need fitting to the ground round it.
    bool closeEmptyMineFeet(const Context& context, Content& content);
    // Settles the heights where ridges, massifs and outcrops have joined: whatever shares a tile with soft
    // ground lies on the ground, and a ridge or massif rises from where the whole rock begins, across the
    // seam between the two as well.
    void settleMountains(const Context& context, const Masks& masks, Content& content);
    void buildGroves(const Context& context, const Plan& plan, const Masks& masks, Content& content);

    // Thins single trees out past the woods and strews small objects on the finished tiles. Only what may
    // be built over goes on town ground, and nothing that stops a step on a way or a deposit. Returns the
    // small objects per thousand land tiles.
    std::int32_t placeScenery(const Context& context, const Plan& plan, const Masks& masks, Content& content);

    // The base a tile with its own look gives the simulation; sim::kTileBaseNone without one.
    [[nodiscard]] std::uint8_t tileBaseOf(const content::ImportData& import, const data::TileLook& look);
    [[nodiscard]] sim::Terrain toTerrain(const Context& context, const Content& content);
    // The unmet conditions of play; also fills the report's shares.
    [[nodiscard]] std::vector<std::string> accept(const Context& context, const Plan& plan,
                                                  const Content& content, Report& report);
    [[nodiscard]] content::MapDocument toDocument(const Context& context, const Plan& plan,
                                                  const Content& content);

}
