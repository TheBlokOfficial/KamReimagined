#pragma once

#include <kr/content/map_document.hpp>
#include <kr/mapdoc/edit_rules.hpp>
#include <kr/mapdoc/stroke.hpp>

#include <cstdint>
#include <optional>

namespace kr::mapdoc {

    // The edited map. It must not be moved while a stroke is open, because the stroke points into it.
    class EditorDocument {
    public:
        // What `rules` refers to must outlive the document.
        EditorDocument(content::MapDocument data, const EditRules& rules);
        // A new map: flat grass with nothing on it and the default player colours. Precondition:
        // 1 <= width, height <= sim::Terrain::kMaxEdge.
        [[nodiscard]] static EditorDocument flat(std::int32_t width, std::int32_t height,
                                                 const EditRules& rules);

        [[nodiscard]] const content::MapDocument& data() const noexcept { return m_data; }
        // Precondition: no stroke is open. The reference lasts until endStroke() or cancelStroke().
        [[nodiscard]] Stroke& beginStroke();
        [[nodiscard]] bool strokeOpen() const noexcept { return m_stroke.has_value(); }
        // The stroke beginStroke() opened. Precondition: strokeOpen().
        [[nodiscard]] Stroke& openStroke() noexcept { return *m_stroke; }
        // Keeps what the stroke wrote and closes it; nothing without an open stroke.
        void endStroke();
        // Takes back what the stroke wrote and closes it. The result also holds the changes the stroke
        // has not handed out yet; it is empty without an open stroke.
        [[nodiscard]] Change cancelStroke();

    private:
        content::MapDocument m_data;
        EditRules m_rules;
        std::optional<Stroke> m_stroke;
    };

}
