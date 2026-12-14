#pragma once

#include <kr/net/message.hpp>
#include <kr/sim/command.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace kr::host {

    // One command of a sealed turn with the client's number of the intent it answers (net::kNoSeq for none).
    struct SealedCommand {
        sim::IssuedCommand issued;
        std::uint32_t clientSeq = net::kNoSeq;
    };

    // What one key's bundle holds: the commands to enqueue before the tick whose world tick count is `key`,
    // in arrival order.
    struct SealedTurn {
        std::uint64_t key = 0;
        std::vector<SealedCommand> commands;
    };

    // Puts the intents the host accepted into turns (docs/design/multiplayer.md "Scheduler invariants").
    // Turns are sealed in key order with no gap and never change once sealed. An intent goes into the next
    // sealThrough() that seals anything, which gives it the key max(nextKey + D - 1, S + 1), with nextKey the
    // world's tickCount() at that call and S the last sealed key: at D = 1 the solo host seals turn
    // tickCount() just before ticking it, so a command runs at the end of the next tick, as before the host
    // existed. Arrival order is kept across the whole stream, so no command overtakes an earlier one of its
    // hand. Not sim state: not hashed, and saved apart from the world (saveTurns()); deterministic for the
    // same calls.
    class TurnScheduler {
    public:
        // `delay` is D, at least 1 (0 counts as 1). `firstOpenKey` is the key of the first turn this
        // scheduler seals: tickCount() for a new run; after a load, the key after the last turn the save
        // holds, at least tickCount() + 1, because a save seals turn tickCount() first, even an empty one,
        // so the loaded queue already holds it (restoreTurns()).
        explicit TurnScheduler(std::uint32_t delay = 1, std::uint64_t firstOpenKey = 0);

        // Accepts an intent already stamped with the hand of the peer that sent it.
        void submit(std::uint8_t hand, std::uint32_t clientSeq, const sim::Command& command);

        // Seals every turn from firstOpenKey() through nextKey + D - 1, in key order, the waiting intents
        // into the last of them and the ones before empty. Seals nothing while held or when that range is
        // empty, and the intents wait.
        [[nodiscard]] std::vector<SealedTurn> sealThrough(std::uint64_t nextKey);

        // A new D; it changes only how far ahead later sealThrough() calls seal, never a sealed turn.
        void setDelay(std::uint32_t delay) noexcept;
        [[nodiscard]] std::uint32_t delay() const noexcept { return m_delay; }

        // While held (a formal pause) nothing is sealed; the intents wait for the first turn after.
        void setHeld(bool held) noexcept { m_held = held; }
        [[nodiscard]] bool held() const noexcept { return m_held; }

        // The key the next sealed turn gets (S + 1).
        [[nodiscard]] std::uint64_t firstOpenKey() const noexcept { return m_firstOpenKey; }
        // The intents waiting for a turn.
        [[nodiscard]] std::size_t waiting() const noexcept { return m_waiting.size(); }
        // Those intents, in arrival order.
        [[nodiscard]] const std::vector<SealedCommand>& waitingCommands() const noexcept { return m_waiting; }

    private:
        std::uint32_t m_delay;
        std::uint64_t m_firstOpenKey;
        bool m_held = false;
        std::vector<SealedCommand> m_waiting; // in arrival order
    };

}
