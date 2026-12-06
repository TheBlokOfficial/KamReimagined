#pragma once

#include <kr/sim/world_event.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace kr::game {

    // The map rectangle the player sees, in tiles; a point on its edge is in view.
    struct AlertView {
        float x0 = 0.0F;
        float y0 = 0.0F;
        float x1 = 0.0F;
        float y1 = 0.0F;
    };

    // The local hand's attack alerts (ADR-0028, Remake's TKMAlertAttacked): which spoken alert sounds when.
    // An attack refreshes a live alert of its kind within kMergeDistance tiles or opens a new one, which
    // lives kLifeTicks after its last refresh. Every kPollTicks-th tick each alert out of view counts a poll;
    // it sounds on its first poll and every kRepeatPolls polls after, and one in view starts the count over,
    // so it sounds again only after kRepeatPolls polls out of view. Counts game ticks only, so a paused
    // game plays nothing.
    class AlertTracker {
    public:
        static constexpr std::int32_t kMergeDistance = 12;
        static constexpr std::uint32_t kLifeTicks = 50;
        static constexpr std::uint32_t kPollTicks = 10;
        static constexpr std::uint32_t kRepeatPolls = 20;

        // An attack raised in game tick `tick`, after the ticks before it were advanced.
        void add(sim::AlertKind kind, sim::TilePos tile, std::uint32_t tick);

        // Runs each game tick after the last one run up to `tick` against `view`, appending the alerts that
        // sound to `sounds`.
        void advance(std::uint32_t tick, const AlertView& view, std::vector<sim::AlertKind>& sounds);

        // One frame: the HandAttacked events of `localHand` (`ticks[i]` is the tick of `events[i]`), then the
        // ticks up to `tick`. Returns the alerts that sound.
        [[nodiscard]] std::vector<sim::AlertKind> onFrame(std::span<const sim::WorldEvent> events,
                                                          std::span<const std::uint32_t> ticks,
                                                          std::uint8_t localHand, std::uint32_t tick,
                                                          const AlertView& view);

        [[nodiscard]] std::size_t size() const noexcept { return m_alerts.size(); }

        // The tile of the alert that lives longest, ties to the newer (Remake's GetLatestAlert), which Space
        // centres on; none without a live alert.
        [[nodiscard]] std::optional<sim::TilePos> latestTile() const noexcept;

    private:
        struct Alert {
            sim::AlertKind kind = sim::AlertKind::Citizens;
            sim::TilePos tile;
            std::uint32_t expiry = 0;
            // Polls since it was last in view; past kRepeatPolls at the start, so the first poll sounds.
            std::uint32_t polls = kRepeatPolls * 2;
        };

        std::vector<Alert> m_alerts;
        std::uint32_t m_tick = 0; // the last tick run
    };

}
