#include "pencil_lines.hpp"
#include "pencil_work.hpp"

#include <kr/core/isqrt.hpp>

#include <algorithm>
#include <bit>
#include <cstdlib>

namespace kr::mapgen::pencil::detail {

    namespace {

        constexpr std::int32_t kDraws = 32;
        constexpr std::int32_t kMisses = 64;  // before the settlements stand closer
        constexpr std::int32_t kClosest = 50; // between settlements, at least
        constexpr std::int32_t kEdge = 16;
        constexpr std::int32_t kOffLine = 20; // from a settlement to the first line's edge
        constexpr std::int32_t kOffBox = 10;  // from a settlement to another's mine box
        constexpr std::int32_t kRestarts = 4; // of the settlements on one course

        bool boxesApart(const Box& a, const Box& b) {
            constexpr std::int32_t kGap = 6;
            return a.x1 + kGap <= b.x0 || b.x1 + kGap <= a.x0 || a.y1 + kGap <= b.y0 || b.y1 + kGap <= a.y0;
        }

        // Whether a settlement at `centre` has ground for its mines; sets `home`.
        bool hasMineGround(const Plan& plan, core::RandomStream& random, std::span<const Home> homes,
                           const Line& line, std::span<const Sample> samples, Home& home) {
            // Far enough aside, a mountain clears the storehouse and may come down level with it, so that the
            // starts of a map have their rock and mines on different sides.
            home.offset = random.between(-34, 34);
            const std::int32_t wide = kMineBoxWide + (plan.intent.mountainSplit ? kSplitGap : 0);
            const bool aside = std::abs(home.offset) >= wide / 2 + 5;
            const std::int32_t further = random.between(aside ? -16 : 0, 14);
            home.beside = random.below(1000) < 400 ? static_cast<Beside>(1 + random.below(3)) : Beside::None;
            if (const auto foot = servedFoot(line, samples, home.centre, home.offset)) {
                home.served = true;
                home.foot = *foot;
                return true;
            }
            const auto takes = [&](std::int32_t offset, std::int32_t north) {
                const std::int32_t x = home.centre.x / kSub + offset - wide / 2;
                const std::int32_t near = home.centre.y / kSub - north;
                home.box = {x, near - kMineBoxDeep, x + wide, near};
                // The middle of the outer mine's ore, about 8 tiles in from the box's far side.
                if (!oreInReach(std::abs(offset) + wide / 2 - 8, north)) {
                    return false;
                }
                if (home.box.x0 < 0 || home.box.y0 < 0 || home.box.x1 > plan.settings.width) {
                    return false;
                }
                return std::ranges::none_of(samples,
                                            [&](const Sample& s) {
                                                return boxDistanceSub(s.at, home.box) - s.half < 6 * kSub;
                                            }) &&
                       std::ranges::all_of(homes, [&](const Home& other) {
                           return boxDistanceSub(other.centre, home.box) >= kOffBox * kSub &&
                                  (other.served ||
                                   (boxesApart(home.box, other.box) &&
                                    boxDistanceSub(home.centre, other.box) >= kOffBox * kSub));
                       });
            };
            // Coal beside the storehouse needs room between it and feet still within the coal's reach.
            const std::int32_t near = home.beside == Beside::Mountain ? kMineBoxBeside : kMineBoxNear;
            const std::int32_t wanted = home.beside == Beside::Mountain ? near
                                        : home.beside == Beside::Coal   ? near + 4 + further / 3
                                                                        : near + further;
            // The wanted place first, then ones that take less room.
            return takes(home.offset, wanted) || takes(home.offset / 3, near) || takes(-home.offset, near);
        }

        // How many settlements each side of a line across the map is to hold in a team game, and whether
        // whole teams stand on a side rather than half of each.
        struct Sides {
            std::array<std::int32_t, 2> area{-1, -1};
            std::array<std::int32_t, 2> wanted{};
            bool parted = false;
        };

        std::vector<std::int32_t> teamSizes(const Settings& settings) {
            std::vector<std::int32_t> sizes(static_cast<std::size_t>(teamCount(settings)), 0);
            for (std::int32_t p = 0; p < settings.players; ++p) {
                ++sizes[static_cast<std::size_t>(p * teamCount(settings) / settings.players)];
            }
            return sizes;
        }

        // Which teams make up exactly `count` players, as a mask; 0 if none do.
        std::uint32_t wholeTeams(std::span<const std::int32_t> sizes, std::int32_t count) {
            for (std::uint32_t mask = 1; mask < (1U << sizes.size()); ++mask) {
                std::int32_t sum = 0;
                for (std::size_t t = 0; t < sizes.size(); ++t) {
                    sum += (mask >> t & 1U) != 0 ? sizes[t] : 0;
                }
                if (sum == count) {
                    return mask;
                }
            }
            return 0;
        }

        // The two largest open areas and what each is to hold: as near to half as the teams allow.
        std::optional<Sides> drawSides(const Plan& plan, core::RandomStream& random,
                                       std::span<const std::int32_t> area) {
            std::vector<std::int32_t> size(plan.cells.size(), 0);
            for (const std::int32_t a : area) {
                if (a >= 0) {
                    ++size[static_cast<std::size_t>(a)];
                }
            }
            Sides sides;
            for (std::int32_t side = 0; side < 2; ++side) {
                const auto largest = std::ranges::max_element(size);
                if (*largest == 0) {
                    return std::nullopt;
                }
                sides.area[static_cast<std::size_t>(side)] =
                    static_cast<std::int32_t>(largest - size.begin());
                *largest = 0;
            }

            const std::vector<std::int32_t> sizes = teamSizes(plan.settings);
            const std::int32_t players = plan.settings.players;
            std::int32_t least = 0;
            std::int32_t most = 0;
            for (const std::int32_t s : sizes) {
                least += s / 2;
                most += (s + 1) / 2;
            }
            const std::int32_t half = players / 2;
            std::int32_t first = 0;
            for (std::int32_t n = 1; n < players; ++n) {
                const bool allowed = (n >= least && n <= most) || wholeTeams(sizes, n) != 0;
                if (allowed && (first == 0 || std::abs(2 * n - players) < std::abs(2 * first - players))) {
                    first = n;
                }
            }
            if (first == 0 || std::abs(first - half) > half / 2) {
                first = std::clamp(half, least, most);
            }
            const bool canPart = wholeTeams(sizes, first) != 0;
            const bool canHalve = first >= least && first <= most;
            sides.parted = canPart && (!canHalve || random.below(2) == 0);
            sides.wanted = {first, players - first};
            if (random.below(2) == 0) {
                std::swap(sides.area[0], sides.area[1]);
            }
            return sides;
        }

        // The settlements of one course of the first line, or nothing where they do not fit. With `sides`,
        // each side of the line takes no more than it is to hold.
        std::vector<Home> placeHomes(Plan& plan, core::RandomStream& random, const Sides* sides,
                                     std::span<const std::int32_t> area) {
            const Line& line = plan.lines.front();
            const std::vector<Sample> samples = samplesOf(line);
            const std::int32_t players = plan.settings.players;
            const std::int32_t width = plan.settings.width;
            const std::int32_t height = plan.settings.height;
            const auto root =
                static_cast<std::int32_t>(core::isqrt(static_cast<std::uint64_t>(width * height / players)));
            std::int32_t spacing = std::max(root * 9 / 10, kClosest);

            std::vector<Home> homes;
            std::array<std::int32_t, 2> held{};
            std::int32_t misses = 0;
            while (static_cast<std::int32_t>(homes.size()) < players) {
                Home home{.centre = {random.between(kEdge, width - kEdge) * kSub,
                                     random.between(kEdge, height - kEdge) * kSub}};
                // Half the draws of a map with a range first look south of it, so that it carries mines.
                if (line.kind == LineKind::Range && random.below(2) == 0) {
                    const Sample& foot = samples[static_cast<std::size_t>(
                        random.below(static_cast<std::int32_t>(samples.size())))];
                    const Point under{foot.at.x + random.between(-16, 16) * kSub,
                                      foot.at.y + foot.half + random.between(22, 40) * kSub};
                    if (under.x >= kEdge * kSub && under.x <= (width - kEdge) * kSub &&
                        under.y >= kEdge * kSub && under.y <= (height - kEdge) * kSub) {
                        home.centre = under;
                    }
                }
                bool apart = std::ranges::all_of(homes, [&](const Home& other) {
                    return distanceSub(other.centre, home.centre) >= spacing * kSub;
                });
                // Enemies stand on both sides of a line that cuts the map, so the last one stands across it
                // from some other if no two do yet. A line that can be walked round parts nobody for good.
                const auto parts = [&](Point a) {
                    return std::ranges::any_of(
                        homes, [&](const Home& other) { return separates(line, a, other.centre); });
                };
                const bool lastOnOneSide =
                    sides == nullptr && cutsMap(line) &&
                    static_cast<std::int32_t>(homes.size()) == players - 1 && !parts(home.centre) &&
                    std::ranges::none_of(homes, [&](const Home& other) { return parts(other.centre); });
                std::size_t side = 0;
                if (sides != nullptr) {
                    const std::int32_t in = area[static_cast<std::size_t>(cellAt(plan, home.centre))];
                    side = in == sides->area[0] ? 0 : 1;
                    apart = apart && (in == sides->area[0] || in == sides->area[1]) &&
                            held[side] < sides->wanted[side];
                }
                if (apart && !lastOnOneSide && edgeDistanceSub(samples, home.centre) >= kOffLine * kSub &&
                    hasMineGround(plan, random, homes, line, samples, home)) {
                    homes.push_back(home);
                    ++held[side];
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

        // Whether every town would have room to spread: the open ground within a walk of its storehouse,
        // nearer to it than to another and clear of the mines' boxes, before deposits and woods take theirs.
        bool townsHaveRoom(const Plan& plan, std::span<const Home> homes, std::int32_t wanted) {
            constexpr std::int32_t kWalk = 36;     // tiles, straight
            constexpr std::int32_t kEnough = 3000; // beyond which more ground does not make a start richer
            const std::int32_t edge = kCellTiles * kSub;
            std::vector<std::int32_t> room;
            for (std::size_t h = 0; h < homes.size(); ++h) {
                const Point centre = homes[h].centre;
                const auto takes = [&](std::int32_t c) {
                    const Point at = cellCentre(plan, c);
                    const std::int32_t own = distanceSub(at, centre);
                    if (plan.cells[static_cast<std::size_t>(c)].closed != Closed::None ||
                        own > kWalk * kSub) {
                        return false;
                    }
                    for (std::size_t o = 0; o < homes.size(); ++o) {
                        if ((o != h && distanceSub(at, homes[o].centre) <= own) ||
                            (!homes[o].served && boxDistanceSub(at, homes[o].box) == 0)) {
                            return false;
                        }
                    }
                    return true;
                };
                std::vector<std::uint8_t> seen(plan.cells.size(), 0);
                std::vector<std::int32_t> open{cellAt(plan, {centre.x + edge / 4, centre.y + edge / 4})};
                seen[static_cast<std::size_t>(open.front())] = 1;
                std::int32_t count = 0;
                while (!open.empty()) {
                    const std::int32_t cell = open.back();
                    open.pop_back();
                    ++count;
                    forNeighbours(plan, cell, [&](std::int32_t next, bool) {
                        if (seen[static_cast<std::size_t>(next)] == 0 && takes(next)) {
                            seen[static_cast<std::size_t>(next)] = 1;
                            open.push_back(next);
                        }
                    });
                }
                room.push_back(std::min(count * kCellTiles * kCellTiles, kEnough));
            }
            std::int64_t sum = 0;
            for (const std::int32_t r : room) {
                sum += r;
            }
            const std::int32_t least = std::ranges::min(room);
            return least >= wanted &&
                   std::int64_t{least} * 6 * static_cast<std::int64_t>(room.size()) >= sum * 5;
        }

        // Round the map's centre, so that neighbours in the order are neighbours on the map.
        void sortRound(const Plan& plan, std::vector<Home>& homes) {
            const Point middle{plan.settings.width * kSub / 2, plan.settings.height * kSub / 2};
            const auto lower = [&](Point p) { return p.y < middle.y || (p.y == middle.y && p.x < middle.x); };
            std::ranges::stable_sort(homes, [&](const Home& a, const Home& b) {
                if (lower(a.centre) != lower(b.centre)) {
                    return lower(b.centre);
                }
                return std::int64_t{a.centre.x - middle.x} * (b.centre.y - middle.y) >
                       std::int64_t{a.centre.y - middle.y} * (b.centre.x - middle.x);
            });
        }

        // Which homes each team may take so that the teams stand alike; sets of homes are bit masks.
        class Seating {
        public:
            Seating(const Plan& plan, core::RandomStream& random, std::span<const Home> homes)
                : m_random(random), m_sizes(teamSizes(plan.settings)), m_taken(m_sizes.size(), 0),
                  m_count(homes.size()) {
                const auto squared = [&](std::size_t a, std::size_t b) {
                    const std::int64_t dx = homes[a].centre.x - homes[b].centre.x;
                    const std::int64_t dy = homes[a].centre.y - homes[b].centre.y;
                    return dx * dx + dy * dy;
                };
                m_near.assign(m_count, 0);
                for (std::size_t a = 0; a < m_count; ++a) {
                    for (std::size_t b = 0; b < m_count; ++b) {
                        m_apart.push_back(distanceSub(homes[a].centre, homes[b].centre));
                        // Neighbours: no third home stands in the circle over the line between them.
                        bool clear = a != b;
                        for (std::size_t c = 0; clear && c < m_count; ++c) {
                            clear = c == a || c == b || squared(a, c) + squared(b, c) >= squared(a, b);
                        }
                        m_near[a] |= clear ? 1U << b : 0U;
                    }
                }
            }

            // One of the valid seatings, each as likely: the homes of each team, or nothing. `onFirst`
            // holds how many of each team stand on the first side, whose homes are `first`; empty: any.
            [[nodiscard]] std::vector<std::uint32_t> draw(std::uint32_t first,
                                                          std::vector<std::int32_t> onFirst) {
                m_first = first;
                m_onFirst = std::move(onFirst);
                m_valid = 0;
                m_chosen.clear();
                seat(0, (1U << m_count) - 1U);
                return m_chosen;
            }

        private:
            [[nodiscard]] bool connected(std::uint32_t team) const {
                std::uint32_t reached = team & (~team + 1U);
                for (std::uint32_t before = 0; before != reached;) {
                    before = reached;
                    for (std::size_t h = 0; h < m_count; ++h) {
                        if ((before >> h & 1U) != 0) {
                            reached |= m_near[h] & team;
                        }
                    }
                }
                return reached == team;
            }

            // Whether the mean distance between allies of the most spread team is at most 5/4 of the
            // least spread one's.
            [[nodiscard]] bool spreadAlike() const {
                std::int64_t least = 0;
                std::int64_t most = 0;
                for (const std::uint32_t team : m_taken) {
                    std::int64_t sum = 0;
                    std::int64_t pairs = 0;
                    for (std::size_t a = 0; a < m_count; ++a) {
                        for (std::size_t b = a + 1; b < m_count; ++b) {
                            if ((team >> a & team >> b & 1U) != 0) {
                                sum += m_apart[a * m_count + b];
                                ++pairs;
                            }
                        }
                    }
                    if (pairs != 0) {
                        const std::int64_t mean = sum / pairs;
                        least = least == 0 ? mean : std::min(least, mean);
                        most = std::max(most, mean);
                    }
                }
                return most * 4 <= least * 5;
            }

            void seat(std::size_t team, std::uint32_t left) {
                if (team == m_sizes.size()) {
                    if (spreadAlike() && m_random.below(++m_valid) == 0) {
                        m_chosen = m_taken;
                    }
                    return;
                }
                for (std::uint32_t mask = left; mask != 0; mask = (mask - 1U) & left) {
                    if (std::popcount(mask) != m_sizes[team] ||
                        (!m_onFirst.empty() && std::popcount(mask & m_first) != m_onFirst[team]) ||
                        !connected(mask)) {
                        continue;
                    }
                    m_taken[team] = mask;
                    seat(team + 1, left & ~mask);
                }
            }

            core::RandomStream& m_random;
            std::vector<std::int32_t> m_sizes;
            std::vector<std::uint32_t> m_taken;
            std::vector<std::uint32_t> m_chosen{};
            std::vector<std::uint32_t> m_near{};
            std::vector<std::int32_t> m_apart{};
            std::vector<std::int32_t> m_onFirst{};
            std::size_t m_count;
            std::uint32_t m_first = 0;
            std::int32_t m_valid = 0;
        };

        // The homes by player, or nothing where no seating of the teams is valid. With `sides`, each team
        // takes its share of each side of the line: all of it on one, or half on each.
        std::vector<Home> seatPlayers(const Plan& plan, core::RandomStream& random, std::vector<Home> homes,
                                      const Sides* sides, std::span<const std::int32_t> area) {
            sortRound(plan, homes);
            if (teamCount(plan.settings) == plan.settings.players) {
                return homes;
            }
            std::uint32_t firstSide = 0;
            std::vector<std::int32_t> onFirst;
            if (sides != nullptr) {
                for (std::size_t h = 0; h < homes.size(); ++h) {
                    const std::int32_t in = area[static_cast<std::size_t>(cellAt(plan, homes[h].centre))];
                    firstSide |= in == sides->area[0] ? 1U << h : 0U;
                }
                const std::vector<std::int32_t> sizes = teamSizes(plan.settings);
                const std::uint32_t whole = sides->parted ? wholeTeams(sizes, sides->wanted[0]) : 0;
                std::int32_t spare = sides->wanted[0];
                for (const std::int32_t s : sizes) {
                    spare -= s / 2;
                }
                for (std::size_t t = 0; t < sizes.size(); ++t) {
                    std::int32_t first = (whole >> t & 1U) != 0 ? sizes[t] : 0;
                    if (!sides->parted) {
                        const std::int32_t extra = sizes[t] % 2 != 0 && spare > 0 ? 1 : 0;
                        spare -= extra;
                        first = sizes[t] / 2 + extra;
                    }
                    onFirst.push_back(first);
                }
            }
            Seating seating(plan, random, homes);
            std::vector<Home> seated;
            for (const std::uint32_t team : seating.draw(firstSide, std::move(onFirst))) {
                for (std::size_t h = 0; h < homes.size(); ++h) {
                    if ((team >> h & 1U) != 0) {
                        seated.push_back(homes[h]);
                    }
                }
            }
            return seated;
        }
        // Gives the homes to players.
        void seatTeams(Work& work, std::vector<Home> homes) {
            Plan& plan = work.plan;
            const std::int32_t players = plan.settings.players;
            const std::int32_t teams = teamCount(plan.settings);
            work.homes = std::move(homes);
            for (std::int32_t p = 0; p < players; ++p) {
                plan.nodes.push_back({.kind = NodeKind::Settlement,
                                      .centre = work.homes[static_cast<std::size_t>(p)].centre,
                                      .player = p,
                                      .team = p * teams / players});
            }
        }

    }

    bool placeFirstLineAndSettlements(Work& work) {
        Plan& plan = work.plan;
        core::RandomStream shape = stream(plan, 2, 1000);
        const Reach reach = drawReach(shape);
        const bool teamGame = teamCount(plan.settings) < plan.settings.players;
        bool courseFitted = false;
        // A line that leaves no room at its length is tried shorter.
        for (std::int32_t draw = 0; draw < 2 * kDraws; ++draw) {
            Reach tried = reach;
            if (draw >= kDraws) {
                tried = draw < 3 * kDraws / 2 ? Reach::FromEdge : Reach::Inside;
            }
            core::RandomStream random = stream(plan, 2, draw);
            const std::optional<Line> line = drawFirstCourse(plan, random, tried);
            if (!line || !takesCrossings(plan, *line)) {
                continue;
            }
            courseFitted = true;
            plan.lines.assign(1, *line);
            closeLines(plan);
            const std::vector<std::int32_t> area = openAreas(plan);
            for (std::int32_t restart = 0; restart < kRestarts; ++restart) {
                std::optional<Sides> sides;
                if (teamGame && cutsMap(*line)) {
                    sides = drawSides(plan, random, area);
                    if (!sides) {
                        break;
                    }
                }
                std::vector<Home> homes = placeHomes(plan, random, sides ? &*sides : nullptr, area);
                if (homes.empty()) {
                    continue;
                }
                homes = seatPlayers(plan, random, std::move(homes), sides ? &*sides : nullptr, area);
                if (homes.empty()) {
                    continue;
                }
                // The longer no stand is roomy, the less room is asked for, down to any: the finished towns
                // are judged later.
                const std::int32_t wanted = std::max(0, 2400 - 400 * (draw / (kDraws / 2)));
                if (teamsBalanced(plan, homes) &&
                    (draw >= 3 * kDraws / 2 || townsHaveRoom(plan, homes, wanted))) {
                    seatTeams(work, std::move(homes));
                    return true;
                }
            }
        }
        plan.failures.emplace_back(courseFitted ? "stage 2: no room for the settlements"
                                                : "stage 2: no course for the first line");
        return false;
    }
}
