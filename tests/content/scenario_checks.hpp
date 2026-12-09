#pragma once

#include <kr/content/scenario_file.hpp>
#include <kr/sim/direction.hpp>
#include <kr/sim/entity_id.hpp>
#include <kr/sim/house.hpp>
#include <kr/sim/occupancy.hpp>
#include <kr/sim/passability.hpp>
#include <kr/sim/unit.hpp>
#include <kr/sim/world.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

// The checks every scenario file passes without an `expect` entry (docs/design/scenario-tests.md E8): the
// per-tick ones, terrain, stall and occupancy. The hash checks (replay, save and load) are in
// scenario_files_test.cpp because they need whole runs.
namespace kr::content::testing {

    // A walker that has not changed tile, next tile or step for more than this many ticks has stalled. 100
    // ticks (10 s) is about twice the longest wait measured in a legitimate crowd (the nine swordsmen of
    // march_obstacle queue before the one-tile pass and wait 46-60 ticks at most); a unit stuck for good
    // exceeds any limit.
    inline constexpr std::uint32_t kDefaultStallTicks = 100;

    // Hashes are compared every this many ticks.
    inline constexpr std::uint32_t kHashEvery = 10;

    // Failures beyond this many per check are only counted, so one bad scenario does not flood the report.
    inline constexpr std::size_t kMaxReported = 5;

    // Watches the living units of a world run tick by tick: call observe() at tick 0 and after every
    // World::tick(). Each failure names the check, the tick and the unit.
    class UnitWatch {
    public:
        explicit UnitWatch(const ScenarioChecks& checks)
            : m_stallOn(checks.stall), m_stallTicks(checks.stallTicks.value_or(kDefaultStallTicks)),
              m_maxStalls(checks.maxStalls) {}

        [[nodiscard]] bool stallOn() const noexcept { return m_stallOn; }
        [[nodiscard]] std::uint32_t stallTicks() const noexcept { return m_stallTicks; }

        void observe(const sim::World& world) {
            const std::uint32_t tick = world.tickCount();
            const std::uint32_t slots = world.units().slotCount();
            if (m_walk.size() < slots) {
                m_walk.resize(slots);
                m_terrainReported.resize(slots, false);
            }
            world.units().forEachAlive([&](sim::EntityId<sim::Unit> id, const sim::Unit& unit) {
                if (sim::isDeadOrDying(unit)) {
                    return;
                }
                checkTerrain(world, tick, id, unit);
                if (m_stallOn || m_maxStalls) {
                    checkStall(world, tick, id, unit);
                }
            });
            checkOccupancy(world, tick);
        }

        [[nodiscard]] const std::vector<std::string>& terrainFailures() const noexcept { return m_terrain; }
        [[nodiscard]] const std::vector<std::string>& stallFailures() const noexcept { return m_stall; }
        [[nodiscard]] const std::vector<std::string>& occupancyFailures() const noexcept {
            return m_occupancy;
        }

        // The `maxStalls` bound, once the run is over: one line when more episodes were counted than allowed.
        [[nodiscard]] std::vector<std::string> stallCountFailures() const {
            if (!m_maxStalls || m_episodes <= m_maxStalls->count) {
                return {};
            }
            return {"stall count: " + std::to_string(m_episodes) + " stand episodes of at least " +
                    std::to_string(m_maxStalls->ticks) + " ticks, at most " +
                    std::to_string(m_maxStalls->count) + " allowed"};
        }

    private:
        // What a walker looked like the last tick; `ticks` counts the ticks it looked the same.
        struct WalkState {
            sim::EntityId<sim::Unit> id;
            sim::TilePos tile;
            sim::TilePos next;
            std::uint16_t step = 0;
            std::uint32_t ticks = 0;
        };

        static std::string unitText(const sim::World& world, sim::EntityId<sim::Unit> id,
                                    const sim::Unit& unit) {
            return "unit #" + std::to_string(id.slot) + " (" +
                   world.unitDefinitions().types.types[static_cast<std::size_t>(unit.type)].key + ") at (" +
                   std::to_string(unit.tile.x) + "," + std::to_string(unit.tile.y) + ")";
        }

        static void report(std::vector<std::string>& out, std::string text) {
            if (out.size() < kMaxReported) {
                out.push_back(std::move(text));
            } else if (out.size() == kMaxReported) {
                out.emplace_back("more failures of this check are not listed");
            }
        }

        // The door step (economy-house-go-in-out.md Q1): a unit stepping in or out of a house, and one
        // inside it, is on that house's entrance tile, which is a house cell. Any house, not only the
        // home: carriers enter stores and targets, and leaveHouse clears insideOf as the step out starts.
        static bool onOwnEntrance(const sim::World& world, const sim::Unit& unit) {
            if (!unit.isStepping() && !unit.insideHouse) {
                return false;
            }
            bool found = false;
            world.houses().forEach([&](sim::EntityId<sim::House>, const sim::House& house) {
                const sim::TilePos entrance{house.x + world.houseTypes().types[house.type].entranceOffsetX(),
                                            house.y};
                found = found || unit.tile == entrance || unit.next == entrance;
            });
            return found;
        }

        // S5-S9: a builder digs standing on the site's locked footprint and then steps off it.
        static bool onOwnDig(const sim::Unit& unit) {
            const auto* task = std::get_if<sim::BuildTask>(&unit.task);
            return task != nullptr &&
                   (task->phase == sim::BuildPhase::Dig || task->phase == sim::BuildPhase::WalkOut);
        }

        void checkTerrain(const sim::World& world, std::uint32_t tick, sim::EntityId<sim::Unit> id,
                          const sim::Unit& unit) {
            // Once per unit: a unit that stands on a bad tile does so for many ticks.
            if (m_terrainReported[id.slot] || onOwnEntrance(world, unit) || onOwnDig(unit)) {
                return;
            }
            // World::passabilityOf is private; this is its definition.
            const auto passability = static_cast<sim::Passability>(
                world.unitDefinitions().types.types[static_cast<std::size_t>(unit.type)].passability);
            if (!world.passability().passable(unit.tile.x, unit.tile.y, passability)) {
                m_terrainReported[id.slot] = true;
                report(m_terrain, "terrain at tick " + std::to_string(tick) + ": " +
                                      unitText(world, id, unit) + " stands on a tile it cannot pass");
            }
        }

        void checkStall(const sim::World& world, std::uint32_t tick, sim::EntityId<sim::Unit> id,
                        const sim::Unit& unit) {
            WalkState& state = m_walk[id.slot];
            if (!std::holds_alternative<sim::WalkAction>(unit.action)) {
                state = {};
                return;
            }
            if (state.id == id && state.tile == unit.tile && state.next == unit.next &&
                state.step == unit.step) {
                ++state.ticks;
                if (m_maxStalls && state.ticks == m_maxStalls->ticks) {
                    ++m_episodes;
                }
                // Reported once, when the threshold is first passed.
                if (m_stallOn && state.ticks == m_stallTicks + 1) {
                    report(m_stall, "stall at tick " + std::to_string(tick) + ": " +
                                        unitText(world, id, unit) + " has not stepped for " +
                                        std::to_string(state.ticks) + " ticks (limit " +
                                        std::to_string(m_stallTicks) + ")");
                }
                return;
            }
            state = {id, unit.tile, unit.next, unit.step, 0};
        }

        // The world's tile and vertex grids equal a rebuild from its units after every tick, not only on the
        // world's own debug check ticks (F-164: a vertex entered twice leaks and blocks the other diagonal
        // for good). Reported once, from the first tick they differ.
        void checkOccupancy(const sim::World& world, std::uint32_t tick) {
            if (m_occupancyReported) {
                return;
            }
            const std::int32_t width = world.terrain().width();
            const std::int32_t height = world.terrain().height();
            sim::UnitOccupancy tiles(width, height);
            sim::VertexOccupancy vertices(width, height);
            const bool valid = tiles.rebuild(world.units()) && vertices.rebuild(world.units());
            if (!valid || tiles != world.occupancy() || vertices != world.vertexOccupancy()) {
                m_occupancyReported = true;
                report(m_occupancy,
                       "occupancy at tick " + std::to_string(tick) +
                           ": the world's tile or vertex grid differs from a rebuild from its units");
            }
        }

        bool m_stallOn = true;
        bool m_occupancyReported = false;
        std::uint32_t m_stallTicks = kDefaultStallTicks;
        std::optional<ScenarioMaxStalls> m_maxStalls;
        std::uint32_t m_episodes = 0;
        std::vector<WalkState> m_walk;       // by unit slot
        std::vector<bool> m_terrainReported; // by unit slot
        std::vector<std::string> m_terrain;
        std::vector<std::string> m_stall;
        std::vector<std::string> m_occupancy;
    };

}
