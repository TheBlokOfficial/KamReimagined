#pragma once

#include "editor_page.hpp"

#include <array>
#include <cstddef>

namespace kr::game {

    inline constexpr int kTerrainTab = 0;
    inline constexpr int kTownTab = 1;
    inline constexpr int kPlayersTab = 2;
    inline constexpr int kEditorMenuTab = 3;
    inline constexpr int kEditorTabCount = 4;
    inline constexpr int kNoEditorTab = -1;

    // Which page of the column is shown, and so which tool works on the map: the open page without a tab (the
    // selection over the list of problems), else the page of the tab, else none while the tab is closed.
    class PageSwitch {
    public:
        // The pages must outlive the switch.
        PageSwitch(const std::array<EditorPage*, kEditorTabCount>& tabs, TablessPage& selection,
                   TablessPage& problems) noexcept
            : m_tabs(tabs), m_selection(&selection), m_problems(&problems) {}

        [[nodiscard]] int tab() const noexcept { return m_tab; }
        // Opens a tab's page, or none with kNoEditorTab, closing any page without a tab.
        void select(int tab) noexcept {
            m_selection->close();
            m_problems->close();
            m_tab = tab;
        }
        // Null while no tab is chosen and no page without a tab is open.
        [[nodiscard]] EditorPage* shown() const noexcept {
            if (m_selection->isOpen()) {
                return m_selection;
            }
            if (m_problems->isOpen()) {
                return m_problems;
            }
            return m_tab == kNoEditorTab ? nullptr : m_tabs[static_cast<std::size_t>(m_tab)];
        }
        // Whether no page without a tab covers the tab's own page.
        [[nodiscard]] bool showsTab() const noexcept {
            return !m_selection->isOpen() && !m_problems->isOpen();
        }
        // The tab drawn pressed: the open tab while its own page is shown, else kNoEditorTab.
        [[nodiscard]] int litTab() const noexcept { return showsTab() ? m_tab : kNoEditorTab; }
        // The tool that works on the map now; a page's tool rests while another page is shown and is there
        // again when its own page returns.
        [[nodiscard]] MapTool* tool() const noexcept {
            EditorPage* page = shown();
            return page != nullptr ? page->tool() : nullptr;
        }
        // Esc: the shown page's tool, else the page without a tab, else opens the Menu page.
        void escape() {
            if (EditorPage* page = shown(); page != nullptr && page->escape()) {
                return;
            }
            select(showsTab() ? kEditorMenuTab : m_tab);
        }

    private:
        std::array<EditorPage*, kEditorTabCount> m_tabs;
        TablessPage* m_selection;
        TablessPage* m_problems;
        int m_tab = kTerrainTab;
    };

}
