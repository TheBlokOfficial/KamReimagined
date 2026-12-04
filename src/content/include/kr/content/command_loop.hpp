#pragma once

#include <kr/content/save_file.hpp>
#include <kr/sim/world.hpp>

#include <cstddef>
#include <functional>
#include <span>
#include <vector>

// The single command loop (ADR-0030 "Single command loop", "Cadence"): the game session, the scenario runs
// and the log replay tick the world through runCommandTick(), so every command source reaches the world, the
// command log and the next tick the same way.
namespace kr::content {

    // Something that queues commands into the world (World::enqueue): the scenario script, the player, a
    // controller. An empty one queues nothing.
    using CommandSource = std::function<void(sim::World&)>;

    // The sources around one tick; every member may be empty.
    struct CommandTick {
        // Queues the tick's commands before the log takes them: scripted orders, the player, the editor.
        CommandSource preTick;
        // Gets the entry of the tick (appendCommandLog()); null keeps no log.
        std::vector<CommandLogEntry>* log = nullptr;
        // Reads the world right after World::tick(), before the controllers queue anything (the evaluator,
        // the state hash the replay compares).
        CommandSource observe;
        // Queue commands for the next tick, after reading the ticked world. They wait in the world's
        // pending queue, which the world save holds, so a save after this step loses none of them.
        CommandSource controllers;
    };

    // Runs `controllers` once before the first tick of a new run, after its start snapshot. Not after a
    // load: what they queued then is in the saved pending queue, and running them again would queue it twice.
    void startCommandLoop(sim::World& world, const CommandSource& controllers);

    // One tick: preTick, appendCommandLog() into log, World::tick(), observe, controllers. A controller's
    // command queued after tick N-1 is in the log entry of tick N.
    void runCommandTick(sim::World& world, const CommandTick& sources);

    // Queues the commands `log` holds for world.tickCount(), hand included, and moves `cursor` (the index of
    // the next entry) past them; entries for earlier ticks are skipped. False when an entry does not decode.
    // The replay's preTick: the start snapshot plus every entry gives the recorded run without its sources.
    [[nodiscard]] bool enqueueLoggedCommands(sim::World& world, std::span<const CommandLogEntry> log,
                                             std::size_t& cursor);

}
