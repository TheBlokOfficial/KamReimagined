#pragma once

#include <kr/sim/world.hpp>

#include <string>

namespace kr::game {

    // What the session needs of a scripted match: orders issued before a tick, expectations observed around
    // it. The session knows no scenario format; the implementation behind this lives with the loader.
    class ScenarioDriver {
    public:
        virtual ~ScenarioDriver() = default;

        // Once, before the first tick (tick 0 observation).
        virtual void start(const sim::World& world) = 0;
        // Before each tick: issues the orders due at the world's current tick.
        virtual void beforeTick(sim::World& world) = 0;
        // After each World::tick().
        virtual void afterTick(const sim::World& world) = 0;
        // Short verdict, e.g. "expectations passed"; empty until all expectations are decided.
        [[nodiscard]] virtual const std::string& verdict() const noexcept = 0;
    };

}
