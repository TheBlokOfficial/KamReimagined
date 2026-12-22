#include "command_visit.hpp"
#include "condition_visit.hpp"
#include "ware_slot.hpp"
#include "world_internal.hpp"

#include <kr/core/archive.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/sim/entity_id.hpp>
#include <kr/sim/pool.hpp>
#include <kr/sim/projectile.hpp>
#include <kr/sim/unit.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_save.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <utility>
#include <variant>

namespace kr::sim {

    std::vector<std::byte> saveWorld(const World& world) {
        core::BinaryWriter writer;
        writer.writeHeader(kWorldSaveMagic, kWorldSaveVersion);
        core::SaveArchive archive(writer);
        World::visit(archive, world);
        return writer.takeBuffer();
    }

    core::ReadError loadWorld(std::span<const std::byte> bytes, World& world) {
        core::BinaryReader reader(bytes);
        // readHeader() accepts every version up to the given one; older ones have no loader yet.
        if (reader.readHeader(kWorldSaveMagic, kWorldSaveVersion) != kWorldSaveVersion) {
            reader.fail(core::ReadError::UnsupportedVersion);
            return reader.error();
        }
        // World::visit commits as soon as the world itself loads; trailing bytes are found only after that,
        // so it loads into a world that keeps `world`'s definitions (and none of its terrain or pools).
        World loaded(Terrain(1, 1), world.seed(), world.houseTypes(), world.unitDefinitions(),
                     world.passabilityRules(), world.treeRules(), world.houseEconomy(), world.fieldStages(),
                     world.wares(), world.marketRatios(), world.wareDistribution());
        core::LoadArchive archive(reader);
        World::visit(archive, loaded);
        if (reader.ok() && reader.remaining() != 0) {
            reader.fail(core::ReadError::InvalidValue);
        }
        if (reader.ok()) {
            world = std::move(loaded);
        }
        return reader.error();
    }

    namespace {

        template <std::size_t I, class Variant>
        void visitAlternative(core::SchemaArchive& archive, Variant Unit::* member) {
            using Alternative = std::variant_alternative_t<I, Variant>;
            // An alternative with an empty visit names itself, so that reordering those changes the layout.
            if constexpr (requires { Alternative::kSchemaName; }) {
                archive.marker(Alternative::kSchemaName);
            }
            Unit unit;
            (unit.*member).template emplace<I>();
            Unit::visit(archive, std::as_const(unit));
        }

        template <class Variant, std::size_t... I>
        void visitAlternatives(core::SchemaArchive& archive, Variant Unit::* member,
                               std::index_sequence<I...> /*all*/) {
            (visitAlternative<I>(archive, member), ...);
        }

        template <std::size_t... I>
        void visitCommandAlternatives(core::SchemaArchive& archive, std::index_sequence<I...> /*all*/) {
            const auto visitOne = [&archive]<std::size_t Index>() {
                IssuedCommand issued;
                issued.command.emplace<Index>();
                visitIssuedCommand(archive, std::as_const(issued));
            };
            (visitOne.template operator()<I>(), ...);
        }

        // An event per action alternative, with a condition node and a log entry an unrun world lacks.
        template <std::size_t... I>
        void visitEventActionAlternatives(core::SchemaArchive& archive, std::index_sequence<I...> /*all*/) {
            const auto visitOne = [&archive]<std::size_t Index>() {
                archive.marker(std::variant_alternative_t<Index, EventAction>::kSchemaName);
                EventState state;
                MissionEvent& event = state.events.emplace_back();
                event.when.emplace_back();
                event.actions.emplace_back().template emplace<Index>();
                state.logs[0].emplace_back();
                EventState::visit(archive, std::as_const(state));
            };
            (visitOne.template operator()<I>(), ...);
        }

        // Far above what players queue between two ticks; bounds what a corrupt count can allocate.
        constexpr std::uint32_t kMaxPendingCommands = 65536;

        // The bits of the house types a World::m_houseUnlocked row can hold.
        std::uint32_t houseTypeBits(const data::HouseTypeTable& types) noexcept {
            const std::size_t count = std::min(types.types.size(), kMaxLockableHouseTypes);
            return count == kMaxLockableHouseTypes ? ~0U : (1U << count) - 1U;
        }

        template <class Ar, class G> void visitGoal(Ar& ar, G& goal) {
            ar.value(goal.kind);
            visitConditionNodes(ar, goal.nodes);
        }

        // Precondition: sample < chart.size().
        template <class Ar, class Chart> void visitChartSample(Ar& ar, Chart& chart, std::size_t sample) {
            ar.value(chart.army[sample]);
            ar.value(chart.citizens[sample]);
            ar.value(chart.houses[sample]);
            for (std::size_t ware = 0; ware < kWareCount; ++ware) {
                ar.value(chart.wares[sample * kWareCount + ware]);
            }
        }

    }

    std::uint64_t worldSchemaFingerprint(const World& world) {
        core::StateHasher hasher;
        core::SchemaArchive archive(hasher);
        World::visit(archive, world);
        // What `world` holds of the unit action and task alternatives, free slots and the like depends on
        // how far the simulation ran, so the layout of those is fingerprinted from fixed states instead.
        visitAlternatives(archive, &Unit::action,
                          std::make_index_sequence<std::variant_size_v<UnitAction>>{});
        visitAlternatives(archive, &Unit::task, std::make_index_sequence<std::variant_size_v<UnitTask>>{});
        // Likewise the queued commands: an empty queue shows only its count.
        visitCommandAlternatives(archive, std::make_index_sequence<std::variant_size_v<Command>>{});
        visitEventActionAlternatives(archive, std::make_index_sequence<std::variant_size_v<EventAction>>{});
        Pool<Unit> units(2);
        const EntityId<Unit> freed = units.create(Unit{});
        static_cast<void>(units.create(Unit{}));
        static_cast<void>(units.kill(freed));
        units.sweep();
        Pool<Unit>::visit(archive, std::as_const(units));
        Pool<Projectile> shots(1);
        static_cast<void>(shots.create(Projectile{}));
        Pool<Projectile>::visit(archive, std::as_const(shots));
        // A chart sample, which a world that never ran does not hold.
        HandChart chart;
        chart.army.assign(1, 0);
        chart.citizens.assign(1, 0);
        chart.houses.assign(1, 0);
        chart.wares.assign(kWareCount, 0);
        visitChartSample(archive, std::as_const(chart), 0);
        return archive.fingerprint();
    }

    template <class Ar, class Self> void World::visitFields(Ar& ar, Self& self) {
        ar.marker("world");
        ar.value(self.m_tick);
        ar.value(self.m_seed);
        // L14: a load resumes the pass schedule of the uninterrupted run. Writes since the last tick() make
        // the pass due once finishSetup() takes them in; a loaded world has none to take in, so it gets the
        // mark from the save.
        bool logisticsDirty = self.m_logisticsDirty || !self.m_terrainState.pending().empty();
        ar.value(logisticsDirty);
        if constexpr (Ar::kLoading) {
            self.m_logisticsDirty = logisticsDirty;
        }
        for (auto& controller : self.m_handControllers) {
            ar.value(controller);
            ar.check(controller <= HandController::Ai);
        }
        for (std::uint32_t hand = 0; hand < kMaxPlayers; ++hand) {
            auto& enemies = self.m_enemies[hand];
            ar.value(enemies);
            // A hand is never its own enemy, and there are no hands past kMaxPlayers.
            ar.check((enemies & ~kAllHands) == 0 && ((enemies >> hand) & 1U) == 0);
        }
        const std::uint32_t houseTypeMask = houseTypeBits(self.m_houseTypes);
        for (std::uint32_t hand = 0; hand < kMaxPlayers; ++hand) {
            auto& unlocked = self.m_houseUnlocked[hand];
            ar.value(unlocked);
            ar.check((unlocked & ~houseTypeMask) == 0);
            for (auto& mode : self.m_houseLocks[hand]) {
                ar.value(mode);
                ar.check(mode <= HouseLock::Granted);
            }
            // ADR-0026: only known types, and no rule for a type past the table.
            for (std::uint32_t when = 0; when < kMaxLockableHouseTypes; ++when) {
                auto& rules = self.m_unlockRules[hand][when];
                ar.value(rules.granted);
                ar.value(rules.toDefault);
                const std::uint32_t allowed = ((houseTypeMask >> when) & 1U) != 0 ? houseTypeMask : 0U;
                ar.check(((rules.granted | rules.toDefault) & ~allowed) == 0);
            }
            auto& unitLocks = self.m_unitLocks[hand];
            ar.value(unitLocks);
            const std::size_t unitTypes = self.m_unitDefinitions.types.types.size();
            ar.check(unitTypes >= kMaxLockableUnitTypes || (unitLocks >> unitTypes) == 0);
            ar.value(self.m_townHallMilitiaLocks[hand]);
            auto& tradeLocks = self.m_tradeLocks[hand];
            ar.value(tradeLocks);
            ar.check((tradeLocks >> kWareCount) == 0);
        }
        for (auto& choices : self.m_unitChoices) {
            for (std::size_t chooser = 0; chooser < kUnitChooserCount; ++chooser) {
                ar.value(choices[chooser]);
                ar.check(self.isUnitChoice(static_cast<UnitChooser>(chooser), choices[chooser]));
            }
        }
        // R1: all 16 values per hand, those past the table included (always 0).
        for (auto& values : self.m_distribution) {
            for (auto& row : values) {
                for (auto& value : row) {
                    ar.value(value);
                    ar.check(value <= data::kMaxDistribution);
                }
            }
        }
        // Sized by the type tables; a save of other data does not load.
        auto houseTypeCount = static_cast<std::uint32_t>(self.m_houseTypes.types.size());
        auto unitTypeCount = static_cast<std::uint32_t>(self.m_unitDefinitions.types.types.size());
        ar.count(houseTypeCount, houseTypeCount);
        ar.count(unitTypeCount, unitTypeCount);
        ar.check(houseTypeCount == self.m_houseTypes.types.size() &&
                 unitTypeCount == self.m_unitDefinitions.types.types.size());
        if (!ar.ok()) {
            return;
        }
        for (auto& stats : self.m_handStats) {
            HandStats::visit(ar, stats);
        }
        ar.marker("charts");
        ar.value(self.m_chartPeriod);
        ar.count(self.m_chartSampleCount, kMaxChartSamples);
        // One sample on tick 1 and one per period after it; no period, no samples.
        ar.check(self.m_chartPeriod == 0 ? self.m_chartSampleCount == 0
                                         : self.m_chartSampleCount <= self.m_tick / self.m_chartPeriod + 1);
        for (std::uint32_t hand = 0; hand < kMaxPlayers && ar.ok(); ++hand) {
            auto& chart = self.m_charts[hand];
            const std::uint32_t count = self.m_chartSampleCount;
            bool charted = count > 0 && chart.size() == count;
            ar.value(charted);
            ar.check(!charted || count > 0);
            if constexpr (Ar::kLoading) {
                if (!ar.ok()) {
                    break;
                }
                const std::size_t samples = charted ? count : 0;
                chart.army.assign(samples, 0);
                chart.citizens.assign(samples, 0);
                chart.houses.assign(samples, 0);
                chart.wares.assign(samples * kWareCount, 0);
            }
            if (!charted) {
                continue;
            }
            // History is append-only and each sample was hashed when it was the newest, so the hash takes
            // only that one and stays O(1) in the match length (G6 F7).
            const std::uint32_t first = std::is_same_v<Ar, core::HashArchive> ? count - 1 : 0;
            for (std::uint32_t sample = first; sample < count && ar.ok(); ++sample) {
                visitChartSample(ar, chart, sample);
            }
        }
        ar.marker("goals");
        for (std::uint32_t hand = 0; hand < kMaxPlayers && ar.ok(); ++hand) {
            auto& outcome = self.m_outcomes[hand];
            ar.value(outcome);
            ar.check(outcome <= HandOutcome::Lost);
            auto& goals = self.m_goals[hand];
            auto goalCount = static_cast<std::uint32_t>(goals.size());
            ar.count(goalCount, kMaxGoalsPerHand);
            if constexpr (Ar::kLoading) {
                if (ar.ok()) {
                    goals.resize(goalCount);
                }
            }
            for (auto& goal : goals) {
                visitGoal(ar, goal);
                // Judged without further checks, so a load takes only trees setGoals would take.
                ar.check(isValidGoal(goal, houseTypeCount, unitTypeCount));
                if (!ar.ok()) {
                    break;
                }
            }
        }
        ar.value(self.m_absentHands);
        ar.check((self.m_absentHands & ~kAllHands) == 0);
        // Only a human hand can be absent, as HandAbsent leaves an AI hand alone.
        for (std::uint32_t hand = 0; hand < kMaxPlayers; ++hand) {
            ar.check(((self.m_absentHands >> hand) & 1U) == 0 ||
                     self.m_handControllers[hand] == HandController::Human);
        }
        if (!ar.ok()) {
            return;
        }
        EventState::visit(ar, self.m_missionEvents);
        if constexpr (Ar::kLoading) {
            // Fired and run without further checks, so a load takes only lists setMissionEvents would take.
            ar.check(self.m_missionEvents.isValid(houseTypeCount, unitTypeCount, self.m_tick));
        }
        if (!ar.ok()) {
            return;
        }
        Terrain::visit(ar, self.m_terrainState.archiveTerrain());
        if (!ar.ok()) {
            return;
        }
        JamMeter::visit(ar, self.m_jam);
        ar.check(self.m_jam.size() == self.terrain().locks().size());
        if (!ar.ok()) {
            return;
        }
        ar.marker("trees");
        const auto tiles = static_cast<std::uint32_t>(self.terrain().objects().size());
        auto treeCount = static_cast<std::uint32_t>(self.m_trees.size());
        ar.count(treeCount, tiles);
        if constexpr (Ar::kLoading) {
            if (ar.ok()) {
                self.m_trees.resize(treeCount);
            }
        }
        for (std::size_t i = 0; i < self.m_trees.size() && ar.ok(); ++i) {
            auto& tree = self.m_trees[i];
            ar.value(tree.tile);
            ar.value(tree.age);
            // Strictly ascending tiles on the map: the growth wheel and the lookups rely on it.
            ar.check(tree.tile < tiles && (i == 0 || self.m_trees[i - 1].tile < tree.tile));
        }
        auto fallingCount = static_cast<std::uint32_t>(self.m_fallingTrees.size());
        ar.count(fallingCount, tiles);
        if constexpr (Ar::kLoading) {
            if (ar.ok()) {
                self.m_fallingTrees.resize(fallingCount);
            }
        }
        for (auto& falling : self.m_fallingTrees) {
            ar.value(falling.tile);
            ar.value(falling.dueTick);
            ar.value(falling.stump);
            ar.check(falling.tile < tiles);
        }
        ar.marker("fields");
        auto fieldCount = static_cast<std::uint32_t>(self.m_fields.size());
        ar.count(fieldCount, tiles);
        if constexpr (Ar::kLoading) {
            if (ar.ok()) {
                self.m_fields.resize(fieldCount);
            }
        }
        for (std::size_t i = 0; i < self.m_fields.size() && ar.ok(); ++i) {
            auto& field = self.m_fields[i];
            ar.value(field.tile);
            ar.value(field.kind);
            ar.value(field.age);
            ar.value(field.stubble);
            // The terrain (objects, locks) is loaded already.
            ar.check(self.fieldAllowed(field) && (i == 0 || self.m_fields[i - 1].tile < field.tile));
        }
        if (!ar.ok()) {
            return;
        }
        Pool<House>::visit(ar, self.m_houses);
        if constexpr (Ar::kLoading) {
            if (ar.ok()) {
                ar.check(housesMatchTerrain(self.terrain(), self.m_houses, self.m_houseTypes,
                                            self.m_houseEconomy));
            }
        }
        if (!ar.ok()) {
            return;
        }
        Pool<Unit>::visit(ar, self.m_units);
        Pool<Group>::visit(ar, self.m_groups);
        if constexpr (Ar::kLoading) {
            if (ar.ok()) {
                ar.check(unitsMatchGroups(self.terrain(), self.m_units, self.m_groups, self.m_houses,
                                          self.m_unitDefinitions));
                // tick - bornTick, a group's age and flag frame, is never negative; checkHunger never sets
                // the timer above the repeat.
                self.m_groups.forEach([&ar, &self](EntityId<Group>, const Group& group) {
                    ar.check(group.bornTick <= self.m_tick);
                    ar.check(group.hungerTimer <= self.m_unitDefinitions.group.hungerRepeat);
                });
                // A walk to a house and a member's attack on one name one of the world's (ADR-0011 pkt
                // 13); tick - lastShotTick and tick - houseAttackTick are never negative (ADR-0011 pkt 6).
                self.m_units.forEach([&ar, &self](EntityId<Unit> id, const Unit& unit) {
                    // The worker link holds both ways (W6), or the unit is a barracks' recruit (B2), and an
                    // inside unit stands.
                    const House* home = self.m_houses.get(unit.home);
                    ar.check(self.homeLinkHolds(id, unit));
                    // destroyHouse puts its inside units out at once (P2) and drops it from those stepping
                    // in, so insideOf names a house; outside it is set only during the entry step, which a
                    // dying unit may not end (finishEntry). A worker inside is inside its home.
                    ar.check(unit.insideOf.empty() || self.m_houses.get(unit.insideOf) != nullptr);
                    ar.check(!unit.insideHouse || (!unit.isStepping() && !unit.insideOf.empty()));
                    ar.check(unit.insideHouse || unit.insideOf.empty() || unit.isStepping() ||
                             isDeadOrDying(unit));
                    // An eater inside is in its inn (I5).
                    const auto* eat = std::get_if<EatTask>(&unit.task);
                    ar.check(!unit.insideHouse || unit.home.empty() || unit.insideOf == unit.home ||
                             (eat != nullptr && unit.insideOf == eat->inn));
                    ar.check(self.eatTaskHolds(id, unit));
                    // The walk-out's stays are inside, its other phases outside or stepping in (I8).
                    const auto* hungry = std::get_if<HungryWalkTask>(&unit.task);
                    ar.check(hungry == nullptr || (hungry->phase == HungryPhase::Stay1 ||
                                                   hungry->phase == HungryPhase::Stay2) == unit.insideHouse);
                    // Entering and resting happen inside (W6, W7), after the step in (Q1 row 4).
                    const auto* goHome = std::get_if<GoHomeTask>(&unit.task);
                    ar.check(goHome == nullptr || goHome->phase < HomePhase::Enter || unit.insideHouse ||
                             (goHome->phase == HomePhase::Enter && unit.isStepping()));
                    // The cycle runs inside, on one of its house's steps (C2); field work also outside (C3).
                    const auto* work = std::get_if<WorkTask>(&unit.task);
                    ar.check(work == nullptr ||
                             (home != nullptr && home->type < self.m_houseEconomy.size() &&
                              (work->phase == WorkPhase::Field
                                   ? unit.insideHouse == work->fieldInside() ||
                                         (work->fieldStep() == FieldStep::Enter && unit.isStepping())
                                   : unit.insideHouse &&
                                         work->step <= self.m_houseEconomy[home->type].houseSteps.size())));
                    // A plan names map tiles, and a planting one a sapling (T2-T5).
                    ar.check(
                        work == nullptr || work->field == FieldAction::None ||
                        (self.terrain().containsTile(work->target.x, work->target.y) &&
                         self.terrain().containsTile(work->stand.x, work->stand.y) &&
                         (work->field != FieldAction::Plant || self.m_treeRules.isSapling(work->sapling))));
                    const auto* walk = std::get_if<WalkAction>(&unit.action);
                    ar.check(walk == nullptr || walk->house.empty() ||
                             self.m_houses.get(walk->house) != nullptr);
                    const auto* order = std::get_if<MemberOrderTask>(&unit.task);
                    ar.check(order == nullptr || order->targetHouse.empty() ||
                             self.m_houses.get(order->targetHouse) != nullptr);
                    ar.check(order == nullptr || order->houseAttackTick <= self.m_tick);
                    ar.check(unit.lastShotTick <= self.m_tick);
                    // tick - startTick is never negative; a pending exchange's 0 included.
                    const auto* die = std::get_if<DieTask>(&unit.task);
                    ar.check(die == nullptr || die->startTick <= self.m_tick);
                    // Only an animal steers, and its action ends once stuckFor passes stuckTicks.
                    const auto* steer = std::get_if<SteerAction>(&unit.action);
                    ar.check(steer == nullptr ||
                             (isAnimal(unit) && steer->stuckFor <= self.m_unitDefinitions.animal.stuckTicks));
                    ar.check(unit.conditionPhase <
                             std::max<std::uint32_t>(self.m_unitDefinitions.types.rules.decayPeriod, 1));
                });
                // A house's worker is a living unit of its owner and of its type's worker type whose home
                // it is (H3, W6);
                // housesMatchTerrain already found the type to have one.
                self.m_houses.forEach([&ar, &self](EntityId<House> id, const House& house) {
                    // The work animation's step, tick - workAnimStart, is never negative.
                    ar.check(house.workAnimStart <= self.m_tick);
                    ar.check(self.schoolMatchesType(house) && house.trainingStart <= self.m_tick);
                    // A barracks' recruits are its living residents inside, each once (B2).
                    ar.check(self.recruitsHold(id, house));
                    // Every held inn slot is its eater's (I5).
                    ar.check(self.innSlotsHold(id, house));
                    // A barracks stores and reserves arms only, as SetHouseAccept and delivery keep it.
                    if (sim::isBarracks(self.m_houseTypes, house)) {
                        for (std::size_t ware = 0; ware < kWareCount; ++ware) {
                            ar.check(isArmsWare(self.m_wares, static_cast<std::uint8_t>(ware)) ||
                                     (house.stock[ware] == 0 && house.reserved[ware] == 0));
                        }
                    }
                    if (house.worker.empty()) {
                        return;
                    }
                    const Unit* worker = self.m_units.get(house.worker);
                    ar.check(self.m_units.isAlive(house.worker) && worker->owner == house.owner &&
                             static_cast<std::size_t>(worker->type) ==
                                 *self.m_houseEconomy[house.type].worker &&
                             worker->home == id);
                });
            }
        }
        if (!ar.ok()) {
            return;
        }
        // After the houses and units, whose slots its source table names; viewers are cleared by visit() and
        // rebuilt by rebuildCaches().
        if constexpr (Ar::kLoading) {
            self.m_fog = FogState(self.terrain().width(), self.terrain().height());
        }
        FogState::visit(ar, self.m_fog);
        ar.check(self.m_fog.houseTypesBelow(self.m_houseTypes.types.size()));
        if (!ar.ok()) {
            return;
        }
        // After the units, so plansMatchWorld checks the builder links from both ends. The tile index is
        // derived, rebuilt by visit().
        ar.marker("plans");
        Pool<HousePlan>::visit(ar, self.m_housePlans);
        Pool<FieldPlan>::visit(ar, self.m_fieldPlans);
        if constexpr (Ar::kLoading) {
            if (ar.ok()) {
                ar.check(self.plansMatchWorld());
                ar.check(self.handStatsHold());
            }
        }
        if (!ar.ok()) {
            return;
        }
        // Before the records, so deliveriesMatchHouses checks each requesting warrior is listed or booked.
        visitIds(ar, self.m_foodDemands, kMaxUnits);
        if constexpr (Ar::kLoading) {
            if (ar.ok()) {
                ar.check(self.foodDemandsHold());
            }
        }
        if (!ar.ok()) {
            return;
        }
        Pool<Delivery>::visit(ar, self.m_deliveries);
        if constexpr (Ar::kLoading) {
            if (ar.ok()) {
                // L21: the houses' reservation counters are exactly what the records hold.
                ar.check(self.deliveriesMatchHouses());
            }
        }
        if (!ar.ok()) {
            return;
        }
        Pool<Projectile>::visit(ar, self.m_projectiles);
        if constexpr (Ar::kLoading) {
            // elapsed = tick - fireTick is never negative.
            self.m_projectiles.forEach([&ar, &self](EntityId<Projectile>, const Projectile& projectile) {
                ar.check(projectile.fireTick <= self.m_tick);
            });
        }
        if (!ar.ok()) {
            return;
        }
        // Raw insertion order: tick() keeps it within a hand, so it is state, and a save is valid at any
        // frame.
        ar.marker("commands");
        auto commandCount = static_cast<std::uint32_t>(self.m_pending.size());
        ar.count(commandCount, kMaxPendingCommands);
        if constexpr (Ar::kLoading) {
            self.m_pending.reserve(commandCount);
            for (std::uint32_t i = 0; i < commandCount && ar.ok(); ++i) {
                IssuedCommand issued;
                visitIssuedCommand(ar, issued);
                self.m_pending.push_back(std::move(issued));
            }
        } else {
            for (const IssuedCommand& issued : self.m_pending) {
                visitIssuedCommand(ar, issued);
            }
        }
    }

    template <class Ar, class Self> void World::visit(Ar& ar, Self& self) {
        if constexpr (Ar::kLoading) {
            // The seed and the movement mode are read with the rest of the state.
            World loaded(Terrain(1, 1), self.m_seed, self.m_houseTypes, self.m_unitDefinitions,
                         self.passabilityRules(), self.m_treeRules, self.m_houseEconomy, self.m_fieldStages,
                         self.m_wares, self.m_marketRatios, self.m_wareDistribution);
            visitFields(ar, loaded);
            if (ar.ok()) {
                loaded.rebuildCaches();
                // A source whose stamp covers tiles its hand never explored is no state the sim produces.
                ar.check(loaded.m_fog.viewersMatchSources(loaded.m_houseTypes));
            }
            if (ar.ok()) {
                loaded.rebuildPlanIndex();
                // Every vertex may differ from what consumers built before the load.
                loaded.m_terrainState.publishAll();
                loaded.m_logisticsEveryTick = self.m_logisticsEveryTick;
                self = std::move(loaded);
            }
        } else {
            visitFields(ar, self);
        }
    }

    template void World::visit<core::SaveArchive, const World>(core::SaveArchive&, const World&);
    template void World::visit<core::LoadArchive, World>(core::LoadArchive&, World&);
    template void World::visit<core::HashArchive, const World>(core::HashArchive&, const World&);
    template void World::visit<core::SchemaArchive, const World>(core::SchemaArchive&, const World&);

    void World::hashState(core::StateHasher& hasher) const noexcept {
        core::HashArchive archive(hasher);
        visit(archive, *this);
    }

}
