#pragma once

#include "editor_context.hpp"
#include "editor_page.hpp"

#include <optional>
#include <utility>

namespace kr::game {

    // Try map and leaving the editor, over the name of the open map.
    class EditorMenuPage final : public EditorPage {
    public:
        EditorMenuPage(ui::UiTree& tree, const EditorContext& context);

        void handle(const ui::UiUpdate& update, const platform::Input& input,
                    EditorSession& session) override;
        // Try plays the file as it is on disk, so a new map, which has none, cannot be tried.
        void refresh(ui::UiTree& tree, const EditorSession& session) override;

        // What the player asked for since the last call, once.
        [[nodiscard]] std::optional<EditorRequest> takeRequest() noexcept {
            return std::exchange(m_request, std::nullopt);
        }

    private:
        ui::ControlId m_try = ui::kNoControl;
        ui::ControlId m_quit = ui::kNoControl;
        ui::ControlId m_mapName = ui::kNoControl;
        std::optional<EditorRequest> m_request;
    };

}
