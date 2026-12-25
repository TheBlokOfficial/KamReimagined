#pragma once

#include <kr/core/random.hpp>
#include <kr/mapgen/pencil_plan.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

// What the stages of the pencil plan share. Distances named `...Sub` are in 1/kSub of a tile.
namespace kr::mapgen::pencil::detail {

    inline constexpr std::int32_t kMineBoxWide = 36;
    inline constexpr std::int32_t kMineBoxDeep = 14;
    inline constexpr std::int32_t kMineBoxNear = 10;  // from the settlement to the box's near side, usually
    inline constexpr std::int32_t kMineBoxBeside = 6; // of a mountain right beside the storehouse
    inline constexpr std::int32_t kIronFoot = 20;
    inline constexpr std::int32_t kGoldFoot = 14;
    inline constexpr std::int32_t kSplitGap = 10; // between the feet of a player's two mountains
    // Tiles from the storehouse within which a start's deposits count as its own.
    inline constexpr std::int32_t kMineReach = 45;
    inline constexpr std::int32_t kOreRise = 4; // tiles the middle of an ore body lies north of its foot

    // Whether ore above a foot `north` tiles north of the storehouse, `aside` tiles east or west of it, is in
    // the start's reach.
    [[nodiscard]] constexpr bool oreInReach(std::int32_t aside, std::int32_t north) {
        return aside * aside + (north + kOreRise) * (north + kOreRise) <= kMineReach * kMineReach;
    }

    // Tiles, edges included.
    struct Box {
        std::int32_t x0 = 0;
        std::int32_t y0 = 0;
        std::int32_t x1 = 0;
        std::int32_t y1 = 0;
    };

    // What of a start stands right beside its storehouse, on the starts that have something there.
    enum class Beside : std::uint8_t { None, Mountain, Coal, Stone };

    // A settlement's ground before it has a player.
    struct Home {
        Point centre{};
        bool served = false;     // the first line carries its mines, so it needs no box
        Box box{};               // for a mountain of its own, unless served
        std::int32_t offset = 0; // tiles east of the centre where the mines are wanted
        std::int32_t foot = 0;   // west end of the feet on the first line, in sub-units, if served
        bool raised = false;     // a mountain stands in the box
        Beside beside = Beside::None;
    };

    struct Work {
        Plan plan;
        std::vector<Home> homes; // by player
    };

    // A point of a line's course with half the line's width there.
    struct Sample {
        Point at;
        std::int32_t half = 0;
        std::int32_t segment = 0; // from point `segment` to the next
    };

    // The stream of one thing of one stage (1-based), replayed by the stage's draw index.
    [[nodiscard]] core::RandomStream stream(const Plan& plan, std::size_t stage, std::int32_t thing);

    [[nodiscard]] std::int32_t distanceSub(Point a, Point b);
    [[nodiscard]] std::int32_t boxDistanceSub(Point point, const Box& box);
    // The vector of one step of `length` sub-units at `heading`, of 64 to the turn, 0 east, 16 south.
    [[nodiscard]] Point stepAt(std::int32_t heading, std::int32_t length);
    // The heading closest to the direction of `vector`.
    [[nodiscard]] std::int32_t headingOf(Point vector);

    // The course at about a tile's steps.
    [[nodiscard]] std::vector<Sample> samplesOf(const Line& line);
    // From a point to the nearest edge of a line; negative inside it.
    [[nodiscard]] std::int32_t edgeDistanceSub(std::span<const Sample> line, Point point);
    // Where a range passes north of `centre` near enough, flat enough and long enough to carry its mines:
    // the west end of that stretch in sub-units, the one nearest to `offset` tiles east of straight north.
    [[nodiscard]] std::optional<std::int32_t> servedFoot(const Line& line, std::span<const Sample> samples,
                                                         Point centre, std::int32_t offset);

    // The open area each cell belongs to, numbered from 0; -1 for a closed cell. Cells of one area can be
    // walked between.
    [[nodiscard]] std::vector<std::int32_t> openAreas(const Plan& plan);

    // Teams that stand together; 0..players-1 belong to team player * teams / players.
    [[nodiscard]] std::int32_t teamCount(const Settings& settings);
    // Whether the closed cells leave every team whole, or each team's players spread evenly over the areas
    // that hold settlements. `homes` are by player.
    [[nodiscard]] bool teamsBalanced(const Plan& plan, std::span<const Home> homes);

    [[nodiscard]] Point cellCentre(const Plan& plan, std::int32_t cell);
    // Index of the cell that holds `point`, clamped to the grid.
    [[nodiscard]] std::int32_t cellAt(const Plan& plan, Point point);
    // Whether the straight way from `a` to `b` crosses the line's course.
    [[nodiscard]] bool separates(const Line& line, Point a, Point b);

    // Empties the grid and closes the cells of the plan's lines; a cell stays with the line that took it
    // first.
    void closeLines(Plan& plan);
    // The open neighbours of a cell, the diagonal ones only where no corner of closed cells is cut.
    // Calls `visit(neighbour, diagonal)` in a fixed order.
    template <class Visit> void forNeighbours(const Plan& plan, std::int32_t cell, const Visit& visit) {
        const std::int32_t wide = plan.cellsWide;
        const std::int32_t x = cell % wide;
        const std::int32_t y = cell / wide;
        const auto open = [&](std::int32_t cx, std::int32_t cy) {
            return cx >= 0 && cy >= 0 && cx < wide && cy < plan.cellsHigh &&
                   plan.cells[static_cast<std::size_t>(cy * wide + cx)].closed == Closed::None;
        };
        for (std::int32_t dy = -1; dy <= 1; ++dy) {
            for (std::int32_t dx = -1; dx <= 1; ++dx) {
                const bool diagonal = dx != 0 && dy != 0;
                if ((dx == 0 && dy == 0) || !open(x + dx, y + dy) ||
                    (diagonal && !open(x + dx, y) && !open(x, y + dy))) {
                    continue;
                }
                visit((y + dy) * wide + x + dx, diagonal);
            }
        }
    }

    // Where a player's iron (index 0) and gold (1) feet stand on a mountain: west end and the line of the
    // foot in tiles, and the mountain's index.
    struct Feet {
        std::array<std::int32_t, 2> west{};
        std::array<std::int32_t, 2> south{};
        std::array<std::int32_t, 2> mass{-1, -1};
    };
    // Raises the mountains of the homes marked `raised` in the map's manner, each home's feet straight and
    // facing south, and records them in `feet`, by player. `lean` leaves out what reaches beyond the feet.
    void raiseMountains(Work& work, std::span<Feet> feet, std::span<const std::uint8_t> ironWest, bool lean);

    // Gives every open area without a node a place, or closes it into what bounds it when it is too small.
    void settlePockets(Work& work);

    // The stages. Each returns false, with the reason in the plan's failures, when a thing it needs finds no
    // place.
    void drawIntent(Plan& plan);                                 // 1
    [[nodiscard]] bool placeFirstLineAndSettlements(Work& work); // 2
    [[nodiscard]] bool placeLaterLineAndMines(Work& work);       // 3
    [[nodiscard]] bool placePlaces(Work& work);                  // 4
    void floodRegions(Plan& plan);                               // 5

    // Whether the cell at `cell` comes within 3 tiles of the storehouse at `storehouse`, its door or the
    // starting troops, which nothing may stand on.
    [[nodiscard]] bool onStartGround(Point cell, Point storehouse);

    // One entry per cell of the grid, non-zero where a way passes.
    [[nodiscard]] std::vector<std::uint8_t> wayCells(const Plan& plan);

    // Stage 9: lays each start's coal, stone, wood and fields, and measures the room of its town.
    // `keepFree` is empty or holds one entry per cell of the grid; no part takes a cell marked non-zero.
    [[nodiscard]] bool layQuarters(Work& work, const Numbers& numbers,
                                   std::span<const std::uint8_t> keepFree);

    // Whether every town has the room to spread over, and none much less than the others.
    [[nodiscard]] bool roomEnough(std::span<const Town> towns);

    // Stage 10: adds a failure for each rejecting measure the finished plan does not meet and a note for the
    // closing cost, and records what was measured.
    void measurePlan(Plan& plan);

    // Stage 6: gives every line its task and takes out the lines that only repeat one, then routes the
    // ways over the regions and places their crossings. The ways get no course yet.
    void giveLineTasks(Work& work);
    void planWays(Plan& plan);
    // Stage 7: shapes the lines' courses for their crossings, floods the regions again and opens the cells
    // of the crossings.
    void finishCourses(Work& work);
    // Lays each way's points over the finished grid.
    void layWays(Plan& plan);

    // Half the line's width and its direction (kSub long) where its course passes nearest to `at`.
    struct Across {
        Point at;
        std::int32_t half = 0;
        Point along;
    };
    [[nodiscard]] Across acrossAt(const Line& line, Point at);
    // The point `tiles` from `from` in the direction `unit`, which is kSub long.
    [[nodiscard]] inline Point shifted(Point from, Point unit, std::int32_t tiles) {
        return {from.x + unit.x * tiles, from.y + unit.y * tiles};
    }

}
