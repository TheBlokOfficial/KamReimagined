#include "compose_work.hpp"

#include <cstdlib>

namespace kr::mapgen::compose::parts {

    namespace {

        // What town choice knows of the map.
        struct Land {
            std::vector<std::int32_t> room; // by player: buildable tiles within the room radius
            std::vector<std::int32_t> open; // the nodes a town may stand on
        };

        // Whether the values differ from their mean by more than `percent`; `worst` takes the difference.
        bool uneven(const std::vector<std::int32_t>& values, std::int32_t percent, std::int32_t& worst) {
            std::int64_t sum = 0;
            for (const std::int32_t value : values) {
                sum += value;
            }
            const auto mean = std::max<std::int64_t>(sum / static_cast<std::int64_t>(values.size()), 1);
            worst = 0;
            for (const std::int32_t value : values) {
                worst = std::max(worst, static_cast<std::int32_t>(std::abs(value - mean) * 100 / mean));
            }
            return worst > percent;
        }

        void judge(const Settings& settings, const Numbers& numbers, const Grid& grid, const Land& land,
                   Towns& towns) {
            const std::int32_t teams = settings.teams == 0 ? settings.players : settings.teams;
            std::vector<std::int32_t> walks(at(teams), 0);
            std::vector<std::int32_t> rooms(at(teams), 0);
            std::vector<std::int32_t> members(at(teams), 0);
            bool alone = false;
            for (std::int32_t p = 0; p < settings.players; ++p) {
                const std::vector<std::int32_t> walk = grid.walk({towns.nodes[at(p)]});
                std::int32_t enemy = kFar;
                std::int32_t ally = kFar;
                for (std::int32_t q = 0; q < settings.players; ++q) {
                    if (q != p) {
                        std::int32_t& nearest = settings.teamOf(q) == settings.teamOf(p) ? ally : enemy;
                        nearest = std::min(nearest, walk[at(towns.nodes[at(q)])]);
                    }
                }
                alone = alone || (ally != kFar && ally > enemy / 100 * numbers.allyPercent);
                walks[at(settings.teamOf(p))] += enemy;
                rooms[at(settings.teamOf(p))] += land.room[at(p)];
                ++members[at(settings.teamOf(p))];
            }
            for (std::size_t t = 0; t < walks.size(); ++t) {
                walks[t] /= members[t];
                // Room past twice the need is no advantage.
                rooms[t] = std::min(rooms[t] / members[t], 2 * numbers.roomTiles);
            }
            std::int32_t worst = 0;
            if (uneven(walks, numbers.balancePercent, towns.spread)) {
                towns.failures.emplace_back("walks to the enemy differ");
            }
            if (uneven(rooms, numbers.balancePercent, worst)) {
                towns.failures.emplace_back("home room differs");
            }
            if (alone) {
                towns.failures.emplace_back("an ally is farther than the enemy");
            }
        }

        // One placement: each team's first town far from the other teams', then its allies close by and
        // away from the enemy.
        Towns place(const Settings& settings, const Numbers& numbers, const Grid& grid, const Land& land,
                    core::RandomStream& stream, std::int32_t apart) {
            const std::int32_t teams = settings.teams == 0 ? settings.players : settings.teams;
            Towns towns;
            towns.nodes.assign(at(settings.players), -1);
            std::vector<std::int32_t> taken;
            const auto room = [&](std::int32_t node) {
                return std::ranges::all_of(taken, [&](std::int32_t other) {
                    return squared(grid.point(node), grid.point(other)) >=
                           std::int64_t{apart * kSub} * (apart * kSub);
                });
            };
            // How far from the edges the towns of this placement keep: from hugging them to well in.
            const std::int32_t margin =
                stream.between(14, std::max(std::min(settings.width, settings.height) / 5, 18)) * kSub;
            // A draw among the nodes whose score is within `slack` of the lowest; -1 when none has one.
            const auto pick = [&](const std::function<std::int32_t(std::int32_t)>& score,
                                  const std::function<std::int32_t(std::int32_t)>& slack) {
                std::vector<std::pair<std::int32_t, std::int32_t>> found;
                std::int32_t lowest = kFar;
                for (const std::int32_t node : land.open) {
                    const Point at = grid.point(node);
                    const bool inset = at.x >= margin && at.y >= margin &&
                                       at.x <= settings.width * kSub - margin &&
                                       at.y <= settings.height * kSub - margin;
                    if (!inset || !room(node)) {
                        continue;
                    }
                    const std::int32_t value = score(node);
                    if (value != kFar) {
                        found.emplace_back(value, node);
                        lowest = std::min(lowest, value);
                    }
                }
                if (found.empty()) {
                    return -1;
                }
                const std::int32_t most = lowest + slack(lowest);
                std::erase_if(found, [&](const auto& entry) { return entry.first > most; });
                return found[at(stream.below(static_cast<std::int32_t>(found.size())))].second;
            };

            const std::int32_t loose = stream.between(6, 35); // percent short of the farthest
            const std::int32_t beside = stream.between(apart, apart + 30) * 10; // walk between allies
            std::vector<std::int32_t> anchors;
            std::vector<std::int32_t> firsts(at(teams), -1);
            for (std::int32_t team = 0; team < teams; ++team) {
                std::int32_t node = -1;
                if (anchors.empty()) {
                    // Away from the middle, so that the next town finds room to be far from it.
                    node = pick(
                        [&](std::int32_t n) {
                            const Point at = grid.point(n);
                            return -length(at.x - settings.width * kSub / 2,
                                           at.y - settings.height * kSub / 2);
                        },
                        [](std::int32_t lowest) { return -lowest / 2; });
                } else {
                    const std::vector<std::int32_t> walk = grid.walk(anchors);
                    node = pick([&](std::int32_t n) { return -walk[at(n)]; },
                                [&](std::int32_t lowest) { return -lowest * loose / 100; });
                }
                if (node < 0) {
                    towns.nodes.clear();
                    return towns;
                }
                firsts[at(team)] = node;
                anchors.push_back(node);
                taken.push_back(node);
            }
            std::vector<std::vector<std::int32_t>> held(at(teams));
            for (std::int32_t team = 0; team < teams; ++team) {
                held[at(team)] = {firsts[at(team)]};
            }
            // Players of a team follow each other; the teams take turns, so none gets all the room first.
            for (std::int32_t turn = 0; turn < settings.players; ++turn) {
                for (std::int32_t p = 0; p < settings.players; ++p) {
                    const std::int32_t team = settings.teamOf(p);
                    std::int32_t index = 0;
                    for (std::int32_t q = 0; q < p; ++q) {
                        index += settings.teamOf(q) == team;
                    }
                    if (index != turn) {
                        continue;
                    }
                    if (turn == 0) {
                        towns.nodes[at(p)] = firsts[at(team)];
                        continue;
                    }
                    const std::vector<std::int32_t> own = grid.walk(held[at(team)]);
                    std::vector<std::int32_t> enemies;
                    for (std::int32_t t = 0; t < teams; ++t) {
                        if (t != team) {
                            enemies.insert(enemies.end(), held[at(t)].begin(), held[at(t)].end());
                        }
                    }
                    const std::vector<std::int32_t> enemy = grid.walk(enemies);
                    const std::int32_t node =
                        pick([&](std::int32_t n) { return std::abs(own[at(n)] - beside) - enemy[at(n)] / 3; },
                             [](std::int32_t) { return 150; });
                    if (node < 0) {
                        towns.nodes.clear();
                        return towns;
                    }
                    towns.nodes[at(p)] = node;
                    held[at(team)].push_back(node);
                    taken.push_back(node);
                }
            }
            judge(settings, numbers, grid, land, towns);
            return towns;
        }

    }

    Towns chooseTowns(const Settings& settings, const Numbers& numbers, std::int32_t attempt) {
        const Grid grid(settings);
        Land land{.room = std::vector<std::int32_t>(at(settings.players), numbers.roomTiles), .open = {}};
        for (std::int32_t node = 0; node < grid.nodes(); ++node) {
            const Point p = grid.point(node);
            // Only the south foot of rock carries mines, so a town needs ground north of it for its own.
            if (p.y >= 30 * kSub && p.y <= (settings.height - 12) * kSub) {
                land.open.push_back(node);
            }
        }
        Towns best;
        for (const std::int32_t apart :
             {numbers.townsApart, numbers.townsApart * 3 / 4, numbers.townsApart / 2}) {
            for (std::int32_t i = 0; i < numbers.townPlacements; ++i) {
                core::RandomStream stream = random(settings.seed, Draw::Towns, attempt * 16 + i);
                Towns towns = place(settings, numbers, grid, land, stream, apart);
                if (towns.nodes.empty()) {
                    continue;
                }
                if (best.nodes.empty() || towns.failures.size() < best.failures.size() ||
                    (towns.failures.size() == best.failures.size() && towns.spread < best.spread)) {
                    best = std::move(towns);
                }
                if (best.failures.empty()) {
                    break;
                }
            }
            if (!best.nodes.empty()) {
                if (apart < numbers.townsApart) {
                    best.failures.emplace_back("towns stand too close");
                }
                break;
            }
        }
        return best;
    }

    void judgeTowns(const Layout& layout, const Numbers& numbers, const Grid& grid, Towns& towns) {
        Land land;
        const std::int64_t reach = std::int64_t{numbers.roomRadius * kSub} * (numbers.roomRadius * kSub);
        for (const Point& home : layout.homes) {
            std::int32_t count = 0;
            for (std::int32_t node = 0; node < grid.nodes(); ++node) {
                const Point p = grid.point(node);
                count += squared(p, home) <= reach && clearance(layout.masses, p) > 2 * kSub ? 1 : 0;
            }
            land.room.push_back(count * kCellTiles * kCellTiles);
            if (land.room.back() < numbers.roomTiles) {
                towns.failures.emplace_back("too little room for a town");
            }
        }
        judge(layout.settings, numbers, grid, land, towns);
        const std::vector<std::int32_t> side = grid.sides();
        for (const std::int32_t node : towns.nodes) {
            if (side[at(node)] != side[at(towns.nodes.front())]) {
                towns.failures.emplace_back("no way to a town");
                break;
            }
        }
    }

}