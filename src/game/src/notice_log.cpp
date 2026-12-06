#include "notice_log.hpp"

namespace kr::game {

    void NoticeLog::add(sim::EntityId<sim::Group> group) {
        m_entries.push_back({group, false});
        if (m_entries.size() > kCapacity) {
            m_entries.erase(m_entries.begin());
        }
        m_unseen = true;
    }

    void NoticeLog::markRead(std::size_t row) noexcept {
        if (row < m_entries.size()) {
            m_entries[row].read = true;
        }
    }

}
