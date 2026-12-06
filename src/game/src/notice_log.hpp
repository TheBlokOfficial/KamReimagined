#pragma once

#include <kr/sim/direction.hpp>
#include <kr/sim/entity_id.hpp>
#include <kr/sim/group.hpp>

#include <cstddef>
#include <optional>
#include <vector>

namespace kr::game {

    // The local hand's hungry-group notices behind the message log panel (B-039b, Remake's KM_MessageLog).
    // View state outside the world and its hash; the save keeps it in the session block (B-039c).
    class NoticeLog {
    public:
        struct Entry {
            sim::EntityId<sim::Group> group;
            sim::TilePos tile; // where the group stood when the notice was posted
            bool read = false;
        };

        // Most entries the panel lists, the newest ones.
        static constexpr std::size_t kCapacity = 8;

        // Appends an unread entry, dropping the oldest beyond kCapacity.
        void add(sim::EntityId<sim::Group> group, sim::TilePos tile);

        // Replaces the log with a loaded one, keeping its newest kCapacity entries.
        void restore(std::vector<Entry> entries, bool unseen);

        // The listed entries, oldest first.
        [[nodiscard]] const std::vector<Entry>& entries() const noexcept { return m_entries; }

        // Marks `row` read; out of range does nothing.
        void markRead(std::size_t row) noexcept;

        // The newest unread entry, which Space shows (Remake's kfCenterAlert); none when all are read.
        [[nodiscard]] std::optional<std::size_t> newestUnread() const noexcept;

        // Entries arrived since the panel was last opened: what makes the log icon flash.
        [[nodiscard]] bool hasUnseen() const noexcept { return m_unseen; }
        void markSeen() noexcept { m_unseen = false; }

    private:
        std::vector<Entry> m_entries;
        bool m_unseen = false;
    };

}
