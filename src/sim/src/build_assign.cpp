#include <kr/data/house_footprint.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <iterator>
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

        // Exactly one of the two plan ids is set.
        struct BuildJob {
            EntityId<HousePlan> housePlan;
            EntityId<FieldPlan> fieldPlan;
            TilePos tile;
            AreaId area = kNoArea;
            bool taken = false;
        };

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
                            [&](const BuildJob& j) { return jobCost(builder.tile, j.tile); })) {
                        pair(builder, *job);
                    }
                }
            } else {
                for (BuildJob& job : jobs) {
                    if (IdleBuilder* builder = best(
                            builders, [&](const IdleBuilder& b) { return reaches(b, job); },
                            [&](const IdleBuilder& b) { return jobCost(b.tile, job.tile); })) {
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
        // A3: no job means nothing to do; skip the unit scan. Sites and repairs (G2-9, G2-10) must widen
        // this.
        if (m_housePlans.size() == 0 && m_fieldPlans.size() == 0) {
            return;
        }
        // A3: count the idle builders first; a tick without one does nothing more.
        std::vector<IdleBuilder> idle;
        m_units.forEachAlive([&](EntityId<Unit> id, const Unit& unit) {
            if (isFreeBuilder(unit) && isStanding(unit)) {
                const TilePos tile =
                    unit.insideHouse ? TilePos{.x = unit.next.x, .y = unit.next.y + 1} : unit.next;
                idle.push_back({.id = id, .hand = unit.owner, .tile = tile, .area = walkArea(tile)});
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
        const auto assign = [this](const IdleBuilder& builder, const BuildJob& job) {
            [[maybe_unused]] const bool linked = job.housePlan.empty()
                                                     ? assignBuilder(builder.id, job.fieldPlan)
                                                     : assignBuilder(builder.id, job.housePlan);
            assert(linked && "build_assign: a free builder of the hand failed to take an Open plan");
        };

        for (std::uint8_t hand = 0; hand < kMaxPlayers; ++hand) {
            std::vector<IdleBuilder> builders;
            std::ranges::copy_if(idle, std::back_inserter(builders),
                                 [hand](const IdleBuilder& b) { return b.hand == hand; });
            const auto anyFree = [&builders] {
                return std::ranges::any_of(builders, [](const IdleBuilder& b) { return !b.taken; });
            };
            // A2 (#34): each tier is matched in full, with the builders still free, before the next.
            // Repairs come first; they arrive with G2-10.
            if (anyFree()) {
                std::vector<BuildJob> jobs = houseJobs(hand);
                matchTier(builders, jobs, assign);
            }
            // House sites come here, with +500 per builder already on the site (A4) and the type's
            // maxBuilders (A7); they arrive with G2-9.
            for (const PlanKind kind : {PlanKind::Road, PlanKind::Corn, PlanKind::Wine}) {
                if (anyFree()) {
                    std::vector<BuildJob> jobs = fieldJobs(hand, kind);
                    matchTier(builders, jobs, assign);
                }
            }
        }
    }

}
