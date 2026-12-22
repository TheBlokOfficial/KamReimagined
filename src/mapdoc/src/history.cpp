#include <kr/mapdoc/editor_document.hpp>

#include <utility>

namespace kr::mapdoc {

    namespace {

        template <typename T> std::size_t listBytes(const std::vector<T>& list) noexcept {
            return list.size() * sizeof(T);
        }

        // About what a snapshot holds; what hangs off a group or a computer player is left out.
        std::size_t bytesOf(const Entities& e) noexcept {
            return sizeof(Entities) + listBytes(e.houses) + listBytes(e.units) + listBytes(e.groups) +
                   listBytes(e.groupOrders) + listBytes(e.fields) + listBytes(e.alliances) +
                   listBytes(e.houseLocks) + listBytes(e.unlockRules) + listBytes(e.unitLocks) +
                   listBytes(e.tradeLocks) + listBytes(e.goals) + listBytes(e.clearUps) +
                   listBytes(e.locations);
        }

        // A step's `before` is the step before's `after`, so only `after` is counted.
        std::size_t bytesOf(const Edit& edit) noexcept {
            return listBytes(edit.vertices) + listBytes(edit.tiles) + (edit.after ? bytesOf(*edit.after) : 0);
        }

    }

    void EditorDocument::endStroke() {
        if (!m_stroke) {
            return;
        }
        Edit edit = m_stroke->takeEdit();
        m_stroke.reset();
        // A stroke that changed nothing is no step, so it must not cost the player what they can redo.
        if (edit.vertices.empty() && edit.tiles.empty() && !edit.before) {
            return;
        }
        for (const Edit& dropped : m_redo) {
            m_historyBytes -= bytesOf(dropped);
        }
        m_redo.clear();
        edit.vertices.shrink_to_fit();
        edit.tiles.shrink_to_fit();
        m_historyBytes += bytesOf(edit);
        edit.state = ++m_lastState;
        m_undo.push_back(std::move(edit));
        while (m_undo.size() > kMaxHistorySteps || m_historyBytes > kMaxHistoryBytes) {
            m_historyBytes -= bytesOf(m_undo.front());
            m_baseState = m_undo.front().state;
            m_undo.pop_front();
        }
        ++m_revision;
    }

    std::optional<Change> EditorDocument::undo() {
        if (m_stroke || m_undo.empty()) {
            return std::nullopt;
        }
        m_redo.push_back(std::move(m_undo.back()));
        m_undo.pop_back();
        return replay(m_redo.back(), false);
    }

    std::optional<Change> EditorDocument::redo() {
        if (m_stroke || m_redo.empty()) {
            return std::nullopt;
        }
        m_undo.push_back(std::move(m_redo.back()));
        m_redo.pop_back();
        return replay(m_undo.back(), true);
    }

    Change EditorDocument::replay(const Edit& edit, bool redo) {
        Stroke stroke(m_data, m_rules, m_teams, m_entities);
        stroke.apply(edit, redo);
        ++m_revision;
        return stroke.takeChange();
    }

}
