#include "match_pacer.hpp"

#include <kr/core/state_hasher.hpp>

#include <optional>
#include <utility>

namespace kr::game {

    MatchPacer MatchPacer::forHost(host::Host& host, host::TurnInbox& inbox, net::Transport& hostEnd,
                                   net::Transport& playerEnd) noexcept {
        MatchPacer pacer;
        pacer.m_host = &host;
        pacer.m_inbox = &inbox;
        pacer.m_hostEnd = &hostEnd;
        pacer.m_playerEnd = &playerEnd;
        return pacer;
    }

    MatchPacer MatchPacer::forPeer(host::TurnInbox& inbox, net::Transport& toHost,
                                   net::PeerId hostPeer) noexcept {
        MatchPacer pacer;
        pacer.m_inbox = &inbox;
        pacer.m_toHost = &toHost;
        pacer.m_hostPeer = hostPeer;
        return pacer;
    }

    void MatchPacer::deliverTurns(std::uint64_t tickCount, bool evenWhenPaused) {
        if (m_host == nullptr) {
            return;
        }
        m_host->poll(*m_hostEnd);
        if (evenWhenPaused) {
            static_cast<void>(m_host->sealNow(tickCount));
        } else {
            static_cast<void>(m_host->seal(tickCount));
        }
        static_cast<void>(m_inbox->receive(*m_playerEnd)); // the host sends the player nothing else
    }

    bool MatchPacer::pushTurn(net::TurnBundle bundle) {
        return m_inbox->push(std::move(bundle));
    }

    bool MatchPacer::mayTick(std::uint64_t tickCount) const {
        // A tick run before its turn arrived would run without its commands, and the turn would then run
        // them a tick late: every machine must apply a turn at the tick it was sealed for.
        return (m_host == nullptr || m_host->mayRun(tickCount)) && m_inbox->ready(tickCount);
    }

    void MatchPacer::enqueueDueTurn(sim::World& world, const std::function<void(std::uint32_t)>& acked) {
        const std::optional<net::TurnBundle> bundle = m_inbox->take(world.tickCount());
        if (!bundle) {
            return;
        }
        for (std::size_t i = 0; i < bundle->commands.size(); ++i) {
            const sim::IssuedCommand& issued = bundle->commands[i];
            world.enqueue(issued.hand, issued.command);
            if (const std::uint32_t seq = bundle->ackSeqs[i]; seq != net::kNoSeq && acked) {
                acked(seq);
            }
        }
    }

    void MatchPacer::sealForSave(sim::World& world, const std::function<void(std::uint32_t)>& acked) {
        deliverTurns(world.tickCount(), true);
        enqueueDueTurn(world, acked);
    }

    void MatchPacer::reportHash(const sim::World& world, const TickHooks& hooks) {
        const std::uint64_t ticks = world.tickCount();
        if (ticks % kHashEveryTicks != 0 || (m_host != nullptr && !m_host->hasPacedPeers())) {
            return;
        }
        core::StateHasher hasher;
        world.hashState(hasher);
        std::uint64_t hash = hasher.value();
        if (hooks.hashOverride) {
            hash = hooks.hashOverride(ticks, hash);
        }
        if (m_host != nullptr) {
            m_host->recordHash(ticks, hash);
        } else {
            static_cast<void>(
                m_toHost->send(m_hostPeer, net::encodeMessage(net::StateHash{.ticks = ticks, .hash = hash})));
        }
    }

    void MatchPacer::runTick(sim::World& world, const TickHooks& hooks) {
        // The player's turn goes in first, after the controllers' commands of the last tick and before the
        // script's and the edit: within a hand the sim runs commands in the order they were queued.
        content::CommandTick sources{.preTick =
                                         [&](sim::World& target) {
                                             enqueueDueTurn(target, hooks.acked);
                                             if (hooks.beforeTick) {
                                                 hooks.beforeTick(target);
                                             }
                                         },
                                     .log = hooks.log,
                                     .observe =
                                         [&](sim::World& ticked) {
                                             if (hooks.observe) {
                                                 hooks.observe(ticked);
                                             }
                                             reportHash(ticked, hooks);
                                         },
                                     .controllers = {}};
        if (m_host != nullptr) {
            sources.controllers = [this](sim::World& target) { m_host->runControllers(target); };
        }
        content::runCommandTick(world, sources);
        if (m_toHost != nullptr) {
            static_cast<void>(
                m_toHost->send(m_hostPeer, net::encodeMessage(net::TickDone{.ticks = world.tickCount()})));
        }
    }

}
