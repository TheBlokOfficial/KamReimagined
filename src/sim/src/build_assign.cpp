#include "build_progress.hpp"

#include <kr/data/house_footprint.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iterator>
#include <optional>
#include <type_traits>
#include <variant>
#include <vector>

// The builder assignment pass, economy-g2-construction.md A2-A9 (ADR-0018 point 7, deviation #35).
namespace kr::sim {

    namespace {

        struct IdleBuilder {
            EntityId<Unit> id;
            std::uint8_t hand = 0;
            TilePos tile;
            AreaId area = kNoArea;
            bool taken = false;
        };

        // Exactly one of the two plan ids or the site is set. A site's jobs share its live count of hitting
        // builders, which their cost reads (A4).
        struct BuildJob {
            EntityId<HousePlan> housePlan{};
            EntityId<FieldPlan> fieldPlan{};
            TilePos tile;
            AreaId area = kNoArea;
            bool taken = false;
            EntityId<House> site{};
            const std::uint32_t* siteBuilders = nullptr;
        };

        using detail::kProgressPerWare;
        constexpr std::int32_t kCostPerSiteBuilder = 500;

        // A1: standing; a stay still running is ended by the assignment.
        [[nodiscard]] bool isStanding(const Unit& unit) noexcept {
            return std::holds_alternative<StayAction>(unit.action) && !unit.isStepping();
        }

        // A4: integer distance only, no path length; unreachable pairs are excluded by the caller.
        [[nodiscard]] std::int32_t jobCost(TilePos from, TilePos to) noexcept {
            const std::int32_t dx = std::abs(from.x - to.x);
            const std::int32_t dy = std::abs(from.y - to.y);
            return 100 * std::max(dx, dy) + 41 * std::min(dx, dy);
        }

        [[nodiscard]] std::int32_t jobCost(const IdleBuilder& builder, const BuildJob& job) noexcept {
            const std::uint32_t onSite = job.siteBuilders != nullptr ? *job.siteBuilders : 0;
            return jobCost(builder.tile, job.tile) + kCostPerSiteBuilder * static_cast<std::int32_t>(onSite);
        }

        [[nodiscard]] bool reaches(const IdleBuilder& builder, const BuildJob& job) noexcept {
            return !builder.taken && !job.taken && builder.area != kNoArea && builder.area == job.area;
        }

        // A6, per job kind: with more jobs than free builders each builder in unit slot order takes its
        // cheapest job, else each job in pool slot order takes the nearest builder; ties go to the lower
        // slot (strict less in slot order). `assign` commits one pair.
        template <class Assign>
        void matchTier(std::vector<IdleBuilder>& builders, std::vector<BuildJob>& jobs, Assign&& assign) {
            const auto freeBuilders =
                std::ranges::count_if(builders, [](const IdleBuilder& b) { return !b.taken; });
            const auto best = [](auto& candidates, const auto& fits, const auto& costOf) {
                using Candidate = std::remove_reference_t<decltype(candidates.front())>;
                Candidate* found = nullptr;
                std::int32_t foundCost = 0;
                for (Candidate& candidate : candidates) {
                    if (fits(candidate) && (found == nullptr || costOf(candidate) < foundCost)) {
                        found = &candidate;
                        foundCost = costOf(candidate);
                    }
                }
                return found;
            };
            const auto pair = [&](IdleBuilder& builder, BuildJob& job) {
                assign(builder, job);
                builder.taken = true;
                job.taken = true;
            };
            if (std::ssize(jobs) > freeBuilders) {
                for (IdleBuilder& builder : builders) {
                    if (BuildJob* job = best(
                            jobs, [&](const BuildJob& j) { return reaches(builder, j); },
                            [&](const BuildJob& j) { return jobCost(builder, j); })) {
                        pair(builder, *job);
                    }
                }
            } else {
                for (BuildJob& job : jobs) {
                    if (IdleBuilder* builder = best(
                            builders, [&](const IdleBuilder& b) { return reaches(b, job); },
                            [&](const IdleBuilder& b) { return jobCost(b, job); })) {
                        pair(*builder, job);
                    }
                }
            }
        }

    }

    void World::updateBuilderAssignment() {
        const auto walkArea = [this](TilePos tile) {
            return m_terrain.containsTile(tile.x, tile.y)
                       ? m_passability.walkConnectAt(tile.x, tile.y, Passability::Walk)
                       : kNoArea;
        };
        // A unit left on a tile it cannot walk (a digger that gave up stands on its Digged tile) routes off
        // it (unit_walk.cpp planRoute), so it reaches what its first walkable neighbour reaches.
        const auto standArea = [&](TilePos tile) {
            AreaId area = walkArea(tile);
            for (std::uint8_t d = 0; area == kNoArea && d < kDirectionCount; ++d) {
                area = walkArea(neighbour(tile, static_cast<Direction>(d)));
            }
            return area;
        };
        // A3: no job means nothing to do; skip the unit scan.
        const auto isRepairJob = [](const House& house) {
            return house.buildState == BuildState::Done && house.repair && house.damage > 0;
        };
        const auto anySite = [&] {
            bool found = false;
            m_houses.forEachAlive([&](EntityId<House>, const House& house) {
                found = found || house.buildState != BuildState::Done || isRepairJob(house);
            });
            return found;
        };
        if (m_housePlans.size() == 0 && m_fieldPlans.size() == 0 && !anySite()) {
            return;
        }
        // A3: count the idle builders first; a tick without one does nothing more. The same scan counts each
        // site's hitting builders (A4, A7) and marks the Fenced sites a builder digs or walks out of (gap 3).
        std::vector<IdleBuilder> idle;
        std::vector<std::uint32_t> siteBuilders(m_houses.slotCount(), 0);
        std::vector<bool> digging(m_houses.slotCount(), false);
        m_units.forEachAlive([&](EntityId<Unit> id, Unit& unit) {
            // I2, I8: a hungry free builder with an inn to go to eats first; with none it works on.
            if (isFreeBuilder(unit) && isStanding(unit) && !sendToEat(id, unit)) {
                const TilePos tile =
                    unit.insideHouse ? TilePos{.x = unit.next.x, .y = unit.next.y + 1} : unit.next;
                idle.push_back({.id = id, .hand = unit.owner, .tile = tile, .area = standArea(tile)});
            }
            const auto* task = std::get_if<BuildTask>(&unit.task);
            if (task != nullptr && !task->site.empty() && task->site.slot < siteBuilders.size()) {
                siteBuilders[task->site.slot] += task->phase >= BuildPhase::Approach ? 1 : 0;
                digging[task->site.slot] = digging[task->site.slot] || task->phase < BuildPhase::Approach;
            }
        });
        if (idle.empty()) {
            return;
        }
        // A7: a plan takes one builder, so only Open plans are jobs (A8).
        const auto houseJobs = [&](std::uint8_t hand) {
            std::vector<BuildJob> jobs;
            m_housePlans.forEachAlive([&](EntityId<HousePlan> id, const HousePlan& plan) {
                if (plan.hand == hand && plan.builder.empty()) {
                    // A5: the entrance tile, as updateBuild walks to it.
                    const data::FootprintTile entrance =
                        data::entranceTile(m_houseTypes.types[plan.type], plan.x, plan.y);
                    const TilePos tile{.x = entrance.x, .y = entrance.y};
                    jobs.push_back({.housePlan = id, .fieldPlan = {}, .tile = tile, .area = walkArea(tile)});
                }
            });
            return jobs;
        };
        const auto fieldJobs = [&](std::uint8_t hand, PlanKind kind) {
            std::vector<BuildJob> jobs;
            m_fieldPlans.forEachAlive([&](EntityId<FieldPlan> id, const FieldPlan& plan) {
                if (plan.hand == hand && plan.kind == kind && plan.builder.empty()) {
                    jobs.push_back(
                        {.housePlan = {}, .fieldPlan = id, .tile = plan.tile, .area = walkArea(plan.tile)});
                }
            });
            return jobs;
        };
        // A5, A7, A8 (S17): a Wood or Stone site with a ware of its phase or a band started gives a job per
        // free builder place, costed to its position; an ownerless Fenced site gives one, reached at the
        // tile it resumes at (gap 3).
        const auto siteJobs = [&](std::uint8_t hand) {
            std::vector<BuildJob> jobs;
            m_houses.forEachAlive([&](EntityId<House> id, const House& site) {
                const TilePos position{.x = site.x, .y = site.y};
                if (site.owner != hand || site.buildState == BuildState::Done) {
                    return;
                }
                if (site.buildState == BuildState::Fenced) {
                    const std::optional<DigStep> step =
                        digging[id.slot] ? std::nullopt : firstUndugStep(site);
                    if (step) {
                        jobs.push_back({.tile = position, .area = walkArea(step->tile), .site = id});
                    }
                    return;
                }
                const std::size_t slot = site.buildState == BuildState::Wood ? 0 : 1;
                const std::uint32_t cap = m_houseTypes.types[site.type].maxBuilders;
                if (site.wareIn[slot] == 0 && site.progress % kProgressPerWare == 0) {
                    return;
                }
                const data::FootprintTile entrance =
                    data::entranceTile(m_houseTypes.types[site.type], site.x, site.y);
                const BuildJob job{.tile = position,
                                   .area = walkArea(TilePos{.x = entrance.x, .y = entrance.y + 1}),
                                   .site = id,
                                   .siteBuilders = &siteBuilders[id.slot]};
                for (std::uint32_t free = siteBuilders[id.slot]; free < cap; ++free) {
                    jobs.push_back(job);
                }
            });
            return jobs;
        };
        // R1, A4, A5, A7, A8: a damaged Done house with its repair flag on gives a job per free builder
        // place, costed and reached as a Wood or Stone site.
        const auto repairJobs = [&](std::uint8_t hand) {
            std::vector<BuildJob> jobs;
            m_houses.forEachAlive([&](EntityId<House> id, const House& house) {
                if (house.owner != hand || !isRepairJob(house)) {
                    return;
                }
                const data::FootprintTile entrance =
                    data::entranceTile(m_houseTypes.types[house.type], house.x, house.y);
                const BuildJob job{.tile = TilePos{.x = house.x, .y = house.y},
                                   .area = walkArea(TilePos{.x = entrance.x, .y = entrance.y + 1}),
                                   .site = id,
                                   .siteBuilders = &siteBuilders[id.slot]};
                for (std::uint32_t free = siteBuilders[id.slot];
                     free < m_houseTypes.types[house.type].maxBuilders; ++free) {
                    jobs.push_back(job);
                }
            });
            return jobs;
        };
        const auto assign = [&](const IdleBuilder& builder, const BuildJob& job) {
            [[maybe_unused]] const bool linked = !job.site.empty() ? assignBuilder(builder.id, job.site)
                                                 : job.housePlan.empty()
                                                     ? assignBuilder(builder.id, job.fieldPlan)
                                                     : assignBuilder(builder.id, job.housePlan);
            assert(linked && "build_assign: a free builder of the hand failed to take an open job");
            if (job.siteBuilders != nullptr) {
                ++siteBuilders[job.site.slot];
            }
        };

        for (std::uint8_t hand = 0; hand < kMaxPlayers; ++hand) {
            std::vector<IdleBuilder> builders;
            std::ranges::copy_if(idle, std::back_inserter(builders),
                                 [hand](const IdleBuilder& b) { return b.hand == hand; });
            const auto anyFree = [&builders] {
                return std::ranges::any_of(builders, [](const IdleBuilder& b) { return !b.taken; });
            };
            // A2 (#34): each tier is matched in full, with the builders still free, before the next.
            if (anyFree()) {
                std::vector<BuildJob> jobs = repairJobs(hand);
                matchTier(builders, jobs, assign);
            }
            if (anyFree()) {
                std::vector<BuildJob> jobs = houseJobs(hand);
                matchTier(builders, jobs, assign);
            }
            if (anyFree()) {
                std::vector<BuildJob> jobs = siteJobs(hand);
                matchTier(builders, jobs, assign);
            }
            for (const PlanKind kind : {PlanKind::Road, PlanKind::Corn, PlanKind::Wine}) {
                if (anyFree()) {
                    std::vector<BuildJob> jobs = fieldJobs(hand, kind);
                    matchTier(builders, jobs, assign);
                }
            }
        }
    }

}
