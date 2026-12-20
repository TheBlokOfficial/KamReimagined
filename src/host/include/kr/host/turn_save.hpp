#pragma once

#include <kr/content/save_file.hpp>
#include <kr/host/turn_inbox.hpp>
#include <kr/host/turn_scheduler.hpp>

#include <cstdint>

namespace kr::host {

    // The turns a save carries beside the world at tick `tick`, the world's tickCount(): `scheduler`'s D and
    // waiting intents, and every turn `inbox` keeps for the ticks after `tick`. Call it after the save's seal
    // (Host::sealNow(tick)) and after the inbox took turn `tick` into the world's queue and received every
    // turn sealed, so the inbox holds the turns of ticks tick + 1 to scheduler.firstOpenKey() - 1.
    // Precondition: scheduler.delay() and firstOpenKey() - tick within content::kMaxSavedTurnDelay. Client
    // numbers are left out: no intent is in flight after a load.
    [[nodiscard]] content::SavedTurns saveTurns(const TurnScheduler& scheduler, const TurnInbox& inbox,
                                                std::uint64_t tick);

    // The turns a guest's save carries beside its world at tick `tick`, the world's tickCount(), from the
    // guest's inbox alone: a guest has no scheduler, so the D is `delay` (its MatchStart's, 1 to
    // content::kMaxSavedTurnDelay) and no intent is waiting. Call it after the inbox took turn `tick` into
    // the world's queue when it held that turn (nextKey() then tick + 1, so the key never reaches the
    // sealed list); a guest without it (nextKey() == tick) saves the world as is, and the loaded match runs
    // tick `tick` with no commands. sealedAhead counts the turns kept for tick + 1 onward without a gap,
    // at most content::kMaxSavedTurnsAhead - 1; a turn after a gap or past that bound is left out.
    [[nodiscard]] content::SavedTurns saveGuestTurns(const TurnInbox& inbox, std::uint32_t delay,
                                                     std::uint64_t tick);

    struct RestoredTurns {
        TurnScheduler scheduler;
        TurnInbox inbox;
    };

    // The scheduler and the inbox of a match loaded at tick `tick` from `turns`, as content::loadSave()
    // accepts them for a world at that tick: the scheduler at the saved D with the waiting intents, its next
    // turn the one after the last turn sealed; the inbox from tick + 1, holding every turn sealed ahead, an
    // empty one for each turn without commands, each command with no client number (net::kNoSeq).
    [[nodiscard]] RestoredTurns restoreTurns(const content::SavedTurns& turns, std::uint64_t tick);

}
