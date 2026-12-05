#include "message_stack.hpp"

#include <algorithm>

namespace kr::game {

    std::size_t MessageStack::sync(std::size_t logSize) {
        if (logSize <= m_processed) {
            return 0;
        }
        const std::size_t added = logSize - m_processed;
        for (std::size_t index = m_processed; index < logSize; ++index) {
            m_items.push_back(static_cast<std::uint32_t>(index));
        }
        m_processed = logSize;
        return added;
    }

    void MessageStack::restore(std::size_t logSize, std::span<const std::uint32_t> deleted) {
        m_items.clear();
        for (std::size_t index = 0; index < logSize; ++index) {
            if (std::ranges::find(deleted, static_cast<std::uint32_t>(index)) == deleted.end()) {
                m_items.push_back(static_cast<std::uint32_t>(index));
            }
        }
        m_processed = logSize;
        m_shown.reset();
    }

    void MessageStack::open(std::size_t slot) {
        if (slot < m_items.size()) {
            m_shown = slot;
        }
    }

    void MessageStack::remove(std::size_t slot) {
        if (slot >= m_items.size()) {
            return;
        }
        if (m_shown) {
            if (*m_shown == slot) {
                m_shown.reset();
            } else if (slot < *m_shown) {
                --*m_shown;
            }
        }
        m_items.erase(m_items.begin() + static_cast<std::ptrdiff_t>(slot));
    }

    std::vector<std::uint32_t> MessageStack::deleted() const {
        std::vector<std::uint32_t> result;
        std::size_t next = 0; // m_items is ascending: each delivered index is either the next item or deleted
        for (std::size_t index = 0; index < m_processed; ++index) {
            if (next < m_items.size() && m_items[next] == index) {
                ++next;
            } else {
                result.push_back(static_cast<std::uint32_t>(index));
            }
        }
        return result;
    }

}
