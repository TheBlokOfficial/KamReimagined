#include <kr/game/alert_tracker.hpp>

#include <algorithm>
#include <variant>

namespace kr::game {

    namespace {

        bool inView(const AlertView& view, sim::TilePos tile) noexcept {
            const float x = static_cast<float>(tile.x) + 0.5F;
            const float y = static_cast<float>(tile.y) + 0.5F;
            return x >= view.x0 && x <= view.x1 && y >= view.y0 && y <= view.y1;
        }

    }

    void AlertTracker::add(sim::AlertKind kind, sim::TilePos tile, std::uint32_t tick) {
        const std::uint32_t expiry = tick + kLifeTicks;
        for (Alert& alert : m_alerts) {
            const std::int32_t dx = alert.tile.x - tile.x;
            const std::int32_t dy = alert.tile.y - tile.y;
            if (alert.kind == kind && dx * dx + dy * dy < kMergeDistance * kMergeDistance) {
                alert.expiry = expiry;
                return;
            }
        }
        m_alerts.push_back({.kind = kind, .tile = tile, .expiry = expiry});
    }

    void AlertTracker::advance(std::uint32_t tick, const AlertView& view,
                               std::vector<sim::AlertKind>& sounds) {
        // No alert: nothing to run, so a long gap (a loaded save) is skipped at once.
        for (; m_tick < tick && !m_alerts.empty(); ++m_tick) {
            const std::uint32_t now = m_tick + 1;
            std::erase_if(m_alerts, [now](const Alert& alert) { return now >= alert.expiry; });
            if (now % kPollTicks != 0) {
                continue;
            }
            for (Alert& alert : m_alerts) {
                if (inView(view, alert.tile)) {
                    alert.polls = 0;
                    continue;
                }
                if (++alert.polls >= kRepeatPolls * 2) {
                    alert.polls = kRepeatPolls;
                }
                if (alert.polls == kRepeatPolls) {
                    sounds.push_back(alert.kind);
                }
            }
        }
        m_tick = std::max(m_tick, tick);
    }

    std::optional<sim::TilePos> AlertTracker::latestTile() const noexcept {
        const Alert* latest = nullptr;
        for (const Alert& alert : m_alerts) {
            if (latest == nullptr || alert.expiry >= latest->expiry) {
                latest = &alert;
            }
        }
        if (latest == nullptr) {
            return std::nullopt;
        }
        return latest->tile;
    }

    std::vector<sim::AlertKind> AlertTracker::onFrame(std::span<const sim::WorldEvent> events,
                                                      std::span<const std::uint32_t> ticks,
                                                      std::uint8_t localHand, std::uint32_t tick,
                                                      const AlertView& view) {
        std::vector<sim::AlertKind> sounds;
        for (std::size_t i = 0; i < events.size() && i < ticks.size(); ++i) {
            const auto* attacked = std::get_if<sim::HandAttacked>(&events[i]);
            if (attacked != nullptr && attacked->owner == localHand && ticks[i] > 0) {
                advance(ticks[i] - 1, view, sounds);
                add(attacked->kind, attacked->tile, ticks[i]);
            }
        }
        advance(tick, view, sounds);
        return sounds;
    }

}
