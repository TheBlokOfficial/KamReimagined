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

        // About what a whole map holds; its entities are small beside the terrain.
        std::size_t bytesOf(const content::MapDocument& document) noexcept {
            const sim::Terrain& terrain = document.map.terrain;
            const auto tiles =
                static_cast<std::size_t>(terrain.width()) * static_cast<std::size_t>(terrain.height());
            return tiles * (sizeof(VertexState) + sizeof(TileState)) + listBytes(document.map.houses) +
                   listBytes(document.map.units) + listBytes(document.map.fields);
        }

        // About what `stack` holds and `other` does not share with it.
        std::size_t bytesBeyond(const LayerStack& stack, const LayerStack& other) noexcept {
            std::size_t bytes =
                stack.base == other.base ? 0 : listBytes(stack.base->kinds) + listBytes(stack.base->heights);
            for (std::size_t i = 0; i < stack.layers.size(); ++i) {
                if (i >= other.layers.size()) {
                    bytes += stack.layers[i]->content.bytesBeyond(LayerContent(1, 1));
                } else if (stack.layers[i] != other.layers[i]) {
                    bytes += stack.layers[i]->content.bytesBeyond(other.layers[i]->content);
                }
            }
            return bytes;
        }

        // A step's `before` is the step before's `after`, so only `after` is counted. A step that swaps the
        // whole map shares neither map nor stack.
        std::size_t bytesOf(const Edit& edit) noexcept {
            std::size_t bytes = listBytes(edit.tiles) + (edit.after ? bytesOf(*edit.after) : 0);
            if (edit.layersAfter) {
                bytes += bytesBeyond(*edit.layersAfter, *edit.layersBefore);
            }
            if (edit.mapBefore) {
                bytes += bytesOf(*edit.mapBefore) + bytesOf(*edit.mapAfter) +
                         bytesBeyond(*edit.layersBefore, *edit.layersAfter);
            }
            return bytes;
        }

    }

    void EditorDocument::endStroke() {
        if (!m_stroke) {
            return;
        }
        std::optional<Edit> edit = m_stroke->takeEdit();
        m_stroke.reset();
        // A stroke that changed nothing is no step, so it must not cost the player what they can redo.
        if (!edit) {
            return;
        }
        edit->tiles.shrink_to_fit();
        push(std::move(*edit));
        ++m_revision;
    }

    std::optional<Change> EditorDocument::resize(const MapResize& by) {
        const std::int64_t width = std::int64_t{m_data.map.terrain.width()} + by.left + by.right;
        const std::int64_t height = std::int64_t{m_data.map.terrain.height()} + by.top + by.bottom;
        constexpr std::int64_t kMax = sim::Terrain::kMaxEdge;
        if (m_stroke || by == MapResize{} || width < 1 || width > kMax || height < 1 || height > kMax) {
            return std::nullopt;
        }
        Edit edit;
        edit.mapBefore = std::make_shared<const content::MapDocument>(m_data);
        edit.mapAfter = std::make_shared<const content::MapDocument>(resizedMap(m_data, by, m_rules));
        edit.layersBefore = std::make_shared<const LayerStack>(m_layers);
        edit.layersAfter = std::make_shared<const LayerStack>(resizedLayers(m_layers, by));
        edit.teamsBefore = m_teams;
        edit.teamsAfter = m_teams;
        edit.moved = {by.left, by.top};
        push(edit);
        return replay(edit, true);
    }

    std::optional<Change> EditorDocument::replaceMap(content::MapDocument map) {
        if (m_stroke) {
            return std::nullopt;
        }
        map.meta.title = m_data.meta.title;
        map.meta.author = m_data.meta.author;
        map.meta.description = m_data.meta.description;
        // Built as a document of its own, so it gets the player and the teams an opened map would.
        EditorDocument next(std::move(map), m_rules);
        Edit edit;
        edit.mapBefore = std::make_shared<const content::MapDocument>(m_data);
        edit.mapAfter = std::make_shared<const content::MapDocument>(std::move(next.m_data));
        edit.layersBefore = std::make_shared<const LayerStack>(m_layers);
        edit.layersAfter = std::make_shared<const LayerStack>(std::move(next.m_layers));
        edit.teamsBefore = m_teams;
        edit.teamsAfter = next.m_teams;
        edit.replaced = true;
        push(edit);
        return replay(edit, true);
    }

    void EditorDocument::push(Edit edit) {
        for (const Edit& dropped : m_redo) {
            m_historyBytes -= bytesOf(dropped);
        }
        m_redo.clear();
        m_historyBytes += bytesOf(edit);
        edit.state = ++m_lastState;
        m_undo.push_back(std::move(edit));
        while (m_undo.size() > kMaxHistorySteps || m_historyBytes > kMaxHistoryBytes) {
            m_historyBytes -= bytesOf(m_undo.front());
            m_baseState = m_undo.front().state;
            m_undo.pop_front();
        }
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
        if (edit.mapAfter) {
            m_data = redo ? *edit.mapAfter : *edit.mapBefore;
            m_layers = redo ? *edit.layersAfter : *edit.layersBefore;
            m_teams = redo ? edit.teamsAfter : edit.teamsBefore;
            // The cached entities are those of the other map.
            m_entities.reset();
            ++m_revision;
            return {.terrain = {},
                    .rebuild = true,
                    .players = true,
                    .resized = !edit.replaced,
                    .moved = redo ? edit.moved : sim::TilePos{-edit.moved.x, -edit.moved.y},
                    .replaced = edit.replaced};
        }
        Stroke stroke(m_data, m_layers, m_rules, m_teams, m_entities);
        stroke.apply(edit, redo);
        ++m_revision;
        return stroke.takeChange();
    }

}
