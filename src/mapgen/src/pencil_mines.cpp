#include "pencil_lines.hpp"
#include "pencil_work.hpp"

#include <kr/core/isqrt.hpp>

#include <algorithm>
#include <optional>
#include <set>
#include <utility>

namespace kr::mapgen::pencil::detail {

    namespace {

        constexpr std::int32_t kDraws = 32;
        constexpr std::int32_t kThinRange = 6;

        // The long lines after the first, each left out when it finds no room.
        bool drawLaterLines(Work& work) {
            Plan& plan = work.plan;
            const bool both = plan.intent.lead == Lead::Both;
            const LineKind first = plan.intent.firstKind;
            const LineKind other = first == LineKind::River ? LineKind::Range : LineKind::River;
            const std::int32_t mayCut = plan.settings.players >= 8 ? 2 : 1;
            for (std::int32_t i = 1; i < plan.intent.lineCount; ++i) {
                core::RandomStream random = stream(plan, 3, i);
                const bool usual = random.below(1000) < 700;
                // A map of both gets the other kind second; otherwise most lines are of the map's kind.
                const LineKind kind = usual != (both && i == 1) ? first : other;
                Reach reach = drawReach(random);
                if (reach == Reach::Across && std::ranges::count_if(plan.lines, cutsMap) >= mayCut) {
                    reach = Reach::FromEdge;
                }
                bool drawn = false;
                // A line that finds no course at its length is tried shorter before it is given up.
                for (std::int32_t draw = 0; draw < 2 * kDraws && !drawn; ++draw) {
                    Reach tried = reach;
                    if (draw >= kDraws) {
                        tried =
                            reach == Reach::Across && draw < 3 * kDraws / 2 ? Reach::FromEdge : Reach::Inside;
                    }
                    core::RandomStream course = stream(plan, 3, 1000 * i + draw);
                    // The first tries of a range are aimed at a settlement that could use it.
                    const bool serving = draw < kDraws / 2;
                    if (std::optional<Line> line = drawLaterLine(work, course, kind, tried, serving)) {
                        plan.lines.push_back(std::move(*line));
                        closeLines(plan);
                        drawn = teamsBalanced(plan, work.homes);
                        if (!drawn) {
                            plan.lines.pop_back();
                        }
                    }
                }
                if (!drawn && both && i == 1) {
                    plan.failures.emplace_back("stage 3: no room for the second barrier");
                    return false;
                }
                if (!drawn) {
                    plan.notes.emplace_back("a line left out: no room");
                }
            }
            return true;
        }

        // Where the line's south edge passes `x`, among its samples that serve `centre`.
        std::int32_t footAt(std::span<const Sample> samples, std::int32_t x) {
            const Sample* nearest = &samples.front();
            for (const Sample& sample : samples) {
                if (std::abs(sample.at.x - x) < std::abs(nearest->at.x - x)) {
                    nearest = &sample;
                }
            }
            return nearest->at.y + nearest->half;
        }

        // The range that carries a settlement's mines, and where their feet begin.
        struct Carrier {
            std::int32_t line = -1;
            std::int32_t west = 0; // sub-units
            std::vector<Sample> samples{};
        };

        Carrier rangeFor(const Plan& plan, const Home& home) {
            for (std::size_t l = 0; l < plan.lines.size(); ++l) {
                std::vector<Sample> course = samplesOf(plan.lines[l]);
                std::optional<std::int32_t> west =
                    servedFoot(plan.lines[l], course, home.centre, home.offset);
                // A settlement placed for the first line has no box, so it keeps that range however thin.
                if (!west && home.served && l == 0) {
                    west = home.foot;
                }
                if (!west) {
                    continue;
                }
                // Another line between the settlement and the feet would cut it off from its mines.
                const Point mines{*west + (kIronFoot + kGoldFoot) / 2 * kSub, home.centre.y - 20 * kSub};
                if (std::ranges::any_of(plan.lines, [&](const Line& other) {
                        return &other != &plan.lines[l] && separates(other, home.centre, mines);
                    })) {
                    continue;
                }
                // Only the part north of the settlement, not a later bend of the same line.
                std::erase_if(course, [&](const Sample& s) {
                    return s.at.y + s.half >= home.centre.y || s.at.y + s.half < home.centre.y - 48 * kSub;
                });
                if (!course.empty()) {
                    return {static_cast<std::int32_t>(l), *west, std::move(course)};
                }
            }
            return {};
        }

        // Each settlement's iron and gold: at the foot of a range that serves it, else of its own mountain.
        void layCarriers(Work& work, bool lean) {
            Plan& plan = work.plan;
            closeLines(plan);
            plan.masses.clear();
            plan.deposits.clear();
            const std::int32_t players = plan.settings.players;
            std::vector<Carrier> carriers;
            std::vector<std::uint8_t> ironWest;
            for (std::int32_t p = 0; p < players; ++p) {
                Home& home = work.homes[static_cast<std::size_t>(p)];
                core::RandomStream random = stream(plan, 3, 100 + p);
                ironWest.push_back(random.below(2) == 0 ? 1 : 0);
                carriers.push_back(rangeFor(plan, home));
                home.raised = carriers.back().line < 0;
            }
            std::vector<Feet> feet(static_cast<std::size_t>(players));
            raiseMountains(work, feet, ironWest, lean);

            for (std::int32_t p = 0; p < players; ++p) {
                const auto i = static_cast<std::size_t>(p);
                const Carrier& carrier = carriers[i];
                const bool westward = ironWest[i] != 0;
                for (std::size_t side = 0; side < 2; ++side) {
                    Deposit deposit{.kind = side == 0 ? DepositKind::Iron : DepositKind::Gold, .player = p};
                    const std::int32_t length = (side == 0 ? kIronFoot : kGoldFoot) * kSub;
                    if (carrier.line >= 0) {
                        const std::int32_t first = (westward ? kIronFoot : kGoldFoot) * kSub;
                        // A stretch is found to within a tile, so one at the map's side may reach past it.
                        const std::int32_t right = plan.settings.width * kSub;
                        const std::int32_t from = carrier.west + ((side == 0) == westward ? 0 : first);
                        const std::int32_t west = std::clamp(from, 0, right);
                        const std::int32_t east = std::clamp(from + length, 0, right);
                        deposit.at = {west, footAt(carrier.samples, west)};
                        deposit.end = {east, footAt(carrier.samples, east)};
                        deposit.line = carrier.line;
                    } else {
                        const std::int32_t west = feet[i].west[side] * kSub;
                        const std::int32_t south = feet[i].south[side] * kSub;
                        deposit.at = {west, south};
                        deposit.end = {west + length, south};
                        deposit.mass = feet[i].mass[side];
                    }
                    plan.deposits.push_back(std::move(deposit));
                }
            }
        }

        std::int32_t rockPerMille(const Plan& plan) {
            std::int64_t rock = 0;
            for (const Cell& cell : plan.cells) {
                rock += cell.closed == Closed::Mass ||
                        (cell.closed == Closed::Line &&
                         plan.lines[static_cast<std::size_t>(cell.owner)].kind == LineKind::Range);
            }
            return static_cast<std::int32_t>(rock * 1000 / static_cast<std::int64_t>(plan.cells.size()));
        }

        // Rock is left out, then thinned, until it takes no more than its share of the map.
        bool carryMines(Work& work) {
            Plan& plan = work.plan;
            bool lean = false;
            while (true) {
                layCarriers(work, lean);
                if (rockPerMille(plan) <= 150) {
                    return true;
                }
                // What the mountains reach beyond their feet goes before any line does.
                if (!lean) {
                    lean = true;
                    continue;
                }
                // The latest range goes first, with the lines after it, which may rest on it.
                std::size_t latest = plan.lines.size();
                while (latest > 1 && plan.lines[latest - 1].kind != LineKind::Range) {
                    --latest;
                }
                if (latest > 1) {
                    plan.lines.resize(latest - 1);
                    plan.notes.emplace_back("later range left out: too much rock");
                    continue;
                }
                Line& first = plan.lines.front();
                if (first.kind == LineKind::Range && std::ranges::max(first.widths) > kThinRange) {
                    for (std::int32_t& width : first.widths) {
                        width = std::min(width, kThinRange);
                    }
                    plan.notes.emplace_back("range thinned: too much rock");
                    continue;
                }
                plan.failures.emplace_back("stage 3: rock over 15 %");
                return false;
            }
        }

        struct Field {
            DepositKind kind;
            std::int32_t tiles;
            std::int32_t nearest; // tiles from the settlement's centre
            std::int32_t farthest;
        };

        // Ground for one field, grown round `middle`; empty when there is not enough.
        std::vector<std::int32_t> growField(const Plan& plan, std::span<const std::uint8_t> taken,
                                            std::int32_t player, const Field& field, std::int32_t middle) {
            const std::size_t wanted = static_cast<std::size_t>((field.tiles + kCellTiles * kCellTiles - 1) /
                                                                (kCellTiles * kCellTiles));
            const std::int32_t reach =
                (2 * static_cast<std::int32_t>(core::isqrt(static_cast<std::uint64_t>(field.tiles / 3))) +
                 2) *
                kSub;
            const Point centre = cellCentre(plan, middle);
            const auto free = [&](std::int32_t c) {
                const auto i = static_cast<std::size_t>(c);
                if (plan.cells[i].closed != Closed::None || taken[i] != 0) {
                    return false;
                }
                const Point at = cellCentre(plan, c);
                const std::int32_t own = distanceSub(at, plan.nodes[static_cast<std::size_t>(player)].centre);
                if (own < field.nearest * kSub || distanceSub(at, centre) > reach) {
                    return false;
                }
                for (std::int32_t p = 0; p < plan.settings.players; ++p) {
                    if (p != player &&
                        distanceSub(at, plan.nodes[static_cast<std::size_t>(p)].centre) <= own) {
                        return false;
                    }
                }
                return true;
            };
            std::vector<std::int32_t> cells;
            std::set<std::pair<std::int32_t, std::int32_t>> front;
            std::vector<std::uint8_t> seen(plan.cells.size(), 0);
            if (free(middle)) {
                front.insert({0, middle});
                seen[static_cast<std::size_t>(middle)] = 1;
            }
            while (!front.empty() && cells.size() < wanted) {
                const std::int32_t cell = front.begin()->second;
                front.erase(front.begin());
                cells.push_back(cell);
                forNeighbours(plan, cell, [&](std::int32_t next, bool) {
                    if (seen[static_cast<std::size_t>(next)] == 0 && free(next)) {
                        front.insert({distanceSub(centre, cellCentre(plan, next)), next});
                        seen[static_cast<std::size_t>(next)] = 1;
                    }
                });
            }
            if (cells.size() < wanted) {
                cells.clear();
            }
            return cells;
        }

        // Ground for each player's coal, then stone. Coal is tried on the side of the mountains first.
        bool reserveFields(Work& work, const Numbers& numbers) {
            Plan& plan = work.plan;
            std::vector<std::uint8_t> taken(plan.cells.size(), 0);
            // A field sealed off from its settlement by rock or water would be of no use to it.
            const std::vector<std::int32_t> area = openAreas(plan);
            const std::array<Field, 2> fields{{{DepositKind::Coal, numbers.coalTiles, 8, 25},
                                               {DepositKind::Stone, numbers.stoneTiles, 10, 25}}};
            for (const Field& field : fields) {
                for (std::int32_t p = 0; p < plan.settings.players; ++p) {
                    const Point home = plan.nodes[static_cast<std::size_t>(p)].centre;
                    core::RandomStream random =
                        stream(plan, 3, 200 + p * 2 + (field.kind == DepositKind::Stone ? 1 : 0));
                    std::vector<std::int32_t> cells;
                    Point middle;
                    for (std::int32_t draw = 0; draw < kDraws && cells.empty(); ++draw) {
                        const bool north = field.kind == DepositKind::Coal && draw < kDraws / 2;
                        const std::int32_t dx = random.between(-field.farthest, field.farthest);
                        const std::int32_t dy = random.between(-field.farthest, north ? 0 : field.farthest);
                        middle = {home.x + dx * kSub, home.y + dy * kSub};
                        const std::int32_t away = distanceSub(home, middle);
                        if (away < field.nearest * kSub || away > field.farthest * kSub || middle.x < 0 ||
                            middle.y < 0 || middle.x >= plan.settings.width * kSub ||
                            middle.y >= plan.settings.height * kSub) {
                            continue;
                        }
                        if (area[static_cast<std::size_t>(cellAt(plan, middle))] !=
                            area[static_cast<std::size_t>(cellAt(plan, home))]) {
                            continue;
                        }
                        cells = growField(plan, taken, p, field, cellAt(plan, middle));
                    }
                    if (cells.empty()) {
                        plan.failures.emplace_back(field.kind == DepositKind::Coal
                                                       ? "stage 3: no ground for coal"
                                                       : "stage 3: no ground for stone");
                        return false;
                    }
                    for (const std::int32_t c : cells) {
                        taken[static_cast<std::size_t>(c)] = 1;
                    }
                    plan.deposits.push_back({.kind = field.kind,
                                             .player = p,
                                             .at = middle,
                                             .end = middle,
                                             .cells = std::move(cells)});
                }
            }
            return true;
        }

    }

    bool placeLaterLineAndMines(Work& work, const Numbers& numbers) {
        return drawLaterLines(work) && carryMines(work) && reserveFields(work, numbers);
    }

}
