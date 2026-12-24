#pragma once

#include <kr/core/random.hpp>
#include <kr/mapgen/pencil_plan.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

// What the stages of the pencil plan share. Distances named `...Sub` are in 1/kSub of a tile.
namespace kr::mapgen::pencil::detail {

    inline constexpr std::int32_t kMineBoxWide = 36;
    inline constexpr std::int32_t kMineBoxDeep = 14;
    inline constexpr std::int32_t kMineBoxNorth = 20; // from the settlement to the box's near side
    inline constexpr std::int32_t kIronFoot = 20;
    inline constexpr std::int32_t kGoldFoot = 14;

    // Tiles, edges included.
    struct Box {
        std::int32_t x0 = 0;
        std::int32_t y0 = 0;
        std::int32_t x1 = 0;
        std::int32_t y1 = 0;
    };

    // A settlement's ground before it has a player.
    struct Home {
        Point centre{};
        bool served = false; // a range carries its mines, so it needs no box
        Box box{};           // for a mountain of its own, unless served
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
    // Whether a range passes north of `centre` near enough, flat enough and long enough to carry its mines.
    [[nodiscard]] bool serves(const Line& line, std::span<const Sample> samples, Point centre);

    [[nodiscard]] Point cellCentre(const Plan& plan, std::int32_t cell);
    // Index of the cell that holds `point`, clamped to the grid.
    [[nodiscard]] std::int32_t cellAt(const Plan& plan, Point point);
    // Empties the grid and closes the cells of the plan's lines; a cell stays with the line that took it
    // first.
    void closeLines(Plan& plan);
    // Per cell, the number of the open area it lies in, or -1 where closed.
    [[nodiscard]] std::vector<std::int32_t> openAreas(const Plan& plan);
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

    // The stages. Each returns false, with the reason in the plan's failures, when a thing it needs finds no
    // place.
    void drawIntent(Plan& plan);                                                   // 1
    [[nodiscard]] bool placeFirstLineAndSettlements(Work& work);                   // 2
    [[nodiscard]] bool placeLaterLineAndMines(Work& work, const Numbers& numbers); // 3
    [[nodiscard]] bool placePlaces(Work& work);                                    // 4
    void floodRegions(Plan& plan);                                                 // 5

}
