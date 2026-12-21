#include <kr/host/host.hpp>
#include <kr/host/input_delay.hpp>
#include <kr/host/turn_inbox.hpp>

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
               std::holds_alternative<sim::HandLeft>(command) ||
               std::holds_alternative<sim::HandAbsent>(command);
    }

    void Host::addPeer(net::Transport& transport, net::PeerId peer, std::uint8_t hand, bool paced,
                       std::uint64_t ticksDone) {
        m_peers.push_back(
            {.transport = &transport, .id = peer, .hand = hand, .paced = paced, .ticksDone = ticksDone});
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
        if (sender != nullptr && sender->state == SlotState::Connected) {
            if (const auto* done = std::get_if<net::TickDone>(&message); done != nullptr && sender->paced) {
                // Reports may arrive out of order or repeat; the gate only ever needs the highest one.
                sender->ticksDone = std::max(sender->ticksDone, done->ticks);
                pruneTurnRing();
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
            if (intent != nullptr && sender->hand != sim::kNoHand) {
                if (intent->clientSeq != net::kNoSeq &&
                    (sender->lastIntentSeq == net::kNoSeq || sender->lastIntentSeq < intent->clientSeq)) {
                    sender->lastIntentSeq = intent->clientSeq;
                }
                if (!isHostOnly(intent->command)) {
                    m_scheduler.submit(sender->hand, intent->clientSeq, intent->command);
                    return;
                }
            }
        }
        ++m_dropped;
    }

    void Host::compareHash(net::PeerId peer, const OwnHash& own, std::uint64_t peerHash) {
        if (own.hash == peerHash) {
            return;
        }
        Peer* sender = findPeer(peer);
        if (sender == nullptr || sender->desyncReported) {
            return;
        }
        sender->desyncReported = true;
        const net::DesyncNotice notice{
            .ticks = own.ticks, .hostHash = own.hash, .peer = peer, .peerHash = peerHash};
        m_desyncs.push_back(notice);
        if (desynced()) {
            return; // the peers were told of the first mismatch; a later one only goes to the log
        }
        m_firstDesync = notice;
        const std::vector<std::byte> bytes = net::encodeMessage(notice);
        for (const Peer& target : m_peers) {
            if (target.state == SlotState::Connected) {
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
        if (desynced()) {
            return false;
        }
        const std::uint64_t delay = m_scheduler.delay();
        return tickCount <= delay || std::ranges::all_of(m_peers, [&](const Peer& peer) {
                   return !peer.paced || peer.state == SlotState::Left || peer.ticksDone >= tickCount - delay;
               });
    }

    std::vector<LostPeer> Host::waitedPeers(std::uint64_t tickCount) const {
        std::vector<LostPeer> waited;
        const std::uint64_t delay = m_scheduler.delay();
        for (const Peer& peer : m_peers) {
            if (peer.state == SlotState::Away || (peer.state == SlotState::Connected && peer.paced &&
                                                  tickCount > delay && peer.ticksDone < tickCount - delay)) {
                waited.push_back({.peer = peer.id, .hand = peer.hand});
            }
        }
        return waited;
    }

    void Host::announceWaiting(std::span<const std::uint8_t> hands) {
        m_waiting.hands.assign(hands.begin(), hands.end());
        const std::vector<std::byte> bytes = net::encodeMessage(m_waiting);
        for (const Peer& peer : m_peers) {
            if (peer.state == SlotState::Connected) {
                static_cast<void>(peer.transport->send(peer.id, bytes));
            }
        }
    }

    SlotState Host::slotState(std::uint8_t hand) const noexcept {
        const auto found = std::ranges::find(m_peers, hand, &Peer::hand);
        return hand == sim::kNoHand || found == m_peers.end() ? SlotState::Left : found->state;
    }

    bool Host::markAway(net::PeerId peer) {
        Peer* slot = findPeer(peer);
        if (slot == nullptr || slot->hand == sim::kNoHand || slot->state != SlotState::Connected) {
            return false;
        }
        slot->state = SlotState::Away;
        recountReturnVote();
        return true;
    }

    std::vector<std::uint8_t> Host::voters() const {
        std::vector<std::uint8_t> hands;
        for (const Peer& peer : m_peers) {
            if (peer.hand != sim::kNoHand && slotState(peer.hand) == SlotState::Connected) {
                hands.push_back(peer.hand);
            }
        }
        return hands;
    }

    bool Host::castReturnVote(net::PeerId peer, std::uint64_t nowMs) {
        const Peer* voter = findPeer(nullptr, peer);
        if (voter == nullptr || voter->hand == sim::kNoHand || voter->state != SlotState::Connected) {
            return false;
        }
        const auto state = m_returnVote.cast(voter->hand, voters(), nowMs);
        if (state) {
            m_voteStates.push_back(*state);
        }
        return state.has_value();
    }

    void Host::updateReturnVote(std::uint64_t nowMs) {
        if (const auto state = m_returnVote.update(nowMs)) {
            m_voteStates.push_back(*state);
        }
    }

    void Host::recountReturnVote() {
        if (const auto state = m_returnVote.recount(voters())) {
            m_voteStates.push_back(*state);
        }
    }

    std::vector<net::VoteState> Host::takeVoteStates() {
        return std::exchange(m_voteStates, {});
    }

    std::optional<std::uint32_t> Host::rebind(net::PeerId oldPeer, net::PeerId newPeer,
                                              std::uint64_t nextKey) {
        Peer* slot = findPeer(oldPeer);
        if (slot == nullptr || slot->hand == sim::kNoHand || slot->state == SlotState::Left ||
            findPeer(newPeer) != nullptr || nextKey < ringLowKey() || nextKey > m_scheduler.firstOpenKey()) {
            return std::nullopt;
        }
        if (slot->state == SlotState::Connected && m_owner == oldPeer) {
            m_owner = newPeer;
        }
        slot->id = newPeer;
        slot->state = SlotState::Connected;
        recountReturnVote();
        // A returner with no missing turns may have no further TickDone to send until the host runs again.
        slot->ticksDone = std::max(slot->ticksDone, nextKey);
        pruneTurnRing();
        return slot->lastIntentSeq;
    }

    void Host::resend(net::PeerId peer, std::uint64_t nextKey) const {
        const Peer* slot = findPeer(nullptr, peer);
        if (slot == nullptr || slot->state != SlotState::Connected) {
            return;
        }
        for (const SealedTurn& turn : m_turnRing) {
            if (turn.key >= nextKey) {
                sendTurn(*slot, turn);
            }
        }
        static_cast<void>(slot->transport->send(peer, net::encodeMessage(m_waiting)));
        static_cast<void>(slot->transport->send(
            peer, net::encodeMessage(net::GameSpeed{.tenths = static_cast<std::uint8_t>(speed())})));
        if (m_firstDesync) {
            static_cast<void>(slot->transport->send(peer, net::encodeMessage(*m_firstDesync)));
        }
    }

    bool Host::peerLost(net::PeerId peer) {
        Peer* lost = findPeer(peer);
        if (lost == nullptr || lost->state == SlotState::Left) {
            return false;
        }
        lost->state = SlotState::Left;
        recountReturnVote();
        pruneTurnRing();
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

    void Host::sendTurn(const Peer& peer, const SealedTurn& turn) {
        net::TurnBundle bundle{.key = turn.key, .commands = {}, .ackSeqs = {}};
        for (const SealedCommand& command : turn.commands) {
            bundle.commands.push_back(command.issued);
            bundle.ackSeqs.push_back(command.issued.hand == peer.hand ? command.clientSeq : net::kNoSeq);
        }
        static_cast<void>(peer.transport->send(peer.id, net::encodeMessage(bundle)));
    }

    std::uint64_t Host::ringLowKey() const noexcept {
        return m_turnRing.empty() ? m_scheduler.firstOpenKey() : m_turnRing.front().key;
    }

    void Host::restoreTurnHistory(const TurnInbox& inbox) {
        m_turnRing.clear();
        for (const auto& [key, bundle] : inbox.keptBundles()) {
            SealedTurn turn{.key = key, .commands = {}};
            for (const sim::IssuedCommand& issued : bundle.commands) {
                turn.commands.push_back({.issued = issued});
            }
            m_turnRing.push_back(std::move(turn));
        }
    }

    std::uint64_t Host::pruneTurnRing() {
        const std::uint64_t firstOpen = m_scheduler.firstOpenKey();
        std::uint64_t keepFrom = firstOpen;
        for (const Peer& peer : m_peers) {
            if (peer.paced && peer.state != SlotState::Left) {
                keepFrom = std::min(keepFrom, peer.ticksDone);
            }
        }
        // The gate bounds a legitimate gap even across a delay change. Cap it independently of callers
        // driving seal() far ahead of their current tick.
        constexpr std::uint64_t capacity = 2 * net::kMaxInputDelay + 1;
        keepFrom = std::max(keepFrom, firstOpen - std::min(firstOpen, capacity));
        while (!m_turnRing.empty() && m_turnRing.front().key < keepFrom) {
            m_turnRing.pop_front();
        }
        return keepFrom;
    }

    std::vector<SealedTurn> Host::seal(std::uint64_t nextKey) {
        if (desynced()) {
            return {};
        }
        std::vector<SealedTurn> sealed = m_scheduler.sealThrough(nextKey);
        const std::uint64_t keepFrom = pruneTurnRing();
        for (const SealedTurn& turn : sealed) {
            for (const Peer& peer : m_peers) {
                if (peer.state == SlotState::Connected) {
                    sendTurn(peer, turn);
                }
            }
            if (turn.key >= keepFrom) {
                m_turnRing.push_back(turn);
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

    std::size_t Host::humanCount(const sim::World* world, std::optional<net::PeerId> except) const noexcept {
        // A lost peer's hand stays Playing (leaving decides no outcome), so the peer itself is what stops it
        // from counting.
        return static_cast<std::size_t>(std::ranges::count_if(m_peers, [world, except](const Peer& peer) {
            return peer.hand != sim::kNoHand && peer.state != SlotState::Left && peer.id != except &&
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
                // Whether the owner still plays does not matter: a defeated owner reading statistics must
                // not stop a player who is still fighting.
                gate = humanCount(&world, peer) == 0;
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
                if (registered.state == SlotState::Connected) {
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
