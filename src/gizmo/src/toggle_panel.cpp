#include <kr/gizmo/toggle_panel.hpp>
#include <kr/ui/text_layout.hpp>

#include <algorithm>
#include <utility>

namespace kr::gizmo {

    namespace {

        constexpr int kPadding = 8; // between the frame and everything in it, on all four sides
        constexpr int kRowHeight = 18;
        constexpr int kGroupGap = 4;
        constexpr int kLegendRowHeight = 14;
        constexpr int kLegendIndent = 8;
        constexpr int kSwatch = 8;
        constexpr int kSwatchGap = 4;
        constexpr int kSwatchDrop = 3; // from the top of a legend row to its square, level with the letters
        constexpr int kCloseSide = 20;
        // Darker than a panel bevel, so the captions read over snow and sand, yet the map shows through.
        constexpr float kBackAlpha = 0.57F;
        constexpr std::uint32_t kRimColour = 0xFF909090U;
        constexpr ui::FontId kLegendFont = ui::FontId::Grey;
        constexpr std::uint32_t kBoxRimColour = 0xFF606060U;

        int textWidth(const ui::UiTree& tree, std::string_view text) {
            const ui::UiFont& source = tree.assets().fonts[static_cast<std::size_t>(kLegendFont)];
            return source.font == nullptr ? 0 : ui::measureText(*source.font, source.atlasSet, text).width;
        }

        // The edge of a checkbox's square, which the widget sizes from the height of its font.
        int checkSide(const ui::UiTree& tree) {
            const ui::UiFont& source = tree.assets().fonts[static_cast<std::size_t>(kLegendFont)];
            return source.font == nullptr ? 0
                                          : ui::measureText(*source.font, source.atlasSet, "x").height - 3;
        }

        // A filled rectangle: a frame as thick as half its shorter edge covers all of it.
        void addSquare(ui::UiTree& tree, ui::ControlId parent, ui::Box box, render::Rgba8 colour) {
            const ui::ControlId square = tree.addFrame(box, parent);
            tree.control(square).frameWidth = std::min(box.width, box.height) / 2;
            // Opaque, unlike on the map, so that dark colours stay apart from the box.
            tree.control(square).frameColor = 0xFF000000U | std::uint32_t{colour.b} << 16U |
                                              std::uint32_t{colour.g} << 8U | std::uint32_t{colour.r};
        }

        // The colour as the layer puts it on a tile, drawn into the square `box`.
        void addMark(ui::UiTree& tree, ui::ControlId parent, ui::Box box, const LegendEntry& entry) {
            constexpr int kStroke = 2;
            switch (entry.swatch) {
            case Swatch::Fill:
                addSquare(tree, parent, box, entry.colour);
                break;
            case Swatch::Hatch:
                for (int at = 0; at + kStroke <= box.width; at += kStroke) {
                    addSquare(tree, parent, {box.x + at, box.y + box.height - kStroke - at, kStroke, kStroke},
                              entry.colour);
                }
                break;
            case Swatch::Outline:
                addSquare(tree, parent, {box.x, box.y, box.width, kStroke}, entry.colour);
                addSquare(tree, parent, {box.x, box.y + box.height - kStroke, box.width, kStroke},
                          entry.colour);
                addSquare(tree, parent, {box.x, box.y, kStroke, box.height}, entry.colour);
                addSquare(tree, parent, {box.x + box.width - kStroke, box.y, kStroke, box.height},
                          entry.colour);
                break;
            }
        }

        // Fills `panel` with the legend of one layer, `width` wide, and returns its height.
        int addLegend(ui::UiTree& tree, ui::ControlId panel, std::span<const LegendEntry> legend, int width,
                      const data::LocalizedTexts& texts) {
            const auto isScale =
                std::ranges::any_of(legend, [](const LegendEntry& e) { return e.name == 0; });
            if (isScale) {
                const std::string last = texts.text(legend.back().name);
                int x = 0;
                if (legend.front().name != 0) {
                    const std::string first = texts.text(legend.front().name);
                    tree.addLabel({x, 0, textWidth(tree, first), kLegendRowHeight}, first, kLegendFont,
                                  panel);
                    x += textWidth(tree, first) + kSwatchGap;
                }
                for (const LegendEntry& entry : legend) {
                    addSquare(tree, panel, {x, kSwatchDrop, kSwatch, kSwatch}, entry.colour);
                    x += kSwatch;
                }
                x += kSwatchGap;
                tree.addLabel({x, 0, width - x, kLegendRowHeight}, last, kLegendFont, panel);
                return kLegendRowHeight;
            }

            // Two columns where every name fits half the width, else one.
            const int half = width / 2;
            const bool narrow = std::ranges::all_of(legend, [&](const LegendEntry& entry) {
                const int needed = textWidth(tree, texts.text(entry.name));
                return needed > 0 && needed + kSwatch + 2 + kSwatchGap <= half;
            });
            const int columns = narrow ? 2 : 1;
            const int cell = width / columns;
            int index = 0;
            for (const LegendEntry& entry : legend) {
                const int x = index % columns * cell;
                const int y = index / columns * kLegendRowHeight;
                const ui::ControlId rim =
                    tree.addFrame({x, y + kSwatchDrop - 1, kSwatch + 2, kSwatch + 2}, panel);
                tree.control(rim).frameColor = kRimColour;
                addMark(tree, panel, {x + 1, y + kSwatchDrop, kSwatch, kSwatch}, entry);
                const int textX = x + kSwatch + 2 + kSwatchGap;
                tree.addLabel({textX, y, x + cell - textX, kLegendRowHeight}, texts.text(entry.name),
                              kLegendFont, panel);
                ++index;
            }
            return (index + columns - 1) / columns * kLegendRowHeight;
        }

    }

    void TogglePanel::addBackground(ui::UiTree& tree, ui::ControlId parent, ui::Box box) {
        m_background = tree.addBevel({box.x, box.y, box.width, 0}, parent);
        tree.control(m_background).backAlpha = kBackAlpha;
        tree.control(m_background).interactive = true; // the gaps between the rows hold the pointer too
    }

    void TogglePanel::addRow(Group& group, const LayerInfo& info, int width,
                             const data::LocalizedTexts& texts) {
        ui::UiTree& tree = *m_tree;
        Row row;
        row.id = info.id;
        row.check = tree.addCheckbox({kPadding, 0, width, kRowHeight}, texts.text(info.name), m_background);
        tree.control(row.check).font = kLegendFont;
        // The square's own bevel is all but invisible on the dark box.
        row.rim = tree.addFrame({kPadding, 0, checkSide(tree), checkSide(tree)}, m_background);
        tree.control(row.rim).frameColor = kBoxRimColour;
        if (!info.legend.empty()) {
            row.legend = tree.addPanel({kPadding + kLegendIndent, 0, width - kLegendIndent, 0}, m_background);
            row.legendHeight = addLegend(tree, row.legend, info.legend, width - kLegendIndent, texts);
        }
        group.rows.push_back(row);
    }

    TogglePanel::TogglePanel(ui::UiTree& tree, ui::ControlId parent, ui::Box box, const Registry& registry,
                             Needs available, const data::LocalizedTexts& texts, std::uint32_t title)
        : m_tree(&tree) {
        addBackground(tree, parent, box);
        const int width = box.width - 2 * kPadding;
        tree.addLabel({kPadding, kPadding + 2, width - kCloseSide - kPadding, kRowHeight}, texts.text(title),
                      ui::FontId::Outline, m_background);
        m_close = tree.addFlatButton({box.width - kPadding - kCloseSide, kPadding, kCloseSide, kCloseSide},
                                     render::kNoUiSprite, m_background);
        tree.control(m_close).text = "X";
        tree.control(m_close).font = kLegendFont;

        std::vector<const LayerInfo*> listed;
        for (const auto& layer : registry.layers()) {
            const LayerInfo& info = layer->info();
            if (info.editorRank != 0 && (info.needs & available) == info.needs) {
                listed.push_back(&info);
            }
        }
        std::ranges::sort(listed, {}, &LayerInfo::editorRank);

        Group group;
        group.open = true;
        for (const LayerInfo* info : listed) {
            addRow(group, *info, width, texts);
        }
        m_groups.push_back(std::move(group));
        layout(registry);
    }

    TogglePanel::TogglePanel(ui::UiTree& tree, ui::ControlId parent, ui::Box box, const Registry& registry,
                             Needs available, const data::LocalizedTexts& texts)
        : m_tree(&tree) {
        addBackground(tree, parent, box);

        const auto offered = [available](const LayerInfo& info) {
            return (info.needs & available) == info.needs;
        };
        const int width = box.width - 2 * kPadding;
        std::vector<std::uint32_t> titles;
        for (const auto& layer : registry.layers()) {
            const LayerInfo& info = layer->info();
            if (offered(info) && std::ranges::find(titles, info.group) == titles.end()) {
                titles.push_back(info.group);
            }
        }

        for (const std::uint32_t title : titles) {
            Group group;
            group.title = texts.text(title);
            group.band = tree.addBevel({kPadding, 0, width, kRowHeight - 2}, m_background);
            group.label = tree.addLabel({kPadding + 4, 0, width - 8, kRowHeight - 2}, {}, ui::FontId::Outline,
                                        m_background);
            // Draws nothing and takes the clicks of the heading.
            group.button = tree.addImage({kPadding, 0, width, kRowHeight}, render::kNoUiSprite, m_background);
            tree.control(group.button).interactive = true;
            for (const auto& layer : registry.layers()) {
                const LayerInfo& info = layer->info();
                if (info.group != title || !offered(info)) {
                    continue;
                }
                addRow(group, info, width, texts);
                group.open = group.open || registry.enabled(info.id);
            }
            m_groups.push_back(std::move(group));
        }
        layout(registry);
    }

    void TogglePanel::layout(const Registry& registry) {
        ui::UiTree& tree = *m_tree;
        const bool titled = m_close != ui::kNoControl;
        int y = titled ? kPadding + kCloseSide + kGroupGap : kPadding;
        for (const Group& group : m_groups) {
            if (&group != &m_groups.front()) {
                y += kGroupGap;
            }
            if (!titled) {
                tree.control(group.band).box.y = y;
                tree.control(group.label).box.y = y;
                tree.control(group.label).text = (group.open ? "- " : "+ ") + group.title;
                tree.control(group.button).box.y = y;
                y += kRowHeight;
            }
            for (const Row& row : group.rows) {
                const bool enabled = registry.enabled(row.id);
                ui::Control& check = tree.control(row.check);
                check.visible = group.open;
                check.value = enabled ? 1 : 0;
                check.box.y = y;
                tree.control(row.rim).visible = group.open;
                tree.control(row.rim).box.y = y;
                y += group.open ? kRowHeight : 0;
                if (row.legend != ui::kNoControl) {
                    ui::Control& legend = tree.control(row.legend);
                    legend.visible = group.open && enabled;
                    legend.box.y = y;
                    // The list keeps a legend's last row apart from the next checkbox.
                    y += legend.visible ? row.legendHeight + (titled ? kGroupGap : 0) : 0;
                }
            }
        }
        m_height = y + kPadding;
        tree.control(m_background).box.height = m_height;
    }

    void TogglePanel::handle(const ui::UiUpdate& update, Registry& registry) {
        for (const ui::UiCheckChange& change : update.checkChanges) {
            for (const Group& group : m_groups) {
                const auto row = std::ranges::find(group.rows, change.control, &Row::check);
                if (row != group.rows.end()) {
                    registry.setEnabled(row->id, change.checked);
                }
            }
        }
        for (const ui::UiClick& click : update.clicks) {
            const auto group = std::ranges::find(m_groups, click.control, &Group::button);
            if (group != m_groups.end() && click.button == platform::MouseButton::Left) {
                group->open = !group->open;
            }
        }
        layout(registry);
    }

}
