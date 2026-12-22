#include <kr/gizmo/toggle_panel.hpp>

#include <algorithm>
#include <string>

namespace kr::gizmo {

    namespace {

        constexpr int kPadding = 8;
        constexpr int kRowHeight = 20;
        // Darker than a panel bevel: it lies on the map, which would show through the captions.
        constexpr float kBackAlpha = 0.65F;

        // Group ids are lower case; the heading is for reading.
        std::string heading(std::string_view group) {
            std::string text(group);
            if (!text.empty() && text.front() >= 'a' && text.front() <= 'z') {
                text.front() = static_cast<char>(text.front() - 'a' + 'A');
            }
            return text;
        }

    }

    TogglePanel::TogglePanel(ui::UiTree& tree, ui::ControlId parent, ui::Box box, const Registry& registry,
                             Needs available) {
        const ui::ControlId background = tree.addBevel({box.x, box.y, box.width, 0}, parent);
        tree.control(background).backAlpha = kBackAlpha;
        tree.control(background).interactive = true; // the gaps between the rows hold the pointer too

        const auto offered = [available](const LayerInfo& info) {
            return (info.needs & available) == info.needs;
        };
        std::vector<std::string_view> groups;
        for (const auto& layer : registry.layers()) {
            const LayerInfo& info = layer->info();
            if (offered(info) && std::ranges::find(groups, info.group) == groups.end()) {
                groups.push_back(info.group);
            }
        }

        const int width = box.width - 2 * kPadding;
        int y = kPadding;
        for (const std::string_view group : groups) {
            tree.addLabel({kPadding, y, width, kRowHeight}, heading(group), ui::FontId::Outline, background);
            y += kRowHeight;
            for (const auto& layer : registry.layers()) {
                const LayerInfo& info = layer->info();
                if (info.group != group || !offered(info)) {
                    continue;
                }
                const ui::ControlId control =
                    tree.addCheckbox({kPadding, y, width, kRowHeight}, std::string(info.name), background);
                tree.control(control).value = registry.enabled(info.id) ? 1 : 0;
                m_entries.push_back({control, info.id});
                y += kRowHeight;
            }
        }
        m_height = y + kPadding;
        tree.control(background).box.height = m_height;
    }

    void TogglePanel::handle(std::span<const ui::UiCheckChange> changes, Registry& registry) const {
        for (const ui::UiCheckChange& change : changes) {
            const auto entry = std::ranges::find(m_entries, change.control, &Entry::control);
            if (entry != m_entries.end()) {
                registry.setEnabled(entry->id, change.checked);
            }
        }
    }

}
