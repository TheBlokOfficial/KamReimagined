#include "notice_log.hpp"

#include <cstddef>
#include <utility>

namespace kr::game {

    void NoticeLog::add(sim::EntityId<sim::Group> group, sim::TilePos tile) {
        m_entries.push_back({group, tile, false});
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

    void NoticeLog::markRead(std::size_t row) noexcept {
        if (row < m_entries.size()) {
            m_entries[row].read = true;
        }
    }

}
