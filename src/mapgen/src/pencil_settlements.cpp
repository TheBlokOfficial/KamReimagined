#include "pencil_lines.hpp"
#include "pencil_work.hpp"

#include <kr/core/isqrt.hpp>

#include <algorithm>
#include <numeric>

namespace kr::mapgen::pencil::detail {

    namespace {

        constexpr std::int32_t kDraws = 32;
        constexpr std::int32_t kMisses = 64;  // before the settlements stand closer
        constexpr std::int32_t kClosest = 50; // between settlements, at least
        constexpr std::int32_t kEdge = 20;

        bool boxesApart(const Box& a, const Box& b) {
            constexpr std::int32_t kGap = 6;
            return a.x1 + kGap <= b.x0 || b.x1 + kGap <= a.x0 || a.y1 + kGap <= b.y0 || b.y1 + kGap <= a.y0;
        }

        // Whether a settlement at `centre` has ground for its mines; sets `home`.
        bool hasMineGround(const Plan& plan, core::RandomStream& random, std::span<const Home> homes,
                           const Line& line, std::span<const Sample> samples, Home& home) {
            const std::int32_t offset = random.between(-12, 12);
            if (serves(line, samples, home.centre)) {
                home.served = true;
                return true;
            }
            const std::int32_t x = home.centre.x / kSub + offset - kMineBoxWide / 2;
            const std::int32_t near = home.centre.y / kSub - kMineBoxNorth;
            home.box = {x, near - kMineBoxDeep, x + kMineBoxWide, near};
            if (home.box.x0 < 0 || home.box.y0 < 0 || home.box.x1 > plan.settings.width) {
                return false;
            }
            return std::ranges::none_of(
                       samples,
                       [&](const Sample& s) { return boxDistanceSub(s.at, home.box) - s.half < 6 * kSub; }) &&
                   std::ranges::all_of(homes, [&](const Home& other) {
                       return other.served || boxesApart(home.box, other.box);
                   });
        }

        // The settlements of one course of the first line, or nothing where they do not fit.
        std::vector<Home> placeHomes(Plan& plan, core::RandomStream& random,
                                     std::span<const std::int32_t> side) {
            const Line& line = plan.lines.front();
            const std::vector<Sample> samples = samplesOf(line);
            const std::int32_t players = plan.settings.players;
            const std::int32_t width = plan.settings.width;
            const std::int32_t height = plan.settings.height;
            const auto root =
                static_cast<std::int32_t>(core::isqrt(static_cast<std::uint64_t>(width * height / players)));
            std::int32_t spacing = std::max(root * 9 / 10, kClosest);
            const auto sideOf = [&](Point p) { return side[static_cast<std::size_t>(cellAt(plan, p))]; };

            std::vector<Home> homes;
            std::int32_t misses = 0;
            while (static_cast<std::int32_t>(homes.size()) < players) {
                Home home{.centre = {random.between(kEdge, width - kEdge) * kSub,
                                     random.between(kEdge, height - kEdge) * kSub}};
                const bool apart = std::ranges::all_of(homes, [&](const Home& other) {
                    return distanceSub(other.centre, home.centre) >= spacing * kSub;
                });
                // The last one stands across the line from the others if none does yet.
                const bool lastOnOneSide = static_cast<std::int32_t>(homes.size()) == players - 1 &&
                                           std::ranges::all_of(homes, [&](const Home& other) {
                                               return sideOf(other.centre) == sideOf(home.centre);
                                           });
                if (apart && !lastOnOneSide && sideOf(home.centre) >= 0 &&
                    edgeDistanceSub(samples, home.centre) >= 28 * kSub &&
                    hasMineGround(plan, random, homes, line, samples, home)) {
                    homes.push_back(home);
                    misses = 0;
                } else if (++misses == kMisses) {
                    if (spacing == kClosest) {
                        return {};
                    }
                    spacing = std::max(spacing * 9 / 10, kClosest);
                    misses = 0;
                }
            }
            plan.spacing = spacing;
            return homes;
        }

        // Gives the homes to players: round the map's centre, each team takes a consecutive run, begun where
        // the most enemy pairs end up across the first line.
        void seatTeams(Work& work, std::vector<Home> homes, std::span<const std::int32_t> side) {
            Plan& plan = work.plan;
            const std::int32_t players = plan.settings.players;
            const std::int32_t teams =
                plan.settings.teams < 2 || plan.settings.teams > players ? players : plan.settings.teams;
            const Point middle{plan.settings.width * kSub / 2, plan.settings.height * kSub / 2};
            const auto lower = [&](Point p) { return p.y < middle.y || (p.y == middle.y && p.x < middle.x); };
            std::ranges::stable_sort(homes, [&](const Home& a, const Home& b) {
                if (lower(a.centre) != lower(b.centre)) {
                    return lower(b.centre);
                }
                return std::int64_t{a.centre.x - middle.x} * (b.centre.y - middle.y) >
                       std::int64_t{a.centre.y - middle.y} * (b.centre.x - middle.x);
            });
            const auto seat = [&](std::int32_t start, std::int32_t player) -> const Home& {
                return homes[static_cast<std::size_t>((start + player) % players)];
            };
            std::int32_t best = 0;
            std::int32_t most = -1;
            for (std::int32_t start = 0; start < players; ++start) {
                std::int32_t across = 0;
                for (std::int32_t a = 0; a < players; ++a) {
                    for (std::int32_t b = a + 1; b < players; ++b) {
                        across += a * teams / players != b * teams / players &&
                                  side[static_cast<std::size_t>(cellAt(plan, seat(start, a).centre))] !=
                                      side[static_cast<std::size_t>(cellAt(plan, seat(start, b).centre))];
                    }
                }
                if (across > most) {
                    most = across;
                    best = start;
                }
            }
            for (std::int32_t p = 0; p < players; ++p) {
                work.homes.push_back(seat(best, p));
                plan.nodes.push_back({.kind = NodeKind::Settlement,
                                      .centre = seat(best, p).centre,
                                      .player = p,
                                      .team = p * teams / players});
            }
        }

    }

    bool placeFirstLineAndSettlements(Work& work) {
        Plan& plan = work.plan;
        bool courseFitted = false;
        for (std::int32_t draw = 0; draw < kDraws; ++draw) {
            core::RandomStream random = stream(plan, 2, draw);
            const Line line = drawFirstCourse(plan, random);
            if (!takesTwoCrossings(plan, line)) {
                continue;
            }
            courseFitted = true;
            plan.lines.assign(1, line);
            closeLines(plan);
            const std::vector<std::int32_t> side = openAreas(plan);
            std::vector<Home> homes = placeHomes(plan, random, side);
            if (!homes.empty()) {
                seatTeams(work, std::move(homes), side);
                return true;
            }
        }
        plan.failures.emplace_back(courseFitted ? "stage 2: no room for the settlements"
                                                : "stage 2: no course takes two crossings");
        return false;
    }

}
