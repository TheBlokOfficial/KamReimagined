#pragma once

#include <kr/content/map_document.hpp>
#include <kr/mapdoc/edit_rules.hpp>
#include <kr/mapdoc/layers.hpp>
#include <kr/mapdoc/resize.hpp>
#include <kr/mapdoc/stroke.hpp>

#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <vector>

namespace kr::mapdoc {

    // The history keeps at most this many steps and about this many bytes, dropping the oldest first.
    inline constexpr std::size_t kMaxHistorySteps = 500;
    inline constexpr std::size_t kMaxHistoryBytes = std::size_t{256} * 1024 * 1024;

    // The edited map. It must not be moved while a stroke is open, because the stroke points into it.
    class EditorDocument {
    public:
        // The map's landscape becomes one layer that holds it whole, over flat grass. A map that names no
        // players gets the first one, as Stroke::addPlayer() makes them; that is neither a step to undo nor
        // an unsaved change. What `rules` refers to must outlive the document.
        EditorDocument(content::MapDocument data, const EditRules& rules);
        // A new map: flat grass with nothing on it, one player and the default player colours. Precondition:
        // 1 <= width, height <= sim::Terrain::kMaxEdge.
        [[nodiscard]] static EditorDocument flat(std::int32_t width, std::int32_t height,
                                                 const EditRules& rules);
        // As the constructor, but the map's vertex kinds and heights become the base under one empty layer.
        // Precondition: nothing lies on a tile, and every vertex has its ground kind equal to its kind and
        // its target equal to its height.
        [[nodiscard]] static EditorDocument onBase(content::MapDocument data, const EditRules& rules);
        // The layers that data()'s landscape is composed from; strokes write the top one.
        [[nodiscard]] const LayerStack& layers() const noexcept { return m_layers; }

        [[nodiscard]] const content::MapDocument& data() const noexcept { return m_data; }
        // The players are numbered from 0 and there is one per location of the map, at least one.
        [[nodiscard]] std::size_t playerCount() const noexcept { return m_data.meta.locations.size(); }
        // Precondition: player < playerCount().
        [[nodiscard]] PlayerSettings player(std::uint8_t player) const noexcept;
        // Precondition: no stroke is open. The reference lasts until endStroke() or cancelStroke().
        [[nodiscard]] Stroke& beginStroke();
        [[nodiscard]] bool strokeOpen() const noexcept { return m_stroke.has_value(); }
        // The stroke beginStroke() opened. Precondition: strokeOpen().
        [[nodiscard]] Stroke& openStroke() noexcept { return *m_stroke; }
        // Keeps what the stroke wrote, as one step of the history, and closes it; nothing without an open
        // stroke. A stroke that changed something drops the steps that could be redone.
        void endStroke();
        // Takes back what the stroke wrote and closes it. The result also holds the changes the stroke
        // has not handed out yet; it is empty without an open stroke.
        [[nodiscard]] Change cancelStroke();
        // Moves the sides of the map as resizedMap() does, as one step of the history, and returns what
        // that changed. Nothing and no value while a stroke is open, when `by` is all zeros or when a new
        // side would be outside 1..sim::Terrain::kMaxEdge.
        [[nodiscard]] std::optional<Change> resize(const MapResize& by);
        // Puts `map`, of any size, in place of the whole map as one step of the history and returns what
        // that changed. The title, author and description stay those of the map replaced; all else is
        // taken from `map`, the teams from its alliances, and a `map` without players gets the first one.
        // Undo and redo give back either map with its teams. Nothing and no value while a stroke is open.
        [[nodiscard]] std::optional<Change> replaceMap(content::MapDocument map);
        // Takes back the last step, or repeats the last one taken back, and returns what that changed.
        // Nothing happens and the result is empty while a stroke is open or when there is no such step.
        [[nodiscard]] std::optional<Change> undo();
        [[nodiscard]] std::optional<Change> redo();
        // Whether there is a step to take back, or one taken back to repeat.
        [[nodiscard]] bool canUndo() const noexcept { return !m_undo.empty(); }
        [[nodiscard]] bool canRedo() const noexcept { return !m_redo.empty(); }
        // Rises with every step made, undone or redone, so it never returns to an earlier value.
        [[nodiscard]] std::uint64_t revision() const noexcept { return m_revision; }
        // Whether the map differs from what it was when built or at the last markSaved(). Undoing or redoing
        // back to that step reads as saved again.
        [[nodiscard]] bool unsaved() const noexcept { return state() != m_savedState; }
        void markSaved() noexcept { m_savedState = state(); }

    private:
        // Without `layers` they are split from `data`.
        EditorDocument(content::MapDocument data, const EditRules& rules, std::optional<LayerStack> layers);
        // Adds `edit` as the newest step, dropping what could be redone and the oldest steps over the limits.
        void push(Edit edit);
        [[nodiscard]] Change replay(const Edit& edit, bool redo);
        [[nodiscard]] std::uint64_t state() const noexcept {
            return m_undo.empty() ? m_baseState : m_undo.back().state;
        }

        content::MapDocument m_data;
        EditRules m_rules;
        TeamNumbers m_teams{};
        LayerStack m_layers;
        std::shared_ptr<const Entities> m_entities; // shared with the history; null until a step needs it
        std::optional<Stroke> m_stroke;
        std::deque<Edit> m_undo;        // oldest first
        std::vector<Edit> m_redo;       // the next one to redo last
        std::size_t m_historyBytes = 0; // of both lists
        std::uint64_t m_revision = 0;
        std::uint64_t m_lastState = 0; // the newest name given to a step
        std::uint64_t m_baseState = 0; // the content before the oldest step kept
        std::uint64_t m_savedState = 0;
    };

}
