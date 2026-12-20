#pragma once

#include <kr/content/command_loop.hpp>
#include <kr/content/save_file.hpp>
#include <kr/host/host.hpp>
#include <kr/host/turn_inbox.hpp>
#include <kr/net/message.hpp>
#include <kr/net/transport.hpp>
#include <kr/sim/world.hpp>

#include <cstdint>
#include <functional>
#include <vector>

namespace kr::game {

    // The turn flow of one machine's match, free of rendering so a test can run a host and a guest against
    // each other: which tick may run, which turn goes into the world before it, and what the machine reports
    // after it. A non-owning view over the session's host, inbox and endpoints; build it where it is used,
    // it holds no state of its own.
    //
    // Host role (forHost): this machine's host seals turns, polls only its own player's endpoint (a remote
    // peer's endpoint belongs to the lobby's router, which feeds the host itself), and runs a tick only while
    // Host::mayRun() allows it and the turn of that tick is in the inbox. Peer role (forPeer): no host; the
    // turns arrive through pushTurn(), a tick runs once its turn is in the inbox, and every tick is reported
    // to the host with TickDone. Deterministic: the same turns give the same ticks.
    class MatchPacer {
    public:
        // What a tick runs around the world's own step.
        struct TickHooks {
            // Called after the due turn is queued, before the world logs and ticks: the scenario script and
            // the player's own queued input.
            content::CommandSource beforeTick;
            // Called right after World::tick(), before the controllers queue anything.
            content::CommandSource observe;
            // Gets the command log entry of the tick; null keeps no log.
            std::vector<content::CommandLogEntry>* log = nullptr;
            // Called with the client number of every intent the due turn acknowledges.
            std::function<void(std::uint32_t clientSeq)> acked;
            // Test seam: maps the state hash of the world at `ticks` before it is reported; empty reports
            // it unchanged.
            std::function<std::uint64_t(std::uint64_t ticks, std::uint64_t hash)> hashOverride;
        };

        // The state hash is taken after every kHashEveryTicks-th tick.
        static constexpr std::uint64_t kHashEveryTicks = 10;

        // The host's own end `hostEnd` is the only endpoint polled; `playerEnd` is the local player's end of
        // that link, from which the player's inbox takes the turns the host sends it. All must outlive the
        // pacer.
        [[nodiscard]] static MatchPacer forHost(host::Host& host, host::TurnInbox& inbox,
                                                net::Transport& hostEnd, net::Transport& playerEnd) noexcept;
        // `toHost` reaches the match's host as peer `hostPeer`. Both must outlive the pacer.
        [[nodiscard]] static MatchPacer forPeer(host::TurnInbox& inbox, net::Transport& toHost,
                                                net::PeerId hostPeer) noexcept;

        // Host role: takes what the player's endpoint holds, seals the turns through `tickCount` + D - 1
        // (held hosts seal nothing, unless `evenWhenPaused`) and moves the turns addressed to the local
        // player into the inbox. Peer role: nothing; the turns come in through pushTurn().
        void deliverTurns(std::uint64_t tickCount, bool evenWhenPaused);

        // Peer role: keeps the turn bundle read from the host's endpoint until its tick (TurnInbox::push);
        // accepted before the match has begun too. False when refused: a turn already taken or kept.
        bool pushTurn(net::TurnBundle bundle);

        // True when the tick that starts at `tickCount` may run. Ask after deliverTurns(): a gated host must
        // still have sealed what its peers wait for.
        [[nodiscard]] bool mayTick(std::uint64_t tickCount) const;

        // Queues into `world` the turn sealed for its tickCount(), if the inbox still holds it.
        void enqueueDueTurn(sim::World& world, const std::function<void(std::uint32_t)>& acked);

        // Seals the host's available intents and puts the due turn into the world without advancing it.
        // Can be called while held or gated. The consumed turn stays ready for the normal tick.
        void sealForSave(sim::World& world, const std::function<void(std::uint32_t)>& acked);

        // One tick of `world`: the due turn, the hooks, then World::tick(); the host also runs its
        // controllers after the tick. A peer then sends TickDone with the world's new tickCount(), once per
        // tick and never repeated (the host only raises its mark). Call it only when mayTick() was true.
        // After every kHashEveryTicks-th tick (the world's tickCount() after the tick is the label) the
        // hash of the whole world state is taken in the observe step, outside the simulation: a host records
        // it (Host::recordHash), a peer sends it as StateHash. The world is not changed by it.
        void runTick(sim::World& world, const TickHooks& hooks);

    private:
        void reportHash(const sim::World& world, const TickHooks& hooks);

        host::Host* m_host = nullptr; // null: peer role
        host::TurnInbox* m_inbox = nullptr;
        net::Transport* m_hostEnd = nullptr;
        net::Transport* m_playerEnd = nullptr; // host role: the local player's end
        net::Transport* m_toHost = nullptr;    // peer role
        net::PeerId m_hostPeer = 0;
    };

}
