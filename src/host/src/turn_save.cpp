#include <kr/host/turn_save.hpp>
#include <kr/sim/command_codec.hpp>

#include <optional>
#include <utility>
#include <vector>

namespace kr::host {

    content::SavedTurns saveTurns(const TurnScheduler& scheduler, const TurnInbox& inbox,
                                  std::uint64_t tick) {
        content::SavedTurns turns{.delay = scheduler.delay(),
                                  .sealedAhead =
                                      static_cast<std::uint32_t>(scheduler.firstOpenKey() - tick - 1),
                                  .sealed = {},
                                  .waiting = {}};
        for (const auto& [key, bundle] : inbox.keptBundles()) {
            if (!bundle.commands.empty()) {
                turns.sealed.push_back({.tick = key, .commands = sim::encodeCommands(bundle.commands)});
            }
        }
        std::vector<sim::IssuedCommand> waiting;
        for (const SealedCommand& command : scheduler.waitingCommands()) {
            waiting.push_back(command.issued);
        }
        if (!waiting.empty()) {
            turns.waiting = sim::encodeCommands(waiting);
        }
        return turns;
    }

    content::SavedTurns saveGuestTurns(const TurnInbox& inbox, std::uint32_t delay, std::uint64_t tick) {
        content::SavedTurns turns{.delay = delay, .sealedAhead = 0, .sealed = {}, .waiting = {}};
        // The host sends its turns in key order, so a kept turn after a gap can only follow a broken link;
        // it is left out with the missing one, and the loaded match's host seals the keys from the gap on.
        for (const auto& [key, bundle] : inbox.keptBundles()) {
            if (key <= tick) {
                continue;
            }
            if (key != tick + 1 + turns.sealedAhead ||
                turns.sealedAhead + 1 >= content::kMaxSavedTurnsAhead) {
                break;
            }
            ++turns.sealedAhead;
            if (!bundle.commands.empty()) {
                turns.sealed.push_back({.tick = key, .commands = sim::encodeCommands(bundle.commands)});
            }
        }
        return turns;
    }

    RestoredTurns restoreTurns(const content::SavedTurns& turns, std::uint64_t tick) {
        RestoredTurns restored{.scheduler = TurnScheduler(turns.delay, tick + 1 + turns.sealedAhead),
                               .inbox = TurnInbox(tick + 1)};
        if (!turns.waiting.empty()) {
            for (const sim::IssuedCommand& issued :
                 sim::decodeCommands(turns.waiting).value_or(std::vector<sim::IssuedCommand>{})) {
                restored.scheduler.submit(issued.hand, net::kNoSeq, issued.command);
            }
        }
        auto entry = turns.sealed.begin();
        for (std::uint64_t key = tick + 1; key <= tick + turns.sealedAhead; ++key) {
            net::TurnBundle bundle{.key = key, .commands = {}, .ackSeqs = {}};
            if (entry != turns.sealed.end() && entry->tick == key) {
                bundle.commands =
                    sim::decodeCommands(entry->commands).value_or(std::vector<sim::IssuedCommand>{});
                ++entry;
            }
            bundle.ackSeqs.assign(bundle.commands.size(), net::kNoSeq);
            static_cast<void>(restored.inbox.push(std::move(bundle)));
        }
        return restored;
    }

}
