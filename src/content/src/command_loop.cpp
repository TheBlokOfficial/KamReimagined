#include <kr/content/command_loop.hpp>
#include <kr/sim/command_codec.hpp>

namespace kr::content {

    void startCommandLoop(sim::World& world, const CommandSource& controllers) {
        if (controllers) {
            controllers(world);
        }
    }

    void runCommandTick(sim::World& world, const CommandTick& sources) {
        if (sources.preTick) {
            sources.preTick(world);
        }
        if (sources.log != nullptr) {
            appendCommandLog(world, *sources.log);
        }
        world.tick();
        if (sources.observe) {
            sources.observe(world);
        }
        if (sources.controllers) {
            sources.controllers(world);
        }
    }

    bool enqueueLoggedCommands(sim::World& world, std::span<const CommandLogEntry> log, std::size_t& cursor) {
        for (; cursor < log.size() && log[cursor].tick <= world.tickCount(); ++cursor) {
            if (log[cursor].tick < world.tickCount()) {
                continue;
            }
            const auto commands = sim::decodeCommands(log[cursor].commands);
            if (!commands) {
                return false;
            }
            for (const sim::IssuedCommand& issued : *commands) {
                world.enqueue(issued.hand, issued.command);
            }
        }
        return true;
    }

}
