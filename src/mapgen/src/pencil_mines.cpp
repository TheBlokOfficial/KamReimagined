#include "pencil_lines.hpp"
#include "pencil_work.hpp"

#include <algorithm>
#include <optional>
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
                    closeLines(plan); // without the line tried last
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
                // Only where mines may stand: nearer, their front would run through the storehouse's own
                // ground, and farther, or on a later bend of the line, their ore would be out of reach.
                std::erase_if(course, [&](const Sample& s) {
                    return s.at.y + s.half > home.centre.y - 20 * kSub ||
                           s.at.y + s.half < home.centre.y - 44 * kSub;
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

    }

    bool placeLaterLineAndMines(Work& work) {
        return drawLaterLines(work) && carryMines(work);
    }

}
