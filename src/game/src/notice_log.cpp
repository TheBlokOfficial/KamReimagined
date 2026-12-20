#include "notice_log.hpp"

#include <cstddef>
#include <utility>

namespace kr::game {

    void NoticeLog::add(sim::EntityId<sim::Group> group, sim::TilePos tile, std::uint32_t text) {
        push({.group = group, .house = {}, .tile = tile, .text = text, .read = false});
    }

    void NoticeLog::add(sim::EntityId<sim::House> house, sim::TilePos tile, std::uint32_t text) {
        push({.group = {}, .house = house, .tile = tile, .text = text, .read = false});
    }

    void NoticeLog::addOutcome(std::uint8_t hand, std::uint32_t text) {
        push({.group = {}, .house = {}, .tile = {.x = hand, .y = 0}, .text = text, .read = false});
    }

    void NoticeLog::addOutcome(std::uint8_t hand, std::uint32_t text, std::uint8_t needed) {
        push({.group = {}, .house = {}, .tile = {.x = hand, .y = needed}, .text = text, .read = false});
    }

    void NoticeLog::push(const Entry& entry) {
        m_entries.push_back(entry);
        if (m_entries.size() > kCapacity) {
            m_entries.erase(m_entries.begin());
        }
        m_unseen = true;
    }

    void NoticeLog::restore(std::vector<Entry> entries, bool unseen) {
        if (entries.size() > kCapacity) {
            entries.erase(entries.begin(), entries.end() - static_cast<std::ptrdiff_t>(kCapacity));
        }
        m_entries = std::move(entries);
        m_unseen = unseen;
    }

    void storeNotices(const NoticeLog& log, content::SaveSession& session) {
        session.notices.clear();
        for (const NoticeLog::Entry& entry : log.entries()) {
            session.notices.push_back({.group = entry.group,
                                       .house = entry.house,
                                       .tile = entry.tile,
                                       .text = entry.text,
                                       .read = entry.read});
        }
        session.noticesUnseen = log.hasUnseen();
    }

    void NoticeLog::markRead(std::size_t row) noexcept {
        if (row < m_entries.size()) {
            m_entries[row].read = true;
        }
    }

    std::optional<std::size_t> NoticeLog::newestUnread() const noexcept {
        for (std::size_t row = m_entries.size(); row > 0; --row) {
            if (!m_entries[row - 1].read) {
                return row - 1;
            }
        }
        return std::nullopt;
    }

}
