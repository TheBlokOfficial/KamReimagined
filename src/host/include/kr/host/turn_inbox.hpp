#pragma once

#include <kr/net/message.hpp>
#include <kr/net/transport.hpp>

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>

namespace kr::host {

    // A peer's end of the host's turn stream (docs/design/multiplayer.md: "without bundle k it waits"): keeps
    // each TurnBundle by its key until the tick it was sealed for. The peer enqueues a bundle's commands just
    // before the tick whose world tickCount() is its key, and runs no tick whose bundle has not arrived, so
    // every peer applies a command at the same tick whatever the delay D and whatever order the bundles
    // arrive in. Not sim state: not hashed, and saved apart from the world (saveTurns()); deterministic for
    // the same bundles.
    class TurnInbox {
    public:
        // `nextKey` is the key of the first turn this end takes: tickCount() for a new run; tickCount() + 1
        // after a load, because a save seals turn tickCount() into the world's queue first, so the loaded
        // queue already holds it.
        explicit TurnInbox(std::uint64_t nextKey = 0) : m_nextKey(nextKey) {}

        // Keeps `bundle` until its tick. Refused (false, the bundle dropped) when its key is below nextKey(),
        // a turn already taken, or a bundle of that key is already kept: a sealed turn never changes.
        bool push(net::TurnBundle bundle);

        // Takes everything that arrived at `transport` and push()es each TurnBundle. Returns how many were
        // dropped: bytes that do not decode, other message kinds and refused bundles.
        std::size_t receive(net::Transport& transport);

        // True when tick `tick` may run: its turn was taken before (tick < nextKey()), or it is the next
        // turn and its bundle has arrived. False for a later tick, which would skip a turn.
        [[nodiscard]] bool ready(std::uint64_t tick) const;

        // The bundle sealed for `tick`, removed, with nextKey() moved past it, when `tick` is nextKey() and
        // its bundle has arrived. Empty otherwise: for a tick before nextKey() its turn is already in the
        // world's queue; for a later one, or one not arrived, the tick must not run (ready()).
        [[nodiscard]] std::optional<net::TurnBundle> take(std::uint64_t tick);

        // The key of the next turn to take.
        [[nodiscard]] std::uint64_t nextKey() const noexcept { return m_nextKey; }
        // The bundles kept for later ticks.
        [[nodiscard]] std::size_t kept() const noexcept { return m_kept.size(); }
        // Those bundles, by key.
        [[nodiscard]] const std::map<std::uint64_t, net::TurnBundle>& keptBundles() const noexcept {
            return m_kept;
        }

    private:
        std::uint64_t m_nextKey;
        std::map<std::uint64_t, net::TurnBundle> m_kept; // by key
    };

}
