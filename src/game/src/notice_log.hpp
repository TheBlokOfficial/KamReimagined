#pragma once

#include <kr/content/save_file.hpp>
#include <kr/sim/direction.hpp>
#include <kr/sim/entity_id.hpp>
#include <kr/sim/group.hpp>
#include <kr/sim/house.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace kr::game {

    // The local hand's group and house notices behind the message log panel (Remake's KM_MessageLog).
    // View state outside the world and its hash; the save keeps it in the session block.
    class NoticeLog {
    public:
        // Names a house when `house` is set, else a group; with neither it is a match-outcome row (see
        // addOutcome).
        struct Entry {
            sim::EntityId<sim::Group> group;
            sim::EntityId<sim::House> house;
            sim::TilePos tile;      // where the group stood or the house's entrance when it was posted
            std::uint32_t text = 0; // game text id of the row
            bool read = false;

            [[nodiscard]] bool isOutcome() const noexcept { return group.empty() && house.empty(); }
        };

        // Most entries the panel lists, the newest ones.
        static constexpr std::size_t kCapacity = 8;

        // Appends an unread entry naming a group or a house, dropping the oldest beyond kCapacity.
        void add(sim::EntityId<sim::Group> group, sim::TilePos tile, std::uint32_t text);
        void add(sim::EntityId<sim::House> house, sim::TilePos tile, std::uint32_t text);

        // Appends an unread outcome row: "<hand> has won/was defeated" (`text` is the game text with a %s for
        // the name). It names no entity and has no place on the map; `tile.x` holds `hand`, which keeps the
        // row within the saved entry fields.
        void addOutcome(std::uint8_t hand, std::uint32_t text);
        // The same row for a text with a second number, the votes still needed, kept in `tile.y`.
        void addOutcome(std::uint8_t hand, std::uint32_t text, std::uint8_t needed);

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
        void push(const Entry& entry);

        std::vector<Entry> m_entries;
        bool m_unseen = false;
    };

    // Writes `log` into `session` as its message log, replacing whatever the session held: a save template
    // that came from a loaded file still carries the notices it was loaded with.
    void storeNotices(const NoticeLog& log, content::SaveSession& session);

}
