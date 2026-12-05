#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace kr::game {

    // The local hand's message stack (ADR-0031 E3): which entries of the world's message log still have an
    // icon, in delivery order, and which one the message window shows. View state only; the log stays the
    // full record, so the stack is a filter over it.
    class MessageStack {
    public:
        // Appends the log entries delivered since the last call and returns how many there were.
        std::size_t sync(std::size_t logSize);

        // The stack of a match resumed with `logSize` entries, all shown except `deleted`; nothing new, no
        // window open.
        void restore(std::size_t logSize, std::span<const std::uint32_t> deleted);

        // Log indices with an icon, oldest first (slot 0 is the bottom icon).
        [[nodiscard]] const std::vector<std::uint32_t>& items() const noexcept { return m_items; }
        // The slot whose message the window shows, if any.
        [[nodiscard]] std::optional<std::size_t> shown() const noexcept { return m_shown; }
        [[nodiscard]] bool isOpen() const noexcept { return m_shown.has_value(); }

        // Opens `slot`, switching from any open one; out of range does nothing.
        void open(std::size_t slot);
        void close() noexcept { m_shown.reset(); }
        // Removes `slot`'s icon; the window closes when it showed that message and keeps its message when
        // it showed a later one.
        void remove(std::size_t slot);

        // Log indices already delivered but deleted, ascending: what a save keeps.
        [[nodiscard]] std::vector<std::uint32_t> deleted() const;

    private:
        std::vector<std::uint32_t> m_items;
        std::size_t m_processed = 0;
        std::optional<std::size_t> m_shown;
    };

}
