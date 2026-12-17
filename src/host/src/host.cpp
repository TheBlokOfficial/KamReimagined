#include <kr/host/host.hpp>
#include <kr/host/input_delay.hpp>

#include <algorithm>
#include <limits>
#include <memory>
#include <utility>
#include <variant>

namespace kr::host {

    bool isHostOnly(const sim::Command& command) noexcept {
        return std::holds_alternative<sim::SetVertexHeight>(command) ||
               std::holds_alternative<sim::AdjustVertexHeight>(command) ||
               std::holds_alternative<sim::SetVertexKind>(command) ||
               std::holds_alternative<sim::HandLeft>(command);
    }

    void Host::addPeer(net::Transport& transport, net::PeerId peer, std::uint8_t hand, bool paced) {
        m_peers.push_back({.transport = &transport,
                           .id = peer,
                           .hand = hand,
                           .paced = paced,
                           .lost = false,
                           .ticksDone = 0});
    }

    const Host::Peer* Host::findPeer(const net::Transport* transport, net::PeerId id) const noexcept {
        const auto found = std::ranges::find_if(m_peers, [&](const Peer& peer) {
            return peer.id == id && (transport == nullptr || peer.transport == transport);
        });
        return found == m_peers.end() ? nullptr : &*found;
    }

    Host::Peer* Host::findPeer(net::PeerId id) noexcept {
        const auto found = std::ranges::find(m_peers, id, &Peer::id);
        return found == m_peers.end() ? nullptr : &*found;
    }

    void Host::poll() {
        // One transport may carry several peers, so each is polled once, in registration order.
        std::vector<net::Transport*> polled;
        for (const Peer& peer : m_peers) {
            if (std::ranges::find(polled, peer.transport) != polled.end()) {
                continue;
            }
            polled.push_back(peer.transport);
            pollEndpoint(*peer.transport);
        }
    }

    void Host::poll(net::Transport& endpoint) {
        pollEndpoint(endpoint);
    }

    void Host::pollEndpoint(net::Transport& endpoint) {
        for (const net::Received& received : endpoint.poll()) {
            if (received.kind != net::ReceivedKind::Data) {
                ++m_dropped;
                continue;
            }
            const auto message = net::decodeMessage(received.bytes);
            if (!message || findPeer(&endpoint, received.from) == nullptr) {
                ++m_dropped;
                continue;
            }
            receive(received.from, *message);
        }
    }

    void Host::receive(net::PeerId peer, const net::Message& message) {
        Peer* sender = findPeer(peer);
        if (sender != nullptr && !sender->lost) {
            if (const auto* done = std::get_if<net::TickDone>(&message); done != nullptr && sender->paced) {
                // Reports may arrive out of order or repeat; the gate only ever needs the highest one.
                sender->ticksDone = std::max(sender->ticksDone, done->ticks);
                return;
            }
            if (const auto* state = std::get_if<net::StateHash>(&message);
                state != nullptr && sender->paced) {
                const auto own = std::ranges::find(m_ownHashes, state->ticks, &OwnHash::ticks);
                if (own != m_ownHashes.end()) {
                    compareHash(peer, *own, state->hash);
                } else if (m_ownHashes.empty() || state->ticks > m_ownHashes.back().ticks) {
                    if (m_pendingHashes.size() == kMaxPendingHashes) {
                        m_pendingHashes.erase(m_pendingHashes.begin());
                    }
                    m_pendingHashes.push_back({.peer = peer, .ticks = state->ticks, .hash = state->hash});
                } else {
                    ++m_dropped; // older than the ring, or a tick the host never recorded
                }
                return;
            }
            const auto* intent = std::get_if<net::Intent>(&message);
            if (intent != nullptr && sender->hand != sim::kNoHand && !isHostOnly(intent->command)) {
                m_scheduler.submit(sender->hand, intent->clientSeq, intent->command);
                return;
            }
        }
        ++m_dropped;
    }

    void Host::compareHash(net::PeerId peer, const OwnHash& own, std::uint64_t peerHash) {
        if (own.hash == peerHash) {
            return;
        }
        const net::DesyncNotice notice{
            .ticks = own.ticks, .hostHash = own.hash, .peer = peer, .peerHash = peerHash};
        m_desyncs.push_back(notice);
        if (m_frozen) {
            return; // the peers were told of the first mismatch; a later one only goes to the log
        }
        m_frozen = true;
        const std::vector<std::byte> bytes = net::encodeMessage(notice);
        for (const Peer& target : m_peers) {
            if (!target.lost) {
                static_cast<void>(target.transport->send(target.id, bytes));
            }
        }
    }

    void Host::recordHash(std::uint64_t ticks, std::uint64_t hash) {
        if (!m_ownHashes.empty() && ticks <= m_ownHashes.back().ticks) {
            return;
        }
        m_ownHashes.push_back({.ticks = ticks, .hash = hash});
        if (m_ownHashes.size() > kHashRing) {
            m_ownHashes.pop_front();
        }
        // A pending hash is for a tick at or after the previous newest one; it is either this tick (compare),
        // a later one (keep) or a tick the host skipped (drop).
        const OwnHash& own = m_ownHashes.back();
        std::erase_if(m_pendingHashes, [&](const PendingHash& pending) {
            if (pending.ticks == own.ticks) {
                compareHash(pending.peer, own, pending.hash);
                return true;
            }
            return pending.ticks < own.ticks;
        });
    }

    std::vector<net::DesyncNotice> Host::takeDesyncs() {
        return std::exchange(m_desyncs, {});
    }

    bool Host::mayRun(std::uint64_t tickCount) const noexcept {
        if (m_frozen) {
            return false;
        }
        const std::uint64_t delay = m_scheduler.delay();
        return tickCount <= delay || std::ranges::all_of(m_peers, [&](const Peer& peer) {
                   return !peer.paced || peer.lost || peer.ticksDone >= tickCount - delay;
               });
    }

    std::vector<LostPeer> Host::waitedPeers(std::uint64_t tickCount) const {
        std::vector<LostPeer> waited;
        const std::uint64_t delay = m_scheduler.delay();
        if (tickCount <= delay) {
            return waited;
        }
        for (const Peer& peer : m_peers) {
            if (peer.paced && !peer.lost && peer.ticksDone < tickCount - delay) {
                waited.push_back({.peer = peer.id, .hand = peer.hand});
            }
        }
        return waited;
    }

    void Host::announceWaiting(std::span<const std::uint8_t> hands) {
        const std::vector<std::byte> bytes =
            net::encodeMessage(net::Waiting{.hands = std::vector<std::uint8_t>(hands.begin(), hands.end())});
        for (const Peer& peer : m_peers) {
            if (!peer.lost) {
                static_cast<void>(peer.transport->send(peer.id, bytes));
            }
        }
    }

    bool Host::peerLost(net::PeerId peer) {
        Peer* lost = findPeer(peer);
        if (lost == nullptr || lost->lost) {
            return false;
        }
        lost->lost = true;
        m_lost.push_back({.peer = lost->id, .hand = lost->hand});
        if (lost->hand != sim::kNoHand) {
            // Through the turns, so every peer still in the match reports the departure in the same tick.
            m_scheduler.submit(sim::kNoHand, net::kNoSeq, sim::HandLeft{.target = lost->hand});
        }
        return true;
    }

    std::vector<LostPeer> Host::takeLostPeers() {
        return std::exchange(m_lost, {});
    }

    void Host::setControllers(std::vector<ai::Assignment> controllers) {
        m_controllers = std::make_shared<std::vector<ai::Assignment>>(std::move(controllers));
    }

    void Host::runControllers(const sim::World& world) {
        host::runControllers(m_controllers, world,
                             [this](const sim::IssuedCommand& issued) { submitController(issued); });
    }

    std::vector<content::SavedController> Host::savedControllers() const {
        return m_controllers ? saveControllers(*m_controllers) : std::vector<content::SavedController>{};
    }

    void Host::submitController(const sim::IssuedCommand& issued) {
        if (isHostOnly(issued.command)) {
            ++m_dropped;
            return;
        }
        m_scheduler.submit(issued.hand, net::kNoSeq, issued.command);
    }

    std::vector<SealedTurn> Host::seal(std::uint64_t nextKey) {
        if (m_frozen) {
            return {};
        }
        std::vector<SealedTurn> sealed = m_scheduler.sealThrough(nextKey);
        for (const SealedTurn& turn : sealed) {
            net::TurnBundle bundle{.key = turn.key, .commands = {}, .ackSeqs = {}};
            for (const SealedCommand& command : turn.commands) {
                bundle.commands.push_back(command.issued);
            }
            for (const Peer& peer : m_peers) {
                if (peer.lost) {
                    continue;
                }
                bundle.ackSeqs.clear();
                for (const SealedCommand& command : turn.commands) {
                    bundle.ackSeqs.push_back(command.issued.hand == peer.hand ? command.clientSeq
                                                                              : net::kNoSeq);
                }
                static_cast<void>(peer.transport->send(peer.id, net::encodeMessage(bundle)));
            }
        }
        return sealed;
    }

    std::vector<SealedTurn> Host::sealNow(std::uint64_t nextKey) {
        const bool held = m_scheduler.held();
        m_scheduler.setHeld(false);
        std::vector<SealedTurn> sealed = seal(nextKey);
        m_scheduler.setHeld(held);
        return sealed;
    }

    std::size_t Host::humanCount(const sim::World* world) const noexcept {
        // A lost peer's hand stays Playing (leaving decides no outcome), so the peer itself is what stops it
        // from counting.
        return static_cast<std::size_t>(std::ranges::count_if(m_peers, [world](const Peer& peer) {
            return peer.hand != sim::kNoHand && !peer.lost &&
                   (world == nullptr || world->handOutcome(peer.hand) == sim::HandOutcome::Playing);
        }));
    }

    bool Host::requestPause(net::PeerId peer, PauseSource source, bool on, const sim::World& world) {
        const auto bit = static_cast<std::size_t>(source);
        if (on && !m_pauses.test(bit)) {
            bool gate = true;
            if (source == PauseSource::Hold) {
                gate = humanCount(nullptr) == 1;
            } else if (source == PauseSource::Results) {
                gate = humanCount(&world) <= 1;
            }
            if (m_owner != peer || !gate) {
                return false;
            }
        }
        m_pauses.set(bit, on);
        m_scheduler.setHeld(m_pauses.any());
        return true;
    }

    bool Host::requestSpeed(net::PeerId peer, int tenths) {
        if (tenths <= 0 || tenths > std::numeric_limits<std::uint8_t>::max() || m_owner != peer) {
            return m_speed == tenths;
        }
        if (tenths != m_speed) {
            m_speed = tenths;
            const std::vector<std::byte> bytes =
                net::encodeMessage(net::GameSpeed{.tenths = static_cast<std::uint8_t>(tenths)});
            for (const Peer& registered : m_peers) {
                if (!registered.lost) {
                    static_cast<void>(registered.transport->send(registered.id, bytes));
                }
            }
        }
        return true;
    }

    bool Host::adjustDelay(std::uint32_t maxRttMs) {
        if (!hasPacedPeers()) {
            return false;
        }
        const std::uint32_t delay =
            adjustedInputDelay(m_scheduler.delay(), m_speed, maxRttMs, humanCount(nullptr));
        if (delay == m_scheduler.delay()) {
            return false;
        }
        m_scheduler.setDelay(delay);
        return true;
    }

    void Host::setSpeed(int tenths) noexcept {
        if (tenths > 0) {
            m_speed = tenths;
        }
    }

}
